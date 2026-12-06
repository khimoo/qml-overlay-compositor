// SPDX-License-Identifier: GPL-3.0-or-later
#include <qpa/qplatforminputcontext.h>
#include <qpa/qplatforminputcontextplugin_p.h>

class InputContext : public QPlatformInputContext
{
public:
    bool isValid() const override { return true; }
    bool isInputPanelVisible() const override { return m_visible; }

    void showInputPanel() override
    {
        m_visible = true;
        emitInputPanelVisibleChanged();
    }

    void reset() override
    {
        m_visible = false;
        emitInputPanelVisibleChanged();
    }

private:
    bool m_visible = false;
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
