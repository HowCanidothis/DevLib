#ifndef WIDGETSABSTRACTVIEWROWATTACHMENT_H
#define WIDGETSABSTRACTVIEWROWATTACHMENT_H

#include <QPointer>

#include <SharedModule/internal.hpp>

#include "WidgetsModule/widgetsdeclarations.h"

class Latin1Name;
class WidgetAbstractButtonWrapper;
class QTableView;
class QWidget;
class QPixmap;

// A pane (usually buttons) shown over the row under the mouse, at the right or the left edge of the row.
// Several attachments may be attached to one view (for example, buttons on both sides).
// The gap between the pane and the row edge is the view property "rowButtonsMargin" (int, may be set in QSS), otherwise 8.
// A pane without visible child widgets for the row is not shown. The pane follows the row under a still mouse when the view
// scrolls and when the rows of the model set at Attach change.
// A table follows the Appearance setting "Table actions" (Cloud ActionsCell): On hover - as above, Always - every row of the
// table shows the pane too (its picture for that row, WidgetsAbstractViewRowAttachmentGhosts), the row under the mouse the pane itself.
class WidgetsAbstractViewRowAttachment
{
    friend class WidgetsAbstractViewRowAttachmentGhosts;
public:
    enum class Side { Right, Left };

    WidgetsAbstractViewRowAttachment(const std::function<QWidget* (WidgetsAbstractViewRowAttachment*)>& widgetCreator, Side side = Side::Right);
    ~WidgetsAbstractViewRowAttachment();

    void Attach(QAbstractItemView* v);
    bool SelectCurrentRow();
    void ConnectButton(const Latin1Name& action, const WidgetAbstractButtonWrapper& button, const FTranslationHandler& dialogText = nullptr, const WidgetsDialogsManagerButtonStruct& confirmButton = WidgetsDialogsManagerDefaultButtons::DiscardButton());

    Side GetSide() const { return m_side; }
    // The user moves the pane to the other edge of the row (an arrow button of the pane), over the cells it does not cover then.
    // Kept while the attachment lives, for all its views. Not in "Table actions: Always": there the cells leave the pane its
    // strip and it stays on its own side.
    void MoveToOtherSide();
    Side CurrentSide() const;
    Dispatcher OnSideChanged; // CurrentSide, or the pane may (not) be moved any more: "Table actions" changed
    // A pane child that is not an action of the row (bool property, the arrow): a pane of only such children is not shown.
    static constexpr const char* ToolProperty = "w_rowPaneTool";
    // Where the pane child (a button) is placed over the row with rectangle rowRect (viewport coordinates of view).
    // Positions do not depend on the row if the children keep their size when hidden (QSizePolicy::setRetainSizeWhenHidden).
    QRect ChildRect(const QWidget* child, const QAbstractItemView* view, const QRect& rowRect) const;
    // Width taken by the pane from the row edge on its side: the gap and the pane width.
    qint32 ReservedWidth(const QAbstractItemView* view) const;
    // The pane is shown over this row now.
    bool IsShownOn(const QModelIndex& index) const;

    LocalProperty<QPersistentModelIndex> CurrentIndex;

private:
    // The template of the pictures (m_ghostTemplate): the same creator, a pane never shown and never over a view, no template of its own
    WidgetsAbstractViewRowAttachment(const std::function<QWidget* (WidgetsAbstractViewRowAttachment*)>& widgetCreator, Side side, WidgetsAbstractViewRowAttachment* ghostTemplate);

    void showOn(QAbstractItemView* v, const QModelIndex& index);
    // The pane over the row under the cursor (after rows moved under a still mouse).
    void refresh(QAbstractItemView* v);
    void hidePane(QAbstractItemView* v);
    QPoint panePos(const QAbstractItemView* v, const QRect& rowRect, const QSize& paneSize) const;
    QSize paneSize() const;
    static qint32 edgeMargin(const QAbstractItemView* v);
    bool hasVisibleChild() const;
    // "Table actions: Always": the picture of the pane for the row of index (null - no visible children there). Rendered from
    // m_ghostTemplate: the pane, its CurrentIndex and their listeners are not touched (R1-59)
    QPixmap ghostPixmap(const QModelIndex& index, const QAbstractItemView* view);
    // The pane shows a button for the row on view (a read-only table hides the buttons of the actions that change it)
    bool hasActionsFor(const QAbstractItemView* v) const;
    void hideEditButtons(const QAbstractItemView* v);
    void restoreEditButtons();
    bool isShownOnRow(const QAbstractItemView* v, qint32 row) const;
    void invalidateGhosts();
    // "rowPaneReservedWidth" of the attached tables (a right pane): the width their cells leave free for the pane
    void updateReservedWidth();

    QAbstractItemView* m_target;
    QWidget* m_pane;
    Side m_side;                         // the side of the creator
    bool m_moved = false;                // MoveToOtherSide
    mutable bool m_laidOut;
    bool m_renderingGhost;
    bool m_switchingRow = false;         // showOn / hidePane set CurrentIndex: children toggled for the row, not by their own rule
    QVector<QPointer<QWidget>> m_ghosts; // WidgetsAbstractViewRowAttachmentGhosts of the tables, die with their viewports
    QVector<QPointer<QAbstractItemView>> m_views; // tables with this pane at the right (updateReservedWidth)
    QVector<QPointer<QWidget>> m_readOnlyHidden;  // edit buttons hidden for the row of a read-only table (hideEditButtons)
    WidgetsAbstractViewRowAttachment* m_ghostTemplate; // the pictures of "Table actions: Always" are rendered from its pane; null in the template
    SharedPointer<bool> m_alive;         // for the filters of the pane children (the pane may outlive the attachment)
};

#endif // WIDGETSABSTRACTVIEWROWATTACHMENT_H
