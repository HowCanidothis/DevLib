#ifndef WIDGETSHOVERBUTTON_H
#define WIDGETSHOVERBUTTON_H

#include <QPushButton>

#include <PropertiesModule/internal.hpp>

// Small round button shown on hover: the DockArea tab close button (DockTabCloser), the legend item button
// (VisualizationLegendItemWidget). Draws a plate circle with a soft shadow and the icon in its middle, tinted with the
// glyph color; the hover colors while under the mouse or down.
// Look and sizes come from the style sheet (style/style.qss, rule WidgetsHoverButton, tokens cHoverControl.*): the
// widget size by min/max-width/height, the icon size by qproperty-iconSize, the rest by the qproperties below. The
// icon is set by the user (setIcon, WidgetAbstractButtonWrapper::SetIcon or qproperty-icon by objectName).
// Without a style sheet: 18 x 18, plate 16, icon 14 x 14, palette colors, no tint and no shadow.
class WidgetsHoverButton : public QPushButton
{
    Q_OBJECT
    using Super = QPushButton;
    Q_PROPERTY(qint32 plateSize MEMBER PlateSize)
    Q_PROPERTY(QColor plateColor MEMBER PlateColor)
    Q_PROPERTY(QColor plateHoverColor MEMBER PlateHoverColor)
    Q_PROPERTY(QColor glyphColor MEMBER GlyphColor)
    Q_PROPERTY(QColor glyphHoverColor MEMBER GlyphHoverColor)
    Q_PROPERTY(QColor shadowColor MEMBER ShadowColor)

public:
    explicit WidgetsHoverButton(QWidget* parent = nullptr);

    LocalPropertyInt PlateSize;         // diameter of the plate circle (limited by the widget size), 16 by default
    LocalPropertyColor PlateColor;      // invalid: palette Button
    LocalPropertyColor PlateHoverColor; // under the mouse or down; invalid: palette Midlight
    LocalPropertyColor GlyphColor;      // icon tint; invalid: the icon as is
    LocalPropertyColor GlyphHoverColor; // icon tint under the mouse or down; invalid: GlyphColor
    LocalPropertyColor ShadowColor;     // soft shadow under the plate (its alpha scaled); invalid: no shadow

    // Hover colors: under the mouse or down.
    bool IsHighlighted() const;

protected:
    void paintEvent(QPaintEvent* event) override;
};

#endif // WIDGETSHOVERBUTTON_H
