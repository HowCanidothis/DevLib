#include "gtquickview.h"

#include <QCoreApplication>
#include <QPainter>
#include <QQuickWindow>
#include <QtQml>

#include <GraphicsToolsModule/gtrenderercontroller.h>

static void gtQuickViewRegisterQmlType()
{
    qmlRegisterType<GtQuickView>("DevLib.Graphics", 1, 0, "GtView");
}
Q_COREAPP_STARTUP_FUNCTION(gtQuickViewRegisterQmlType)

GtQuickView::GtQuickView(QQuickItem* parent)
    : Super(parent)
    , m_clicked(false)
{
    setAcceptedMouseButtons(Qt::AllButtons);
    setAcceptHoverEvents(true);
    setActiveFocusOnTab(true);
    setFillColor(Qt::black);
    setOpaquePainting(true);
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
}

QObject* GtQuickView::controller() const
{
    return m_controller.data();
}

void GtQuickView::setController(QObject* controller)
{
    auto* typed = qobject_cast<GtRendererController*>(controller);
    Q_ASSERT(controller == nullptr || typed != nullptr);
    if(typed == m_controller.data()) {
        return;
    }
    disconnect(m_imageConnection);
    m_controller = typed;
    if(m_controller != nullptr) {
        m_imageConnection = connect(m_controller.data(), &GtRendererController::imageUpdated, this, [this]{ update(); });
        updateControllerSize();
    }
    update();
    emit controllerChanged();
}

void GtQuickView::SetController(GtRendererController* controller)
{
    setController(static_cast<QObject*>(controller));
}

void GtQuickView::paint(QPainter* painter)
{
    if(m_controller == nullptr) {
        return;
    }
    painter->drawImage(boundingRect(), m_controller->GetCurrentImage());
}

qreal GtQuickView::devicePixelRatio() const
{
    auto* quickWindow = window();
    return quickWindow != nullptr ? quickWindow->effectiveDevicePixelRatio() : 1.0;
}

QPointF GtQuickView::toNative(const QPointF& logical) const
{
    return logical * devicePixelRatio();
}

void GtQuickView::updateControllerSize()
{
    // Before the layout the item is 0x0: the controller would create an empty frame buffer (Resize is delayed, last wins)
    if(m_controller == nullptr || window() == nullptr || width() <= 0 || height() <= 0) {
        return;
    }
    auto scale = devicePixelRatio();
    m_controller->SetScaleFactor(scale);
    m_controller->Resize(qRound(width() * scale), qRound(height() * scale));
}

void GtQuickView::mousePressEvent(QMouseEvent* event)
{
    if(m_controller == nullptr) {
        event->ignore();
        return;
    }
    forceActiveFocus(Qt::MouseFocusReason);
    QMouseEvent e(event->type(), toNative(event->localPos()), event->button(), event->buttons(), event->modifiers());
    m_clicked = true;
    m_controller->MousePressEvent(&e);
}

void GtQuickView::mouseMoveEvent(QMouseEvent* event)
{
    if(m_controller == nullptr) {
        return;
    }
    QMouseEvent e(event->type(), toNative(event->localPos()), event->button(), event->buttons(), event->modifiers());
    m_clicked = false;
    m_controller->MouseMoveEvent(&e);
}

void GtQuickView::mouseReleaseEvent(QMouseEvent* event)
{
    if(m_controller == nullptr) {
        return;
    }
    QMouseEvent e(event->type(), toNative(event->localPos()), event->button(), event->buttons(), event->modifiers());
    // Same as GtView: a press without a move in between is a click, not a release.
    if(m_clicked) {
        m_controller->MouseClickedEvent(&e);
    } else {
        m_controller->MouseReleaseEvent(&e);
    }
    m_clicked = false;
}

void GtQuickView::mouseDoubleClickEvent(QMouseEvent* event)
{
    if(m_controller == nullptr) {
        return;
    }
    QMouseEvent e(event->type(), toNative(event->localPos()), event->button(), event->buttons(), event->modifiers());
    m_controller->MouseDoubleClickEvent(&e);
}

void GtQuickView::hoverMoveEvent(QHoverEvent* event)
{
    if(m_controller == nullptr) {
        return;
    }
    // GtView takes the focus on any mouse move (keys go to the controller without a click); kept for the same behaviour.
    if(!hasActiveFocus()) {
        forceActiveFocus(Qt::MouseFocusReason);
    }
    QMouseEvent e(QEvent::MouseMove, toNative(event->posF()), Qt::NoButton, Qt::NoButton, event->modifiers());
    m_clicked = false;
    m_controller->MouseMoveEvent(&e);
}

void GtQuickView::hoverLeaveEvent(QHoverEvent* event)
{
    Q_UNUSED(event)
    if(m_controller == nullptr) {
        return;
    }
    QEvent e(QEvent::Leave);
    m_controller->LeaveEvent(&e);
}

void GtQuickView::wheelEvent(QWheelEvent* event)
{
    if(m_controller == nullptr) {
        event->ignore();
        return;
    }
    QWheelEvent e(toNative(event->position()), event->globalPosition(), event->pixelDelta(), event->angleDelta(),
                  event->buttons(), event->modifiers(), event->phase(), event->inverted());
    m_controller->WheelEvent(&e);
}

void GtQuickView::keyPressEvent(QKeyEvent* event)
{
    // Tab / Backtab move the focus out of the view, as with GtView
    if(m_controller == nullptr || event->key() == Qt::Key_Tab || event->key() == Qt::Key_Backtab) {
        event->ignore();
        return;
    }
    m_controller->KeyPressEvent(event);
}

void GtQuickView::keyReleaseEvent(QKeyEvent* event)
{
    if(m_controller == nullptr) {
        event->ignore();
        return;
    }
    m_controller->KeyReleaseEvent(event);
}

void GtQuickView::geometryChanged(const QRectF& newGeometry, const QRectF& oldGeometry)
{
    Super::geometryChanged(newGeometry, oldGeometry);
    if(newGeometry.size() != oldGeometry.size()) {
        updateControllerSize();
    }
}

void GtQuickView::itemChange(ItemChange change, const ItemChangeData& value)
{
    Super::itemChange(change, value);
    if(change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
        updateControllerSize();
    }
}
