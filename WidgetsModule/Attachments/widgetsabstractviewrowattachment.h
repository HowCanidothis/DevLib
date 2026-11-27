#ifndef WIDGETSABSTRACTVIEWROWATTACHMENT_H
#define WIDGETSABSTRACTVIEWROWATTACHMENT_H

#include <SharedModule/internal.hpp>

#include "WidgetsModule/widgetsdeclarations.h"

class Latin1Name;
class WidgetAbstractButtonWrapper;
class QTableView;
class QWidget;

// A pane (usually buttons) shown over the row under the mouse, at the right or the left edge of the row.
// Several attachments may be attached to one view (for example, buttons on both sides).
// The gap between the pane and the row edge is the view property "rowButtonsMargin" (int, may be set in QSS), otherwise 8.
// A pane without visible child widgets for the row is not shown. The pane follows the row under a still mouse when the view
// scrolls and when the rows of the model set at Attach change.
class WidgetsAbstractViewRowAttachment
{
public:
    enum class Side { Right, Left };

    WidgetsAbstractViewRowAttachment(const std::function<QWidget* (WidgetsAbstractViewRowAttachment*)>& widgetCreator, Side side = Side::Right);
    ~WidgetsAbstractViewRowAttachment();

    void Attach(QAbstractItemView* v);
    bool SelectCurrentRow();
    void ConnectButton(const Latin1Name& action, const WidgetAbstractButtonWrapper& button, const FTranslationHandler& dialogText = nullptr, const WidgetsDialogsManagerButtonStruct& confirmButton = WidgetsDialogsManagerDefaultButtons::DiscardButton());

    Side GetSide() const { return m_side; }
    // Where the pane child (a button) is placed over the row with rectangle rowRect (viewport coordinates of view).
    // Positions do not depend on the row if the children keep their size when hidden (QSizePolicy::setRetainSizeWhenHidden).
    QRect ChildRect(const QWidget* child, const QAbstractItemView* view, const QRect& rowRect) const;
    // Width taken by the pane from the row edge on its side: the gap and the pane width.
    qint32 ReservedWidth(const QAbstractItemView* view) const;
    // The pane is shown over this row now.
    bool IsShownOn(const QModelIndex& index) const;

    LocalProperty<QPersistentModelIndex> CurrentIndex;

private:
    void showOn(QAbstractItemView* v, const QModelIndex& index);
    // The pane over the row under the cursor (after rows moved under a still mouse).
    void refresh(QAbstractItemView* v);
    void hidePane(QAbstractItemView* v);
    QPoint panePos(const QAbstractItemView* v, const QRect& rowRect, const QSize& paneSize) const;
    QSize paneSize() const;
    static qint32 edgeMargin(const QAbstractItemView* v);

    QAbstractItemView* m_target;
    QWidget* m_pane;
    Side m_side;
    mutable bool m_laidOut;
};

#endif // WIDGETSABSTRACTVIEWROWATTACHMENT_H
