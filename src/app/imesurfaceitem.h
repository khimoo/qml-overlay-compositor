// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPointer>
#include <QQmlEngine>
#include <QWaylandQuickShellSurfaceItem>

class QWaylandXdgPopup;
class QWaylandXdgSurface;
class TextInputManagerV3;
class TextInputV3;

// ShellSurfaceItem that
// - answers the host window's input method from the client's text-input-v3 state, so fcitx5
//   on the outer compositor edits text inside nested clients, and
// - puts xdg popups under `popupHost` instead of under itself, so a card can clip its
//   surface to rounded corners while menus still extend past the card edge.
class ImeSurfaceItem : public QWaylandQuickShellSurfaceItem
{
    Q_OBJECT
    QML_ELEMENT
    // Must share this item's origin. Defaults to this item.
    Q_PROPERTY(QQuickItem *popupHost READ popupHost WRITE setPopupHost NOTIFY popupHostChanged)

public:
    explicit ImeSurfaceItem(QQuickItem *parent = nullptr);

    QQuickItem *popupHost() const { return m_popupHost; }
    void setPopupHost(QQuickItem *host);

    using QWaylandQuickShellSurfaceItem::inputMethodQuery;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

signals:
    void popupHostChanged();

protected:
    void inputMethodEvent(QInputMethodEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    TextInputV3 *activeTextInput() const;
    void watchTextInput();
    void applyTextInputState(QWaylandSurface *surface, bool enabledChanged);
    void watchPopups();
    void createPopupItem(QWaylandXdgPopup *popup, QWaylandXdgSurface *xdgSurface);

    QPointer<QQuickItem> m_popupHost;
    QPointer<TextInputManagerV3> m_textInput;
    QMetaObject::Connection m_windowActiveConnection;
    QMetaObject::Connection m_popupConnection;
};
