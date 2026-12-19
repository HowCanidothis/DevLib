#include "widgetsformgridlayout.h"

#include <QWidget>

#include "WidgetsModule/Managers/widgetsthememanager.h"

namespace {

qint32 formItemHeight(QLayoutItem* item, qint32 width)
{
    return item->hasHeightForWidth() ? item->heightForWidth(width) : item->sizeHint().height();
}

}

WidgetsFormGridLayout::WidgetsFormGridLayout(QWidget* parent)
    : QLayout(parent)
{
    setContentsMargins(0, 0, 0, 0);
}

WidgetsFormGridLayout::~WidgetsFormGridLayout()
{
    while(QLayoutItem* item = takeAt(0)) {
        delete item;
    }
}

void WidgetsFormGridLayout::AddField(QWidget* widget, qint32 span, bool newRow)
{
    Q_ASSERT(widget != nullptr);
    addChildWidget(widget);
    m_fields.append({ new QWidgetItem(widget), qMax(1, span), newRow });
    invalidate();
}

void WidgetsFormGridLayout::SetMinimumCellWidth(qint32 width)
{
    if(m_minimumCellWidth != width) {
        m_minimumCellWidth = width;
        invalidate();
    }
}

qint32 WidgetsFormGridLayout::MinimumCellWidth() const
{
    if(m_minimumCellWidth > 0) {
        return m_minimumCellWidth;
    }
    const auto& metrics = WidgetsThemeManager::GetInstance().TileMetrics();
    return qMax(metrics.MinLabelledWidth, metrics.PreferredWidth) * 5 / 4;
}

void WidgetsFormGridLayout::addItem(QLayoutItem* item)
{
    m_fields.append({ item, 1, false });
    invalidate();
}

int WidgetsFormGridLayout::count() const
{
    return m_fields.size();
}

QLayoutItem* WidgetsFormGridLayout::itemAt(int index) const
{
    return index >= 0 && index < m_fields.size() ? m_fields.at(index).Item : nullptr;
}

QLayoutItem* WidgetsFormGridLayout::takeAt(int index)
{
    if(index < 0 || index >= m_fields.size()) {
        return nullptr;
    }
    QLayoutItem* item = m_fields.takeAt(index).Item;
    invalidate();
    return item;
}

Qt::Orientations WidgetsFormGridLayout::expandingDirections() const
{
    return Qt::Horizontal;
}

bool WidgetsFormGridLayout::hasHeightForWidth() const
{
    return true;
}

int WidgetsFormGridLayout::heightForWidth(int width) const
{
    if(width != m_hfwWidth) {
        m_hfwWidth = width;
        // The margins of the layout (setContentsMargins: the padding of a form, 0 by default) around the rows
        const QMargins margins = contentsMargins();
        m_hfwHeight = doLayout(QRect(0, 0, qMax(0, width - margins.left() - margins.right()), 0), false) + margins.top() + margins.bottom();
    }
    return m_hfwHeight;
}

void WidgetsFormGridLayout::invalidate()
{
    m_hfwWidth = -1;
    QLayout::invalidate();
}

QSize WidgetsFormGridLayout::sizeHint() const
{
    // One row of the widest columns: the cell minimum each (the stretch shares the rest)
    const qint32 columns = maxRowSpan();
    const QMargins margins = contentsMargins();
    const qint32 width = (columns > 0 ? columns * MinimumCellWidth() + (columns - 1) * Gap : 0) + margins.left() + margins.right();
    return QSize(width, heightForWidth(width));
}

QSize WidgetsFormGridLayout::minimumSize() const
{
    // One column: every field on its own row (the height comes from heightForWidth)
    const QMargins margins = contentsMargins();
    return QSize(MinimumCellWidth() + margins.left() + margins.right(), 0);
}

void WidgetsFormGridLayout::setGeometry(const QRect& rect)
{
    QLayout::setGeometry(rect);
    doLayout(rect.marginsRemoved(contentsMargins()), true);
}

qint32 WidgetsFormGridLayout::maxRowSpan() const
{
    qint32 result = 0;
    qint32 row = 0;
    for(const auto& field : m_fields) {
        if(field.Item->isEmpty()) {
            continue;
        }
        if(field.NewRow) {
            row = 0;
        }
        row += field.Span;
        result = qMax(result, row);
    }
    return result;
}

qint32 WidgetsFormGridLayout::doLayout(const QRect& rect, bool apply) const
{
    const qint32 width = qMax(0, rect.width());
    const qint32 cell = MinimumCellWidth();
    const qint32 fit = qMax(1, (width + Gap) / (cell + Gap));
    const qint32 columns = qMax(1, qMin(fit, maxRowSpan()));
    const double unit = qMax(0.0, double(width - (columns - 1) * Gap) / columns);
    auto columnX = [&](qint32 column) { return rect.left() + qRound(column * (unit + Gap)); };

    struct Placed
    {
        QLayoutItem* Item;
        qint32 Column;
        qint32 Span;
    };
    QVector<Placed> row;
    qint32 y = rect.top();
    qint32 total = 0;
    auto flush = [&]{
        if(row.isEmpty()) {
            return;
        }
        qint32 height = 0;
        for(const auto& placed : row) {
            const qint32 w = columnX(placed.Column + placed.Span) - Gap - columnX(placed.Column);
            height = qMax(height, formItemHeight(placed.Item, w));
        }
        if(apply) {
            for(const auto& placed : row) {
                const qint32 x = columnX(placed.Column);
                const qint32 w = columnX(placed.Column + placed.Span) - Gap - x;
                placed.Item->setGeometry(QRect(x, y, w, formItemHeight(placed.Item, w)));
            }
        }
        total += (total > 0 ? Gap : 0) + height;
        y += height + Gap;
        row.clear();
    };
    qint32 column = 0;
    for(const auto& field : m_fields) {
        if(field.Item->isEmpty()) {
            continue;
        }
        const qint32 span = qMin(field.Span, columns);
        if(column > 0 && (field.NewRow || column + span > columns)) {
            flush();
            column = 0;
        }
        row.append({ field.Item, column, span });
        column += span;
    }
    flush();
    return total;
}
