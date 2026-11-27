#include "widgetshoverbutton.h"

#include <QPainter>
#include <QPixmap>

namespace {
constexpr qint32 DefaultButtonSize = 18;
constexpr qint32 DefaultPlateSize = 16;
constexpr qint32 DefaultIconSize = 14;
}

WidgetsHoverButton::WidgetsHoverButton(QWidget* parent)
    : Super(parent)
    , PlateSize(DefaultPlateSize, 0, 1024)
{
    // Repainted on enter and leave (hover colors); the style sheet sets the size, the icon size and the colors.
    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::NoFocus);
    setCursor(Qt::PointingHandCursor);
    setFixedSize(DefaultButtonSize, DefaultButtonSize);
    setIconSize(QSize(DefaultIconSize, DefaultIconSize));

    // Sources and the handler belong to this button: no MakeSafe.
    auto repaint = [this]{ update(); };
    PlateSize.OnChanged.Connect(CDL, repaint);
    PlateColor.OnChanged.Connect(CDL, repaint);
    PlateHoverColor.OnChanged.Connect(CDL, repaint);
    GlyphColor.OnChanged.Connect(CDL, repaint);
    GlyphHoverColor.OnChanged.Connect(CDL, repaint);
    ShadowColor.OnChanged.Connect(CDL, repaint);
}

bool WidgetsHoverButton::IsHighlighted() const
{
    return isDown() || underMouse();
}

void WidgetsHoverButton::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const bool highlighted = IsHighlighted();
    const auto styled = [this](const QColor& color, QPalette::ColorRole role) {
        return color.isValid() ? color : palette().color(role);
    };

    const QPointF center = QRectF(rect()).center();
    const qreal diameter = std::min<qreal>(PlateSize.Native(), std::min(width(), height()));
    const QRectF circle(center.x() - diameter / 2.0, center.y() - diameter / 2.0, diameter, diameter);
    painter.setPen(Qt::NoPen);
    const QColor& shadowColor = ShadowColor.Native();
    if(shadowColor.isValid()) {
        // Soft shadow: two layers shifted down under the plate (as the DockArea hover controls).
        QColor shadow = shadowColor;
        const qint32 alpha = shadow.alpha();
        shadow.setAlpha(alpha / 3);
        painter.setBrush(shadow);
        painter.drawEllipse(circle.adjusted(-1.0, 0.0, 1.0, 2.0));
        shadow.setAlpha(alpha / 2);
        painter.setBrush(shadow);
        painter.drawEllipse(circle.adjusted(-0.5, 0.0, 0.5, 1.0));
    }
    painter.setBrush(highlighted ? styled(PlateHoverColor.Native(), QPalette::Midlight) : styled(PlateColor.Native(), QPalette::Button));
    painter.drawEllipse(circle);

    const QIcon& buttonIcon = icon();
    const QSize size = iconSize();
    if(buttonIcon.isNull() || size.isEmpty()) {
        return;
    }
    QPixmap pixmap = buttonIcon.pixmap(size, isEnabled() ? QIcon::Normal : QIcon::Disabled);
    if(pixmap.isNull()) {
        return;
    }
    const QColor tint = highlighted && GlyphHoverColor.Native().isValid() ? GlyphHoverColor.Native() : GlyphColor.Native();
    if(tint.isValid()) {
        // The icon as a mask: its alpha kept, the color replaced.
        QPainter tintPainter(&pixmap);
        tintPainter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tintPainter.fillRect(pixmap.rect(), tint);
    }
    const QRectF iconRect(center.x() - size.width() / 2.0, center.y() - size.height() / 2.0, size.width(), size.height());
    painter.drawPixmap(iconRect, pixmap, QRectF(pixmap.rect()));
}
