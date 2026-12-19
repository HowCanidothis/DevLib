#ifndef WIDGETSFORMGRIDLAYOUT_H
#define WIDGETSFORMGRIDLAYOUT_H

#include <QLayout>
#include <QVector>

// The grid of an object form (spec A 2.4: Plan / Survey settings, Job Information, Company Policy). Cloud puts the fields in v-col
// of a v-row that wraps: equal columns, 16px apart (ai-col-pad), a field spans its columns. When the width does not hold the row at
// the cell minimum there are fewer columns and the fields wrap to the next row (as v-col cols=12 md=4: 3 -> 2 -> 1) instead of one
// squeezed row that cuts the captions and the values. heightForWidth: the form grows by the rows. The container sets
// a_filledForm=true before its fields (they are filled tiles). The layout margins (setContentsMargins, 0 by default) pad the rows.
class WidgetsFormGridLayout : public QLayout
{
public:
    explicit WidgetsFormGridLayout(QWidget* parent = nullptr);
    ~WidgetsFormGridLayout() override;

    // span - the columns of the field (the plan name: two); newRow - the field starts a row
    void AddField(QWidget* widget, qint32 span = 1, bool newRow = false);
    // The cell minimum; 0 (default) - WidgetsTileMetrics: max(MinLabelledWidth, PreferredWidth) * 5 / 4 (the 88px tile minimum cut
    // "User Defined", "Datum (usft)", "Show From" with the arrow; ~150 at the 48 / 40 tiles alike)
    void SetMinimumCellWidth(qint32 width);
    qint32 MinimumCellWidth() const;

    static constexpr qint32 Gap = 16; // Cloud ai-col-pad (v-col pa-2): between the columns and between the rows

    void addItem(QLayoutItem* item) override;
    int count() const override;
    QLayoutItem* itemAt(int index) const override;
    QLayoutItem* takeAt(int index) override;
    Qt::Orientations expandingDirections() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;
    void invalidate() override;
    QSize sizeHint() const override;
    QSize minimumSize() const override;
    void setGeometry(const QRect& rect) override;

private:
    struct Field
    {
        QLayoutItem* Item;
        qint32 Span;
        bool NewRow;
    };
    qint32 maxRowSpan() const;
    qint32 doLayout(const QRect& rect, bool apply) const;

    QVector<Field> m_fields;
    qint32 m_minimumCellWidth = 0;
    mutable qint32 m_hfwWidth = -1;
    mutable qint32 m_hfwHeight = 0;
};

#endif // WIDGETSFORMGRIDLAYOUT_H
