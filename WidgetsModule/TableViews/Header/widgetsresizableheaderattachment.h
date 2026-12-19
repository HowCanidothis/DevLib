#ifndef WIDGETSRESIZABLEHEADERATTACHMENT_H
#define WIDGETSRESIZABLEHEADERATTACHMENT_H

#include <QHeaderView>

#include "WidgetsModule/widgetsdeclarations.h"

// The horizontal header of the tables (InitializeHorizontal). Its title font comes from the widget itself (web.qss sets the
// 12px / 500 Cloud header font on WidgetsResizableHeaderAttachment), so WidgetsColumnLayout measures with the font it paints.
// Titles: paddings from the properties below (one value for measuring and painting), aligned as their values (left 12 = the
// cell text inset, numbers right 16); the sort arrow 16 px goes into the room reserved in every sortable column and never
// moves the title (UT4-09: before a number title, after a text title), at most two lines - the line count is
// set for the whole header by the column layout (SetHeaderLines), never from the current section width (B_columns.md 2.2 G4).
class WidgetsResizableHeaderAttachment : public QHeaderView
{
    Q_OBJECT
    using Super = QHeaderView;
    Q_PROPERTY(int sectionPaddingLeft MEMBER m_sectionPaddingLeft)    // 12: the text inset of the cells (::item 1 + 8 + the style text margin 3)
    Q_PROPERTY(int sectionPaddingRight MEMBER m_sectionPaddingRight)  // QSS: @cControl.spacingN (Cloud 4)
    Q_PROPERTY(int numberPaddingRight MEMBER m_numberPaddingRight)    // a Number title: 16 (R3-36)
    Q_PROPERTY(int sortArrowSize MEMBER m_sortArrowSize)              // 16 (Cloud sort icon)
    Q_PROPERTY(int sortArrowSpacing MEMBER m_sortArrowSpacing)        // 4 between the arrow and the text
public:
    WidgetsResizableHeaderAttachment(Qt::Orientation orientation, class QTableView* parent, const DescTableViewParams& params);
    ~WidgetsResizableHeaderAttachment();

    static class QMenu* CreateShowColumsMenu(QHeaderView* hv, const DescTableViewParams& ignorColumns = DescTableViewParams());

    // 1 or 2: the height of the whole header (WidgetsColumnLayout, B_columns.md 2.4 headerLines)
    void SetHeaderLines(qint32 lines);
    qint32 GetHeaderLines() const { return m_headerLines; }

    // QHeaderView interface
protected:
    QSize sectionSizeFromContents(int logicalIndex) const override;
    void paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const override;

private:
    qint32 m_headerLines = 1;
    int m_sectionPaddingLeft = 12;
    int m_sectionPaddingRight = 4;
    int m_numberPaddingRight = 16;
    int m_sortArrowSize = 16;
    int m_sortArrowSpacing = 4;
};

#endif // WIDGETSRESIZABLEHEADERATTACHMENT_H
