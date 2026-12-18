#ifndef WIDGETSGRIDTREEVIEW_H
#define WIDGETSGRIDTREEVIEW_H

#include "widgetstreeviewbase.h"

class WidgetsGridTreeViewPrivate;

// Tree with a grid line under every row (gridlineColor); its drawRow is QTreeView::drawRow over the Qt 5.15 private data.
class WidgetsGridTreeView : public WidgetsTreeViewBase
{
    Q_OBJECT
    using Super = WidgetsTreeViewBase;

    Q_PROPERTY(QColor gridlineColor MEMBER m_borderColor)

public:
    using Super::Super;

    void drawRow(QPainter *painter,
                         const QStyleOptionViewItem &options,
                         const QModelIndex &index) const;

private:
    Q_DECLARE_PRIVATE(WidgetsGridTreeView);
    void calcLogicalIndices(QVector<int> *logicalIndices, QVector<QStyleOptionViewItem::ViewItemPosition> *itemPositions, int left, int right) const;
    int logicalIndexForTree() const;
    bool isTreePosition(int logicalIndex) const;
    int indentationForItem(int item) const;

private:
    QColor m_borderColor;
};

#endif // WIDGETSGRIDTREEVIEW_H
