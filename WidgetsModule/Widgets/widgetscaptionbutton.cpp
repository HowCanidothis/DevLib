#include "widgetscaptionbutton.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QStyleOptionButton>
#include <QStylePainter>
#include <QVBoxLayout>

WidgetsCaptionButton::WidgetsCaptionButton(QWidget* parent)
    : Super(parent)
    , ContentsPadding(8, 0, 1000)
    , ContentsSpacing(4, 0, 1000)
    , m_icon(new QLabel(this))
    , m_caption(new QLabel(this))
    , m_text(new QLabel(this))
    , m_iconKey(0)
{
    setCursor(Qt::PointingHandCursor);
    // Size policy - QPushButton default (Minimum, Fixed): fills a vertical panel; a header sets Fixed itself.

    // The labels only show: the press, hover and the menu belong to the button.
    for(auto* label : { m_icon, m_caption, m_text }) {
        label->setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    m_caption->setProperty("a_label", true);
    m_caption->hide();
    m_icon->hide();

    auto* layout = new QHBoxLayout(this);
    auto* textLayout = new QVBoxLayout();
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(0);
    textLayout->addWidget(m_caption);
    textLayout->addWidget(m_text);
    layout->addWidget(m_icon);
    layout->addLayout(textLayout, 1);

    // Sources and the handlers belong to this button: no MakeSafe.
    ContentsPadding.ConnectAndCall(CDL, [layout](qint32 padding) {
        layout->setContentsMargins(padding, 0, padding, 0);
    });
    ContentsSpacing.ConnectAndCall(CDL, [layout](qint32 spacing) {
        layout->setSpacing(spacing);
    });
}

QSize WidgetsCaptionButton::sizeHint() const
{
    if(layout() == nullptr) { // not built yet (constructor)
        return Super::sizeHint();
    }
    // Not Super::minimumSizeHint(): QPushButton::minimumSizeHint() calls sizeHint() (endless recursion).
    return layout()->totalSizeHint();
}

QSize WidgetsCaptionButton::minimumSizeHint() const
{
    if(layout() == nullptr) {
        return Super::minimumSizeHint();
    }
    return layout()->totalMinimumSize();
}

bool WidgetsCaptionButton::event(QEvent* event)
{
    switch(event->type()) {
    case QEvent::Polish:
    case QEvent::Show:
    case QEvent::LanguageChange:
        syncContents();
        break;
    default:
        break;
    }
    return Super::event(event);
}

void WidgetsCaptionButton::syncContents()
{
    if(m_text->text() != text()) {
        m_text->setText(text());
    }
    const QIcon buttonIcon = icon();
    if(buttonIcon.cacheKey() != m_iconKey) {
        m_iconKey = buttonIcon.cacheKey();
        m_icon->setPixmap(buttonIcon.isNull() ? QPixmap() : buttonIcon.pixmap(iconSize()));
        m_icon->setVisible(!buttonIcon.isNull());
    }
    const bool hasCaption = !m_caption->text().isEmpty();
    if(m_caption->isVisibleTo(this) != hasCaption) {
        m_caption->setVisible(hasCaption);
    }
}

void WidgetsCaptionButton::paintEvent(QPaintEvent*)
{
    // text() / icon() may have changed since the last paint (setText / setIcon have no signal): move them to the labels.
    syncContents();
    // Only the panel of the button (QSS background, border, radius); text and icon are in the labels.
    QStylePainter painter(this);
    QStyleOptionButton option;
    initStyleOption(&option);
    option.text.clear();
    option.icon = QIcon();
    option.features &= ~QStyleOptionButton::HasMenu;
    painter.drawControl(QStyle::CE_PushButtonBevel, option);
}
