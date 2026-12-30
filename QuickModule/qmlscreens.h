#ifndef QMLSCREENS_H
#define QMLSCREENS_H

#include <QObject>
#include <QRect>

// Monitors for QML: the context property "Screens" (root context of QmlEngine). The attached Screen of a Window is the monitor
// of that window itself: a hidden popup window keeps the monitor it was shown on, not the one its field is on now.
class QmlScreens : public QObject
{
    Q_OBJECT
public:
    explicit QmlScreens(QObject* parent = nullptr);

    // Moves the window (a hidden popup) to the monitor of the global point (x, y); returns the work area of that monitor.
    // A point outside every monitor (a field at the edge of the desktop): the monitor stays.
    Q_INVOKABLE QRect enter(QObject* window, qreal x, qreal y) const;
};

#endif // QMLSCREENS_H
