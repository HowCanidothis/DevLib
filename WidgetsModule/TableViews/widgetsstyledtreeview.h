#ifndef WIDGETSSTYLEDTREEVIEW_H
#define WIDGETSSTYLEDTREEVIEW_H

#include <QColor>
#include "widgetstreeviewbase.h"

// Tree or list (a QTreeView without root decoration) with rows drawn by WidgetsStyledTreeDelegate: rounded highlight of
// the open row and of the row under the mouse, section headers, row buttons of WidgetsAbstractViewRowAttachment.
// Values are set in QSS: WidgetsStyledTreeView { qproperty-rowHeight: 40; ... }; a rule by class name also applies to subclasses.
class WidgetsStyledTreeView : public WidgetsTreeViewBase
{
    Q_OBJECT
    using Super = WidgetsTreeViewBase;
    Q_PROPERTY(int rowHeight READ GetRowHeight WRITE SetRowHeight)     // row height; 0 - by the content
    Q_PROPERTY(QColor highlightOpenColor MEMBER HighlightOpenColor)    // background of the open row
    Q_PROPERTY(QColor highlightHoverColor MEMBER HighlightHoverColor)  // background of the row under the mouse
    Q_PROPERTY(int highlightRadius MEMBER HighlightRadius)             // background corner radius
    Q_PROPERTY(int highlightSpacing MEMBER HighlightSpacing)           // gap between backgrounds of adjacent rows, half above and half below
    Q_PROPERTY(int rowInset MEMBER RowInset)                           // left inset of every row: highlight, icon, text, left row buttons (marks like a bookmark line stay left of it)
    Q_PROPERTY(int childHighlightInset MEMBER ChildHighlightInset)     // left edge of the background of a child row
    Q_PROPERTY(QColor sectionTextColor MEMBER SectionTextColor)        // text of section headers (invalid - as other rows)
    Q_PROPERTY(int sectionFontSize MEMBER SectionFontSize)             // font of section headers, px (0 - as other rows)
    Q_PROPERTY(int sectionTextOffset MEMBER SectionTextOffset)         // shift of section header text from the row text place, px (< 0 - to the left)
    Q_PROPERTY(int rowButtonsMargin MEMBER RowButtonsMargin)           // gap between row buttons (WidgetsAbstractViewRowAttachment) and the row edge
public:
    explicit WidgetsStyledTreeView(QWidget* parent = nullptr);

    qint32 GetRowHeight() const { return m_rowHeight; }
    void SetRowHeight(qint32 height);
    // The view height follows its top-level rows (rows * row height + frame), for one-row views styled as the tree.
    void SetFitHeightToRows(bool fit);

    QColor HighlightOpenColor;
    QColor HighlightHoverColor;
    qint32 HighlightRadius;
    qint32 HighlightSpacing;
    qint32 RowInset;
    qint32 ChildHighlightInset;
    QColor SectionTextColor;
    qint32 SectionFontSize;
    qint32 SectionTextOffset;
    qint32 RowButtonsMargin;

private:
    void updateFitHeight();

    qint32 m_rowHeight;
    bool m_fitHeightToRows;
};

#endif // WIDGETSSTYLEDTREEVIEW_H
