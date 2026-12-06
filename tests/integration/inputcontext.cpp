// SPDX-License-Identifier: GPL-3.0-or-later
#include <qpa/qplatforminputcontext.h>
#include <qpa/qplatforminputcontextplugin_p.h>

// Mirror QWaylandInputContext (text-input-v3 v1): enable/disable happens only inside
// setFocusObject() when m_focusObject changes, and showInputPanel() is a no-op.
class InputContext : public QPlatformInputContext
{
public:
    bool isValid() const override { return true; }
    bool isInputPanelVisible() const override { return m_enabled; }

    void setFocusObject(QObject *object) override
    {
        if (m_focusObject == object)
            return;
        m_focusObject = object;
        const bool next = object && inputMethodAccepted();
        if (m_enabled == next)
            return;
        m_enabled = next;
        emitInputPanelVisibleChanged();
    }

private:
    QObject *m_focusObject = nullptr;
    bool m_enabled = false;
};

class InputContextPlugin : public QPlatformInputContextPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QPlatformInputContextFactoryInterface_iid FILE "inputcontext.json")

public:
    QPlatformInputContext *create(const QString &, const QStringList &) override
    {
        return new InputContext;
    }
};

#include "inputcontext.moc"
