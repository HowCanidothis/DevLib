#ifndef WIDGETSCAPTIONBUTTON_H
#define WIDGETSCAPTIONBUTTON_H

#include <QPushButton>

#include <PropertiesModule/internal.hpp>

class QLabel;

// Default button with an icon and up to two lines of text: a small grey caption on top (QLabel a_label: cFont.small,
// ctext.label) and the main text under it (cFont.text, ctext.active). Example: the wellbore of the window header
// ("Rig Name" / "Well / Wellbore"); without a caption - one line (TreeIntroActionsBar buttons).
// The main text and the icon are the button's own text() and icon(): set by .ui (promote QPushButton), by
// WidgetPushButtonWrapper SetText / SetIcon or by qproperty-icon; the button shows them in its labels and paints only
// its panel. The caption is CaptionLabel() (WidgetLabelWrapper(...).SetText(TR(...))); empty - hidden.
// Hover, open, radius, disabled look come from the default QPushButton rule (style.qss). The inner layout is not
// styled by QSS: its paddings are the qproperties below (rule WidgetsCaptionButton, tokens cControl.paddingN and
// cControl.spacingN). Size - by the inner layout.
class WidgetsCaptionButton : public QPushButton
{
    Q_OBJECT
    using Super = QPushButton;
    Q_PROPERTY(qint32 contentsPadding MEMBER ContentsPadding)
    Q_PROPERTY(qint32 contentsSpacing MEMBER ContentsSpacing)

public:
    explicit WidgetsCaptionButton(QWidget* parent = nullptr);

    LocalPropertyInt ContentsPadding; // left and right padding of the contents, 8 by default
    LocalPropertyInt ContentsSpacing; // gap between the icon and the text, 4 by default

    QLabel* CaptionLabel() const { return m_caption; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    // Text, icon and the caption visibility follow the button (no change signal for text / icon in QAbstractButton).
    void syncContents();

private:
    QLabel* m_icon;
    QLabel* m_caption;
    QLabel* m_text;
    qint64 m_iconKey;
};

#endif // WIDGETSCAPTIONBUTTON_H
