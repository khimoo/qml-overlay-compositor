// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlaycompositor.h"

#include "datacontrolmanagerv1.h"
#include "overlayruntime.h"
#include "textinputmanagerv3.h"
#include "xdgactivationv1.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QPointer>
#include <QScopedValueRollback>
#include <QWaylandClient>
#include <QWaylandSeat>
#include <QWaylandSurface>
#include <QtWaylandCompositor/private/qwaylandpointer_p.h>
#include <QtWaylandCompositor/private/qwaylandseat_p.h>

#include <wayland-server-core.h>

#include <cstring>
#include <utility>

namespace {
class OverlaySeat final : public QWaylandSeat
{
public:
    explicit OverlaySeat(QWaylandCompositor *compositor)
        : QWaylandSeat(compositor, {})
    {
    }

    void initialize() override
    {
        auto *seat = QWaylandSeatPrivate::get(this);
        if (seat->isGlobal())
            return;
        seat->init(compositor()->display(), WL_POINTER_FRAME_SINCE_VERSION);
        seat->setCapabilities(DefaultCapabilities);
    }
};

class OverlayPointer final : public QWaylandPointer
{
public:
    explicit OverlayPointer(QWaylandSeat *seat)
        : QWaylandPointer(seat)
    {
        // Qt sends leave from its own mouseFocusChanged slot before this connection runs.
        connect(seat, &QWaylandSeat::mouseFocusChanged, this, [this](QWaylandView *now) {
            if (m_entered && (!now || now->surface() != m_entered)) {
                if (!m_entered->isDestroyed())
                    sendFrames(m_entered);
                m_entered.clear();
            }
        });
        // Qt zeroes its button count without a release when the entered surface is destroyed.
        connect(this, &QWaylandPointer::buttonPressedChanged, this, [this] {
            if (!isButtonPressed())
                m_pressedButtons.clear();
        });
    }

    uint sendMousePressEvent(Qt::MouseButton button) override
    {
        if (!mouseFocus() || !mouseFocus()->surface())
            return 0;
        m_pressedButtons.append(button);
        const uint serial = QWaylandPointer::sendMousePressEvent(button);
        if (serial)
            sendFrames(mouseFocus()->surface());
        return serial;
    }

    uint sendMouseReleaseEvent(Qt::MouseButton button) override
    {
        if (!isButtonPressed() || !m_pressedButtons.removeOne(button))
            return 0;
        const uint serial = QWaylandPointer::sendMouseReleaseEvent(button);
        if (serial)
            sendFrames(mouseFocus()->surface());
        return serial;
    }

    void releasePressedButtonsOutsideSurface(Qt::Edges edges)
    {
        const auto buttons = std::exchange(m_pressedButtons, {});
        if (buttons.isEmpty())
            return;
        auto *focus = mouseFocus();
        const QPointer<QWaylandSurface> surface = focus ? focus->surface() : nullptr;
        if (surface) {
            QPointF outside = currentLocalPosition();
            const QSize size = surface->destinationSize();
            if (edges == Qt::Edges{} || edges.testFlag(Qt::LeftEdge))
                outside.setX(-1);
            else if (edges.testFlag(Qt::RightEdge))
                outside.setX(size.width() + 1);
            if (edges.testFlag(Qt::TopEdge))
                outside.setY(-1);
            else if (edges.testFlag(Qt::BottomEdge))
                outside.setY(size.height() + 1);
            QWaylandPointer::sendMouseMoveEvent(focus, outside, currentSpacePosition());
        }

        for (auto button : buttons)
            QWaylandPointer::sendMouseReleaseEvent(button);
        if (surface)
            sendFrames(surface);
    }

    void sendMouseMoveEvent(QWaylandView *view, const QPointF &local, const QPointF &output) override
    {
        QWaylandPointer::sendMouseMoveEvent(view, local, output);
        if (const auto *focus = mouseFocus()) {
            m_entered = focus->surface();
            sendFrames(m_entered);
        }
    }

    void sendMouseWheelEvent(Qt::Orientation orientation, int delta) override
    {
        if (!m_entered || delta == 0)
            return;
        const uint32_t axis = orientation == Qt::Horizontal ? WL_POINTER_AXIS_HORIZONTAL_SCROLL
                                                            : WL_POINTER_AXIS_VERTICAL_SCROLL;
        const uint32_t time = compositor()->currentTimeMsecs();
        constexpr int anglePerNotch = 120;
        for (const auto *resource : resourcesFor(m_entered)) {
            auto *handle = resource->handle;
            if (resource->version() >= WL_POINTER_AXIS_SOURCE_SINCE_VERSION) {
                wl_pointer_send_axis_source(handle, WL_POINTER_AXIS_SOURCE_WHEEL);
                if (delta % anglePerNotch == 0)
                    wl_pointer_send_axis_discrete(handle, axis, -delta / anglePerNotch);
            }
            wl_pointer_send_axis(handle, time, axis, wl_fixed_from_double(-delta / 12.0));
            sendFrame(handle);
        }
    }

