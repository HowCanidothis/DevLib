#include "widgetscalendarwidget.h"

#include <QPainter>
#include <QTextCharFormat>

#include "WidgetsModule/Utils/widgethelpers.h"

WidgetsCalendarWidget::WidgetsCalendarWidget(QWidget* parent)
    : Super(parent)
    , m_outOfRangeColor(QColor(Qt::transparent))
    , m_outOfRangeBackground(QColor(Qt::transparent))
    , m_outOfRangeBorder(QColor(Qt::transparent))
{
    auto updateHandler = [this]{
        update();
    };
    m_outOfRangeColor.Subscribe(updateHandler);
    m_outOfRangeBackground.Subscribe(updateHandler);
    m_outOfRangeBorder.Subscribe(updateHandler);
    m_selectedDatesBackground.Subscribe(updateHandler);
    SelectedDates.Subscribe(updateHandler);

#ifndef QT_PLUGIN
    setHeaderColor(SharedSettings::GetInstance().StyleSettings.DefaultRedColor);
#else
    setHeaderTextFormat(QTextCharFormat());
#endif
    setVerticalHeaderFormat(NoVerticalHeader);
}

void WidgetsCalendarWidget::setHeaderColor(const QColor& color)
{
    m_headerColor = color;
    QTextCharFormat fmt;
    if(color.isValid()) {
        fmt.setForeground(QBrush(color));
    }
    setHeaderTextFormat(fmt);
}

void WidgetsCalendarWidget::paintFlatCell(QPainter* painter, const QRect& rect, const QDate& date) const
{
    // Cloud v-date-picker (DateField.qml): a round plate of the cell size minus 4 for the selected day, a 1px ring for today
    const bool selected = date == selectedDate();
    const bool inRange = date >= minimumDate() && date <= maximumDate();
    const bool otherMonth = date.month() != monthShown() || date.year() != yearShown();
    const QColor text = palette().color(QPalette::Text);
    const QColor day = m_dayColor.isValid() ? m_dayColor : text;
    const QColor muted = m_mutedDayColor.isValid() ? m_mutedDayColor : palette().color(QPalette::Disabled, QPalette::Text);
    const QColor accent = m_accentColor.isValid() ? m_accentColor : palette().color(QPalette::Highlight);
    const qint32 diameter = qMax(0, qMin(rect.width(), rect.height()) - 4);
    const QRectF plate(rect.center().x() - diameter / 2.0 + 0.5, rect.center().y() - diameter / 2.0 + 0.5, diameter, diameter);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    QColor textColor = (otherMonth || !inRange) ? muted : day;
    if(selected && inRange) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(accent);
        painter->drawEllipse(plate);
        textColor = m_accentTextColor;
    } else if(date == QDate::currentDate()) {
        painter->setPen(QPen(day, 1.0));
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(plate.adjusted(0.5, 0.5, -0.5, -0.5));
    } else if(date != selectedDate() && SelectedDates.IsContains(date) && m_selectedDatesBackground.Native().isValid()) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(m_selectedDatesBackground.Native());
        painter->drawEllipse(plate);
    }
    painter->setPen(textColor);
    painter->drawText(rect, Qt::TextSingleLine | Qt::AlignCenter, QString::number(date.day()));
    painter->restore();
}

void WidgetsCalendarWidget::paintCell(QPainter* painter, const QRect& rect, const QDate& date) const
{
    if(m_flatDays) {
        paintFlatCell(painter, rect, date);
        return;
    }
    if(m_outOfRangeBackground == Qt::transparent && m_outOfRangeColor == Qt::transparent && m_outOfRangeBorder == Qt::transparent) {
        Super::paintCell(painter, rect, date);
        return;
    }

    auto backgroundColor = m_outOfRangeBackground.Native();

    if(date != selectedDate() && SelectedDates.IsContains(date)) {
        backgroundColor = m_selectedDatesBackground.Native();
    }

    if (date < minimumDate() || date > maximumDate() || backgroundColor != m_outOfRangeBackground) {
        painter->save();
        auto penColor = painter->pen().color();
        painter->setPen(m_outOfRangeBorder);
        painter->setBrush(QBrush(backgroundColor));
        painter->drawRect(rect);
        if(m_outOfRangeColor != Qt::transparent) {
            painter->setPen(m_outOfRangeColor);
        } else {
            painter->setPen(penColor);
        }
        painter->drawText(rect, Qt::TextSingleLine | Qt::AlignCenter, QString::number(date.day()));
        painter->restore();
    } else {
        Super::paintCell(painter, rect, date);
    }
}
