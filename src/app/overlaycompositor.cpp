// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlaycompositor.h"

#include "datacontrolmanagerv1.h"
#include "textinputmanagerv3.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QWaylandSeat>

OverlayCompositor::OverlayCompositor(QObject *parent)
    : QWaylandQuickCompositor(parent)
    , m_textInput(new TextInputManagerV3(this))
    , m_dataControl(new DataControlManagerV1(this))
{
    setRetainedSelectionEnabled(true);
    // Comes back through retainedSelectionReceived(), which also sends it to the outer clipboard.
    connect(m_dataControl, &DataControlManagerV1::selectionReceived, this,
            [this](const QMimeData &data) { overrideSelection(&data); });
}

void OverlayCompositor::create()
{
    QWaylandQuickCompositor::create();
    connect(defaultSeat(), &QWaylandSeat::keyboardFocusChanged, m_textInput,
            [this](QWaylandSurface *now, QWaylandSurface *) { m_textInput->setFocus(now); });
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &OverlayCompositor::outerClipboardChanged);
    outerClipboardChanged();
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
    const QByteArray fingerprint = qoc::clipboardFingerprint(*outer);
    if (!m_clipboardGuard.shouldForward(qoc::ClipboardSide::Outer, fingerprint))
        return;
    const auto copy = qoc::copySyncable(*outer);
    if (!copy)
        return;
    m_clipboardGuard.wrote(qoc::ClipboardSide::Inner, fingerprint);
    overrideSelection(copy.get());
}

void OverlayCompositor::retainedSelectionReceived(QMimeData *mimeData)
{
    m_dataControl->setSelection(*mimeData);
    const QByteArray fingerprint = qoc::clipboardFingerprint(*mimeData);
    if (!m_clipboardGuard.shouldForward(qoc::ClipboardSide::Inner, fingerprint))
        return;
    auto copy = qoc::copySyncable(*mimeData);
    if (!copy)
        return;
    m_clipboardGuard.wrote(qoc::ClipboardSide::Outer, fingerprint);
    QGuiApplication::clipboard()->setMimeData(copy.release(), QClipboard::Clipboard);
}
