#include "widgetselidedlabel.h"

#include <QEvent>
#include <QPainter>
#include <QStyle>
#include <QVariant>

WidgetsElidedLabel::WidgetsElidedLabel(QWidget* parent)
    : WidgetsElidedLabel(QString(), parent)
{
}

WidgetsElidedLabel::WidgetsElidedLabel(const QString& text, QWidget* parent)
    : Super(text, parent)
{
    // Plain one line: the cut is computed on the text as it is drawn (rich text has no plain width).
    setTextFormat(Qt::PlainText);
    setWordWrap(false);
    // Shrinks down to the ellipsis, grows up to the full text; the extra room of a row goes to its stretch, not here.
    setSizePolicy(QSizePolicy::Preferred, sizePolicy().verticalPolicy());
    setProperty("a_elided", false);
    setProperty("a_uiState", QStringLiteral("elided=0"));
    updateElided();
}

void WidgetsElidedLabel::SetAutoToolTip(bool autoToolTip)
{
    if(m_autoToolTip == autoToolTip) {
        return;
    }
    m_autoToolTip = autoToolTip;
    if(!autoToolTip && m_ownToolTip) {
        setToolTip(QString()); // the caller composes the tool tip from now on
        m_ownToolTip = false;
    }
    updateElided();
}

QSize WidgetsElidedLabel::minimumSizeHint() const
{
    // QLabel (one line): the full text plus the margins, indent and style sheet box; the text part is replaced by the
    // ellipsis, so a layout may shrink the label to "…" (it draws the cut text then, never a clipped one).
    QSize result = Super::minimumSizeHint();
    const QFontMetrics metrics = fontMetrics();
    const qint32 textWidth = metrics.horizontalAdvance(text());
    const qint32 ellipsisWidth = metrics.horizontalAdvance(QChar(0x2026));
    result.setWidth(qMax(0, result.width() - textWidth + qMin(textWidth, ellipsisWidth)));
    return result;
}

void WidgetsElidedLabel::setText(const QString& text)
{
    Super::setText(text);
    updateElided();
}

QRect WidgetsElidedLabel::textRect() const
{
    // The text rectangle of QLabel::paintEvent (Qt 5.15 qlabel.cpp: contentsRect, margin, indent on the aligned side).
    QRect rect = contentsRect().adjusted(margin(), margin(), -margin(), -margin());
    qint32 indentWidth = indent();
    if(indentWidth < 0 && frameWidth() > 0) {
        indentWidth = fontMetrics().horizontalAdvance(QLatin1Char('x')) / 2;
    }
    if(indentWidth > 0) {
        const Qt::Alignment align = QStyle::visualAlignment(layoutDirection(), alignment());
        if(align & Qt::AlignLeft) {
            rect.setLeft(rect.left() + indentWidth);
        }
        if(align & Qt::AlignRight) {
            rect.setRight(rect.right() - indentWidth);
        }
    }
    return rect;
}

QString WidgetsElidedLabel::displayText(bool* elided) const
{
    const QString full = text();
    const qint32 available = textRect().width();
    const QFontMetrics metrics = fontMetrics();
    if(full.isEmpty() || metrics.horizontalAdvance(full) <= available) {
        *elided = false;
        return full;
    }
    *elided = true;
    return metrics.elidedText(full, Qt::ElideRight, qMax(0, available));
}

void WidgetsElidedLabel::paintEvent(QPaintEvent* event)
{
    // QLabel::setText called through a QLabel* (no virtual hook) is noticed here; the state is updated queued, never from
    // the paint itself (a tool tip or a property change while painting).
    if(text() != m_measuredText || width() != m_measuredWidth) {
        scheduleUpdateElided();
    }
    QFrame::paintEvent(event); // the frame and the style sheet box of QLabel; the text is drawn below instead of QLabel's
    QPainter painter(this);
    bool elided = false;
    const QString shown = displayText(&elided);
    style()->drawItemText(&painter, textRect(), QStyle::visualAlignment(layoutDirection(), alignment()), palette(), isEnabled(), shown,
                          foregroundRole());
}

void WidgetsElidedLabel::resizeEvent(QResizeEvent* event)
{
    Super::resizeEvent(event);
    updateElided(); // no geometry change here: only the cut state, the tool tip and a signal
}

void WidgetsElidedLabel::changeEvent(QEvent* event)
{
    Super::changeEvent(event);
    switch(event->type()) {
    case QEvent::FontChange:
    case QEvent::StyleChange:
    case QEvent::ContentsRectChange:
        updateElided();
        break;
    default:
        break;
    }
}

void WidgetsElidedLabel::scheduleUpdateElided()
{
    if(m_updateScheduled) {
        return;
    }
    m_updateScheduled = true;
    QMetaObject::invokeMethod(this, [this]{ updateElided(); }, Qt::QueuedConnection);
}

void WidgetsElidedLabel::updateElided()
{
    m_updateScheduled = false;
    m_measuredText = text();
    m_measuredWidth = width();
    bool elided = false;
    displayText(&elided);
    if(m_autoToolTip) {
        // Only a tool tip this label set (or none) is replaced: one set from outside stays.
        if(m_ownToolTip || toolTip().isEmpty()) {
            const QString tip = elided ? text() : QString();
            if(toolTip() != tip) {
                setToolTip(tip);
            }
            m_ownToolTip = !tip.isEmpty();
        }
    }
    if(elided == m_elided) {
        return;
    }
    m_elided = elided;
    setProperty("a_elided", elided); // automation contract C
    setProperty("a_uiState", elided ? QStringLiteral("elided=1") : QStringLiteral("elided=0")); // automation (spec C 6)
    emit ElidedChanged(elided);
}
