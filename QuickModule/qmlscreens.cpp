#include "qmlscreens.h"

#include <QGuiApplication>
#include <QScreen>
#include <QWindow>

QmlScreens::QmlScreens(QObject* parent)
    : QObject(parent)
{

}

QRect QmlScreens::enter(QObject* window, qreal x, qreal y) const
{
    auto* popup = qobject_cast<QWindow*>(window);
    Q_ASSERT(popup != nullptr);
    QScreen* screen = QGuiApplication::screenAt(QPointF(x, y).toPoint());
    if(screen == nullptr) {
        screen = popup->screen();
    } else if(popup->screen() != screen) {
        popup->setScreen(screen); // the scale of the monitor is known before the window gets its position
    }
    return screen->availableGeometry();
}
