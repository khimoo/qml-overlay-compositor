// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal shm Wayland client for the integration test.
#include <QGuiApplication>
#include <QPainter>
#include <QRasterWindow>

class Window : public QRasterWindow
{
protected:
    void paintEvent(QPaintEvent *) override { QPainter(this).fillRect(QRect(QPoint(), size()), Qt::darkCyan); }
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    Window window;
    window.setTitle(QStringLiteral("qoc-test-client"));
    window.resize(200, 150);
    window.show();
    return app.exec();
}
