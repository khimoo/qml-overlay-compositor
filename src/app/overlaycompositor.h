// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "clipboardsync.h"

#include <QQmlEngine>
#include <QWaylandQuickCompositor>

class DataControlManagerV1;
class QWaylandSurface;
class TextInputManagerV3;

// WaylandCompositor with the overlay's own protocol support: text-input-v3 relayed to the
// host input method, and the clipboard mirrored between the outer session and the clients,
// including clipboard tools that use wlr-data-control instead of a window.
class OverlayCompositor : public QWaylandQuickCompositor
{
    Q_OBJECT
    QML_ELEMENT
    // Same role as WaylandCompositor's default property, which the C++ base class lacks:
    // holds extensions, outputs and anything else declared inside the element.
    Q_PROPERTY(QQmlListProperty<QObject> data READ data DESIGNABLE false)
    Q_CLASSINFO("DefaultProperty", "data")

public:
    explicit OverlayCompositor(QObject *parent = nullptr);

    QQmlListProperty<QObject> data() { return QQmlListProperty<QObject>(this, &m_objects); }

    void create() override;
    Q_INVOKABLE void clearClientKeyboardFocus();
    Q_INVOKABLE void releaseClientButtonsAndClearMouseFocus(Qt::Edges edges);

signals:
    void surfaceActivationRequested(QWaylandSurface *surface);

protected:
    void retainedSelectionReceived(QMimeData *mimeData) override;
    QWaylandSeat *createSeat() override;
    QWaylandPointer *createPointerDevice(QWaylandSeat *seat) override;

private:
    void outerClipboardChanged();
    void takeSelection(const QMimeData &data);
    void offerOwnSelection(QWaylandSurface *focus);

    QList<QObject *> m_objects;
    TextInputManagerV3 *m_textInput;
    DataControlManagerV1 *m_dataControl;
    qoc::ClipboardLoopGuard m_clipboardGuard;
    bool m_takingSelection = false;
    // The selection came from overrideSelection(), not from a client's wl_data_source.
    bool m_ownsSelection = false;
};
