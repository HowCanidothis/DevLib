#include "widgetsstyledtreeview.h"

WidgetsStyledTreeView::WidgetsStyledTreeView(QWidget* parent)
    : Super(parent)
    , HighlightRadius(0)
    , HighlightSpacing(0)
    , RowInset(0)
    , ChildHighlightInset(0)
    , SectionFontSize(0)
    , SectionTextOffset(0)
    , RowButtonsMargin(8)
    , m_rowHeight(0)
    , m_fitHeightToRows(false)
{}

void WidgetsStyledTreeView::SetRowHeight(qint32 height)
{
    if(m_rowHeight == height) {
        return;
    }
    m_rowHeight = height;
    scheduleDelayedItemsLayout(); // the delegate size hint changed
    updateFitHeight();
}

void WidgetsStyledTreeView::SetFitHeightToRows(bool fit)
{
    m_fitHeightToRows = fit;
    updateFitHeight();
}

void WidgetsStyledTreeView::updateFitHeight()
{
    if(!m_fitHeightToRows || model() == nullptr) {
        return;
    }
    const qint32 rows = model()->rowCount(rootIndex());
    const qint32 rowHeight = m_rowHeight > 0 ? m_rowHeight : (rows > 0 ? sizeHintForRow(0) : 0);
    // Frame top and bottom (QSS border and padding may differ per side, frameWidth() is one number for all sides).
    setFixedHeight(rows * rowHeight + rect().height() - contentsRect().height());
}
