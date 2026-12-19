#ifndef WIDGETSCALENDARWIDGET_H
#define WIDGETSCALENDARWIDGET_H

#include <QCalendarWidget>

#include <PropertiesModule/internal.hpp>

// TODO. Replace this component with a custom one to avoid using this piece of sheet
class WidgetsCalendarWidget : public QCalendarWidget
{
    Q_OBJECT
    Q_PROPERTY(QColor outOfRangeColor MEMBER m_outOfRangeColor)
    Q_PROPERTY(QColor outOfRangeBackground MEMBER m_outOfRangeBackground)
    Q_PROPERTY(QColor outOfRangeBorder MEMBER m_outOfRangeBorder)
    Q_PROPERTY(QColor selectedDatesBackground MEMBER m_selectedDatesBackground)
    // The flat day grid of the Cloud / QML date picker (v-date-picker, DateField.qml), set by the QSS of the popup
    // (WidgetsDateTimeWidget): the days as plain text, the selected day a round accent plate with white text, today a ring, the
    // days of the other months muted; no cell fills. Off: the QCalendarWidget cells as before.
    Q_PROPERTY(bool flatDays MEMBER m_flatDays)
    Q_PROPERTY(QColor dayColor MEMBER m_dayColor)
    Q_PROPERTY(QColor mutedDayColor MEMBER m_mutedDayColor)
    Q_PROPERTY(QColor accentColor MEMBER m_accentColor)
    Q_PROPERTY(QColor accentTextColor MEMBER m_accentTextColor)
    // The weekday names (default: the red of the style settings)
    Q_PROPERTY(QColor headerColor READ headerColor WRITE setHeaderColor)
    using Super = QCalendarWidget;
public:
    WidgetsCalendarWidget(QWidget* parent = nullptr);

    LocalPropertySet<QDate> SelectedDates;

    QColor headerColor() const { return m_headerColor; }
    void setHeaderColor(const QColor& color);

private:
    void paintFlatCell(QPainter* painter, const QRect& rect, const QDate& date) const;
    void paintCell(QPainter *painter, const QRect &rect, const QDate &date) const override;

private:
    LocalPropertyColor m_outOfRangeColor;
    LocalPropertyColor m_outOfRangeBackground;
    LocalPropertyColor m_outOfRangeBorder;
    LocalPropertyColor m_selectedDatesBackground;
    bool m_flatDays = false;
    QColor m_dayColor;
    QColor m_mutedDayColor;
    QColor m_accentColor;
    QColor m_accentTextColor = QColor(Qt::white);
    QColor m_headerColor;
};

#endif // WIDGETSCALENDARWIDGET_H
