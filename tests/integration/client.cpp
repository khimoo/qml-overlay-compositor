// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal shm Wayland client for the integration test.
#include <QClipboard>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QMimeData>
#include <QPainter>
#include <QRasterWindow>
#include <QTimer>
#include <QtGui/qguiapplication_platform.h>
#include <qpa/qplatformwindow_p.h>

#include <wayland-client.h>

#include "qwayland-text-input-unstable-v3.h"
#include "wayland-xdg-activation-v1-client-protocol.h"

#include <cstring>
#include <memory>

namespace {
struct BufferGlobals {
    bool shm = false;
    bool dmabuf = false;
};

bool checkBufferGlobals()
{
    // A raster window alone would still work with a broken DMA-BUF global advertised.
    const std::unique_ptr<wl_display, decltype(&wl_display_disconnect)> display{
        wl_display_connect(nullptr), wl_display_disconnect,
    };
    if (!display) {
        qCritical("Could not connect to the nested Wayland display");
        return false;
    }
    BufferGlobals globals;
    const wl_registry_listener listener{
        [](void *data, wl_registry *, uint32_t, const char *interface, uint32_t) {
            auto &seen = *static_cast<BufferGlobals *>(data);
            if (std::strcmp(interface, "wl_shm") == 0)
                seen.shm = true;
            if (std::strcmp(interface, "zwp_linux_dmabuf_v1") == 0)
                seen.dmabuf = true;
        },
        [](void *, wl_registry *, uint32_t) {},
    };
    const std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{
        wl_display_get_registry(display.get()), wl_registry_destroy,
    };
    if (!registry || wl_registry_add_listener(registry.get(), &listener, &globals) < 0) {
        qCritical("Could not listen to the nested Wayland registry");
        return false;
    }
    const int result = wl_display_roundtrip(display.get());
    if (result < 0 || !globals.shm || globals.dmabuf) {
        qCritical("Expected wl_shm and no zwp_linux_dmabuf_v1 in the nested Wayland registry (roundtrip=%d, shm=%d, dmabuf=%d)",
                  result, globals.shm, globals.dmabuf);
        return false;
    }
    return true;
}

class PointerFrameProbe
{
public:
    QWindow *window = nullptr;

    bool start(wl_display *display)
    {
        const wl_registry_listener globals{
            [](void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
                auto &probe = *static_cast<PointerFrameProbe *>(data);
                if (std::strcmp(interface, wl_seat_interface.name) != 0)
                    return;
                qInfo("wl_seat advertised version %u", version);
                if (version >= 5 && !probe.m_seat)
                    probe.m_seat = static_cast<wl_seat *>(wl_registry_bind(registry, name, &wl_seat_interface, 5));
            },
            [](void *, wl_registry *, uint32_t) {},
        };
        const std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{
            wl_display_get_registry(display), wl_registry_destroy,
        };
        wl_registry_add_listener(registry.get(), &globals, this);
        if (wl_display_roundtrip(display) < 0 || !m_seat) {
            qCritical("Expected wl_seat version 5 or newer");
            return false;
        }

        static const wl_seat_listener seatEvents{
            [](void *, wl_seat *, uint32_t) {},
            [](void *, wl_seat *, const char *) {},
        };
        wl_seat_add_listener(m_seat, &seatEvents, nullptr);
        static const wl_pointer_listener pointerEvents{
            .enter = [](void *, wl_pointer *, uint32_t, wl_surface *, wl_fixed_t, wl_fixed_t) {},
            .leave = [](void *, wl_pointer *, uint32_t, wl_surface *) {},
            .motion = [](void *data, wl_pointer *, uint32_t, wl_fixed_t, wl_fixed_t) {
                auto &probe = *static_cast<PointerFrameProbe *>(data);
                probe.m_axis = probe.m_wheel = probe.m_step = false;
            },
            .button = [](void *, wl_pointer *, uint32_t, uint32_t, uint32_t, uint32_t) {},
            .axis = [](void *data, wl_pointer *, uint32_t, uint32_t axis, wl_fixed_t value) {
                auto &probe = *static_cast<PointerFrameProbe *>(data);
                probe.m_axis = axis == WL_POINTER_AXIS_VERTICAL_SCROLL && wl_fixed_to_int(value) == -10;
            },
            .frame = [](void *data, wl_pointer *) {
                auto &probe = *static_cast<PointerFrameProbe *>(data);
                if (probe.m_axis && probe.m_wheel && probe.m_step) {
                    qInfo("Received wl_pointer.frame with wheel source, discrete step and axis");
                    probe.window->setTitle(QStringLiteral("Wheel frame received"));
                }
                probe.m_axis = probe.m_wheel = probe.m_step = false;
            },
            .axis_source = [](void *data, wl_pointer *, uint32_t source) {
                static_cast<PointerFrameProbe *>(data)->m_wheel = source == WL_POINTER_AXIS_SOURCE_WHEEL;
            },
            .axis_stop = [](void *, wl_pointer *, uint32_t, uint32_t) {},
            .axis_discrete = [](void *data, wl_pointer *, uint32_t axis, int32_t step) {
                static_cast<PointerFrameProbe *>(data)->m_step = axis == WL_POINTER_AXIS_VERTICAL_SCROLL && step == -1;
            },
        };
        m_pointer = wl_seat_get_pointer(m_seat);
        wl_pointer_add_listener(m_pointer, &pointerEvents, this);
        return wl_display_roundtrip(display) >= 0;
    }