    void addClient(QWaylandClient *client, uint32_t id, uint32_t version) override
    {
        QWaylandPointer::addClient(client, id, version);
        if (m_entered && m_entered->client() == client)
            sendFrame(wl_client_get_object(client->client(), id));
    }

private:
    QList<QtWaylandServer::wl_pointer::Resource *> resourcesFor(QWaylandSurface *surface)
    {
        const auto *pointer = static_cast<QWaylandPointerPrivate *>(QObjectPrivate::get(this));
        return pointer->resourceMap().values(surface->waylandClient());
    }

    static void sendFrame(wl_resource *resource)
    {
        if (wl_resource_get_version(resource) >= WL_POINTER_FRAME_SINCE_VERSION)
            wl_pointer_send_frame(resource);
    }

    void sendFrames(QWaylandSurface *surface)
    {
        for (const auto *resource : resourcesFor(surface))
            sendFrame(resource->handle);
    }

    QPointer<QWaylandSurface> m_entered;
    QList<Qt::MouseButton> m_pressedButtons;
};

bool hasDataDevice(wl_client *client)
{
    bool found = false;
    wl_client_for_each_resource(client, [](wl_resource *resource, void *data) {
        if (std::strcmp(wl_resource_get_class(resource), "wl_data_device") != 0)
            return WL_ITERATOR_CONTINUE;
        *static_cast<bool *>(data) = true;
        return WL_ITERATOR_STOP;
    }, &found);
    return found;
}
} // namespace

OverlayCompositor::OverlayCompositor(QObject *parent)
    : QWaylandQuickCompositor(parent)
    , m_textInput(new TextInputManagerV3(this))
    , m_dataControl(new DataControlManagerV1(this))
{
    setRetainedSelectionEnabled(true);
    // Comes back through retainedSelectionReceived(), which also sends it to the outer clipboard.
    connect(m_dataControl, &DataControlManagerV1::selectionReceived, this, &OverlayCompositor::takeSelection);
    connect(new XdgActivationV1(this), &XdgActivationV1::activationRequested,
            this, &OverlayCompositor::surfaceActivationRequested);
}

void OverlayCompositor::create()
{
    QWaylandQuickCompositor::create();
    connect(defaultSeat(), &QWaylandSeat::keyboardFocusChanged, m_textInput,
            [this](QWaylandSurface *now, QWaylandSurface *) {
                m_textInput->setFocus(now);
                offerOwnSelection(now);
            });
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &OverlayCompositor::outerClipboardChanged);
    outerClipboardChanged();
    if (OverlayRuntime *runtime = OverlayRuntime::instance())
        runtime->setNestedDisplayReady();
}

QWaylandSeat *OverlayCompositor::createSeat()
{
    return new OverlaySeat(this);
}

QWaylandPointer *OverlayCompositor::createPointerDevice(QWaylandSeat *seat)
{
    return new OverlayPointer(seat);
}

void OverlayCompositor::clearClientKeyboardFocus()
{
    if (auto *seat = defaultSeat())
        seat->setKeyboardFocus(nullptr);
}

void OverlayCompositor::releaseClientButtonsAndClearMouseFocus(Qt::Edges edges)
{
    if (auto *seat = defaultSeat()) {
        if (auto *pointer = static_cast<OverlayPointer *>(seat->pointer()))
            pointer->releasePressedButtonsOutsideSurface(edges);
        seat->setMouseFocus(nullptr);
    }
}

void OverlayCompositor::outerClipboardChanged()
{
    const QMimeData *outer = QGuiApplication::clipboard()->mimeData(QClipboard::Clipboard);
    if (!outer)
        return;
    if (!m_clipboardGuard.shouldForward(qoc::clipboardFingerprint(*outer)))
        return;
    if (const auto copy = qoc::copySyncable(*outer))
        takeSelection(*copy);
}

void OverlayCompositor::takeSelection(const QMimeData &data)
{
    const QScopedValueRollback taking(m_takingSelection, true);
    overrideSelection(&data);
}

void OverlayCompositor::offerOwnSelection(QWaylandSurface *focus)
{
    // QtWayland sends a newly focused client only a selection that a client set; the one from
    // overrideSelection() reaches just the client focused at that moment.
    if (m_ownsSelection && focus && hasDataDevice(focus->client()->client()))
        focus->updateSelection();
}

void OverlayCompositor::retainedSelectionReceived(QMimeData *mimeData)
{
    m_ownsSelection = m_takingSelection;
    m_dataControl->setSelection(*mimeData);
    if (!m_clipboardGuard.shouldForward(qoc::clipboardFingerprint(*mimeData)))
        return;
    if (auto copy = qoc::copySyncable(*mimeData))
        QGuiApplication::clipboard()->setMimeData(copy.release(), QClipboard::Clipboard);
}
