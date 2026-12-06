// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlaycompositor.h"

#include "datacontrolmanagerv1.h"
#include "overlayruntime.h"
#include "textinputmanagerv3.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QScopedValueRollback>
#include <QWaylandClient>
#include <QWaylandSeat>
#include <QWaylandSurface>

#include <wayland-server-core.h>

#include <cstring>

namespace {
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

void OverlayCompositor::clearClientKeyboardFocus()
{
    if (auto *seat = defaultSeat())
        seat->setKeyboardFocus(nullptr);
}

void OverlayCompositor::clearClientMouseFocus()
{
    if (auto *seat = defaultSeat())
        seat->setMouseFocus(nullptr);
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