    ~PointerFrameProbe()
    {
        if (m_pointer)
            wl_pointer_release(m_pointer);
        if (m_seat)
            wl_seat_destroy(m_seat);
    }

private:
    wl_seat *m_seat = nullptr;
    wl_pointer *m_pointer = nullptr;
    bool m_axis = false;
    bool m_wheel = false;
    bool m_step = false;
};

class TextInputProbe : public QtWayland::zwp_text_input_v3
{
public:
    explicit TextInputProbe(QWindow &window)
        : m_window(window)
    {
    }

    bool start(wl_display *display)
    {
        struct Globals {
            wl_seat *seat = nullptr;
            zwp_text_input_manager_v3 *manager = nullptr;
        } globals;
        static const wl_registry_listener listeners{
            [](void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t) {
                auto &bound = *static_cast<Globals *>(data);
                if (std::strcmp(interface, wl_seat_interface.name) == 0)
                    bound.seat = static_cast<wl_seat *>(wl_registry_bind(registry, name, &wl_seat_interface, 1));
                if (std::strcmp(interface, zwp_text_input_manager_v3_interface.name) == 0)
                    bound.manager = static_cast<zwp_text_input_manager_v3 *>(
                        wl_registry_bind(registry, name, &zwp_text_input_manager_v3_interface, 1));
            },
            [](void *, wl_registry *, uint32_t) {},
        };
        const std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{
            wl_display_get_registry(display), wl_registry_destroy,
        };
        wl_registry_add_listener(registry.get(), &listeners, &globals);
        if (wl_display_roundtrip(display) >= 0 && globals.seat && globals.manager)
            init(zwp_text_input_manager_v3_get_text_input(globals.manager, globals.seat));
        if (globals.manager)
            zwp_text_input_manager_v3_destroy(globals.manager);
        if (globals.seat)
            wl_seat_destroy(globals.seat);
        return isInitialized();
    }

