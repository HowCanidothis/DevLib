#ifndef GTQUICKVIEW_H
#define GTQUICKVIEW_H

#include <QPointer>
#include <QQuickPaintedItem>

class GtRendererController;

// QML counterpart of GtView: shows the image the renderer draws offscreen (GtRendererController::GetCurrentImage)
// and forwards input to the controller with the same native-pixel conversion as GtView. No GL code here.
// QML: import DevLib.Graphics 1.0; GtView { controller: props.controller }
// The controller is owned on the C++ side (GtRendererControllerPtr of the view); the item keeps a QPointer,
// so a controller deleted first only leaves the item empty.
class GtQuickView : public QQuickPaintedItem
{
    Q_OBJECT
    using Super = QQuickPaintedItem;
    Q_PROPERTY(QObject* controller READ controller WRITE setController NOTIFY controllerChanged)

public:
    explicit GtQuickView(QQuickItem* parent = nullptr);

    QObject* controller() const;
    void setController(QObject* controller);
    void SetController(GtRendererController* controller);

    void paint(QPainter* painter) override;

signals:
    void controllerChanged();

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void geometryChanged(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    qreal devicePixelRatio() const;
    QPointF toNative(const QPointF& logical) const;
    void updateControllerSize();

private:
    QPointer<GtRendererController> m_controller;
    QMetaObject::Connection m_imageConnection;
    bool m_clicked;
};

#endif // GTQUICKVIEW_H