    ~TextInputProbe() override
    {
        if (isInitialized())
            destroy();
    }

protected:
    void zwp_text_input_v3_enter(wl_surface *) override
    {
        enable();
        set_surrounding_text(QStringLiteral("text input before window focus"), 30, 30);
        commit();
        m_window.setTitle(QStringLiteral("IME enabled"));
    }

private:
    QWindow &m_window;
};

bool requestActivation(QWindow &window)
{
    auto *display = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()->display();
    auto *surface = window.nativeInterface<QNativeInterface::Private::QWaylandWindow>()->surface();
    using Manager = std::unique_ptr<xdg_activation_v1, decltype(&xdg_activation_v1_destroy)>;
    Manager manager{nullptr, xdg_activation_v1_destroy};
    static const wl_registry_listener globals{
        [](void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t) {
            if (std::strcmp(interface, xdg_activation_v1_interface.name) == 0)
                static_cast<Manager *>(data)->reset(static_cast<xdg_activation_v1 *>(
                    wl_registry_bind(registry, name, &xdg_activation_v1_interface, 1)));
        },
        [](void *, wl_registry *, uint32_t) {},
    };
    const std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{
        wl_display_get_registry(display), wl_registry_destroy,
    };
    wl_registry_add_listener(registry.get(), &globals, &manager);
    if (wl_display_roundtrip(display) < 0 || !manager) {
        qCritical("Expected xdg_activation_v1 in the nested Wayland registry");
        return false;
    }

    const std::unique_ptr<xdg_activation_token_v1, decltype(&xdg_activation_token_v1_destroy)> token{
        xdg_activation_v1_get_activation_token(manager.get()), xdg_activation_token_v1_destroy,
    };
    bool receivedToken = false;
    static const xdg_activation_token_v1_listener tokenEvents{
        [](void *data, xdg_activation_token_v1 *, const char *value) {
            *static_cast<bool *>(data) = value[0] != '\0';
        },
    };
    xdg_activation_token_v1_add_listener(token.get(), &tokenEvents, &receivedToken);
    xdg_activation_token_v1_set_surface(token.get(), surface);
    xdg_activation_token_v1_commit(token.get());
    if (wl_display_roundtrip(display) < 0 || !receivedToken) {
        qCritical("Expected an xdg activation token");
        return false;
    }

    xdg_activation_v1_activate(manager.get(), "", surface);
    qInfo("Requested activation with an empty token");
    return wl_display_roundtrip(display) >= 0;
}
} // namespace

class Window : public QRasterWindow
{
public:
    QWindow *dialog = nullptr;
    QWindow *popup = nullptr;
    QString copyText;
    bool reportPointer = false;
    bool destroyOnPress = false;

protected:
    void exposeEvent(QExposeEvent *event) override
    {
        QRasterWindow::exposeEvent(event);
        if (!copyText.isEmpty() && isExposed()) {
            QGuiApplication::clipboard()->setText(copyText);
            copyText.clear();
        }
        if (dialog && isExposed()) {
            QTimer::singleShot(0, dialog, &QWindow::show);
            dialog = nullptr;
        }
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (reportPointer && event->button() == Qt::LeftButton)
            m_pointerPressed = true;
        if (popup)
            popup->show();
        if (destroyOnPress)
            QTimer::singleShot(0, this, &QWindow::destroy);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (m_pointerPressed && event->button() == Qt::LeftButton) {
            m_pointerPressed = false;
            const bool inside = QRectF(QPointF(), size()).contains(event->position());
            setTitle(QStringLiteral("%1 %2").arg(inside ? "Click" : "Release").arg(++m_pointerEvents));
        }
    }

    void wheelEvent(QWheelEvent *event) override
    {
        if (reportPointer && event->angleDelta().y() == 120) {
            const QPoint point = event->position().toPoint();
            setTitle(QStringLiteral("Wheel %1 at %2,%3").arg(++m_pointerEvents).arg(point.x()).arg(point.y()));
        }
    }

    void paintEvent(QPaintEvent *) override { QPainter(this).fillRect(QRect(QPoint(), size()), Qt::darkCyan); }

private:
    bool m_pointerPressed = false;
    int m_pointerEvents = 0;
};

int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsSet("QOC_TEST_HARDWARE_INTEGRATION")
        && (!qEnvironmentVariableIsSet("QT_WAYLAND_HARDWARE_INTEGRATION")
            || qgetenv("QT_WAYLAND_HARDWARE_INTEGRATION") != qgetenv("QOC_TEST_HARDWARE_INTEGRATION"))) {
        qCritical("Unexpected QT_WAYLAND_HARDWARE_INTEGRATION in the nested client");
        return 1;
    }
    if (qEnvironmentVariableIsSet("QOC_TEST_NO_DMABUF") && !checkBufferGlobals())
        return 1;
    QGuiApplication app(argc, argv);
    PointerFrameProbe pointerProbe;
    const bool testPointer = qEnvironmentVariableIsSet("QOC_TEST_POINTER");
    if (testPointer && !pointerProbe.start(app.nativeInterface<QNativeInterface::QWaylandApplication>()->display()))
        return 1;
    app.setDesktopFileName(QStringLiteral("org.example.QocClient"));
    Window window;
    pointerProbe.window = &window;
    window.reportPointer = qEnvironmentVariableIsSet("QOC_TEST_REPORT_POINTER");
    window.destroyOnPress = qEnvironmentVariableIsSet("QOC_TEST_DESTROY_ON_PRESS");
    TextInputProbe textInputProbe(window);
    if (qEnvironmentVariableIsSet("QOC_TEST_IME")
        && !textInputProbe.start(app.nativeInterface<QNativeInterface::QWaylandApplication>()->display())) {
        qCritical("Could not bind text-input-v3");
        return 1;
    }
    window.setTitle(qEnvironmentVariable("QOC_TEST_TITLE", QStringLiteral("qoc-test-client")));
    window.resize(200, 150);
    if (qEnvironmentVariableIsSet("QOC_TEST_ACTIVATION")) {
        const int width = qEnvironmentVariableIntValue("QOC_TEST_ACTIVATION");
        QObject::connect(&window, &QWindow::widthChanged, &app, [&window, width](int newWidth) {
            if (newWidth == width) {
                QTimer::singleShot(0, &window, [&window] {
                    if (!requestActivation(window))
                        QCoreApplication::exit(1);
                });
            }
        });
    }
    Window dialog;
    Window popup;
    if (qEnvironmentVariableIsSet("QOC_TEST_TRANSIENTS")) {
        dialog.setTitle(QStringLiteral("Test dialog"));
        dialog.setTransientParent(&window);
        dialog.resize(160, 100);
        popup.setFlags(Qt::Popup);
        popup.setTransientParent(&window);
        popup.setGeometry(40, 40, 100, 80);
        window.popup = &popup;
        window.dialog = &dialog;
    }
    window.copyText = qEnvironmentVariable("QOC_TEST_COPY");
    // Exits with 0 once the selection offered to this client carries the expected UTF-8 text.
    if (const QByteArray expected = qgetenv("QOC_TEST_PASTE"); !expected.isEmpty()) {
        const auto check = [expected] {
            const QMimeData *data = QGuiApplication::clipboard()->mimeData();
            const QByteArray utf8 = data ? data->data(QStringLiteral("text/plain;charset=utf-8")) : QByteArray();
            qInfo("clipboard offers %s with UTF-8 text \"%s\"",
                  data ? qPrintable(data->formats().join(u' ')) : "nothing", utf8.constData());
            if (utf8 == expected)
                QCoreApplication::exit(0);
        };
        QObject::connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, &app, check);
    }
    QTimer::singleShot(qEnvironmentVariableIntValue("QOC_TEST_SHOW_DELAY"), &window, &QWindow::show);
    // Also terminate a forked client if the compositor test fails before closing it.
    QTimer::singleShot(20000, &app, [testPointer] {
        QCoreApplication::exit(testPointer || qEnvironmentVariableIsSet("QOC_TEST_PASTE") ? 1 : 0);
    });
    return app.exec();
}
