#ifndef WIDGETSTABLEEMPTYSTATE_H
#define WIDGETSTABLEEMPTYSTATE_H

#include <QFrame>
#include <QPointer>
#include <QSet>
#include <QPersistentModelIndex>

#include <PropertiesModule/internal.hpp>

class QAbstractItemModel;
class QAbstractItemView;
class QLabel;

// The empty state of a table / tree / list (the web Skeleton of the tables, "no_data_available.svg"): the picture (96px) and
// the text ("No data available", 11px secondary) in the middle of the view, while its model has no rows under the root
// index (no model, an empty model, a filter that hides every row). One empty state only, the same on every page: the "new"
// last row of an editable table (LastEditRowRole) alone stays the empty state of a grid the user types into (an unnumbered
// "-" row in two or more input columns, no picture); a list (one input column: records are added by its Add button), a
// read-only view and SetHideAppendRowWhenEmpty show the picture with that row hidden, and a double-click on the empty list
// brings the row back to type into. Lies over the viewport (under the header), transparent
// for the mouse; follows the model changes and a model set later (setModel). Looks: style/widgets.qss (QFrame#TableEmptyState,
// QLabel#TableEmptyStateImage / #TableEmptyStateText). A view lower than the picture with the text shows the text only.
class WidgetsTableEmptyState : public QFrame
{
    using Super = QFrame;
public:
    // Once per view (a second call does nothing). text: the text instead of "No data available" (retranslated).
    static void Attach(QAbstractItemView* view, const FTranslationHandler& text = nullptr);
    // No empty state on view while suppressed: the view shows its own message over the table (an error) or is a helper list.
    // May be called before Attach.
    static void SetSuppressed(QAbstractItemView* view, bool suppressed);
    // The view has its own Add button: its append row is hidden while the table is empty and the picture is shown instead.
    static void SetHideAppendRowWhenEmpty(QAbstractItemView* view, bool hide);
    // The view's own message instead of "No data available" (e.g. "No boundaries are selected"), with an optional link-styled
    // action under it (a click on it runs action); shown over the view while the message is set. text nullptr: the default.
    // actionText: the whole line is the link; a part marked <a>...</a> ("Add an interval to the <a>Survey Program</a> to start
    // entering surveys.") is the link inside a sentence in the text color (a click on the line runs action).
    static void SetMessage(QAbstractItemView* view, const FTranslationHandler& text, const FTranslationHandler& actionText = nullptr,
                           const FAction& action = nullptr);
    // The text of the empty view instead of "No data available" (WPS-3710: "No well plans yet. ..."), with an optional link as
    // SetMessage; unlike SetMessage it is shown only while the view has no rows, a message of SetMessage wins. text nullptr: the
    // default. Call it after the view is created (WidgetsTableViewBase attaches the state in its constructor).
    static void SetEmptyText(QAbstractItemView* view, const FTranslationHandler& text, const FTranslationHandler& actionText = nullptr,
                             const FAction& action = nullptr);
    // The "new" row of an editable table (LastEditRowRole: TViewModelsEditTable) is shown, made current and edited in its first
    // editable column: the Add button of a table whose records come from that row (WPS-3709: BHA / Casing items, Slidesheet). The
    // row an empty list hides is shown as by a double-click on it. false - no editable append row (read-only, filtered out).
    static bool EditAppendRow(QAbstractItemView* view);

private:
    WidgetsTableEmptyState(QAbstractItemView* view, const FTranslationHandler& text);

    bool eventFilter(QObject* watched, QEvent* event) override;
    void fitViewport();
    void setModel(QAbstractItemModel* model);
    void updateState();
    static void refresh(QAbstractItemView* view);
    // Visible input columns of the append row (0: a read-only view or row)
    qint32 appendRowInputColumns() const;
    // Hides / shows the append row as updateState decided; again after the view handled the model change (deferred)
    void applyAppendRowHidden();
    // Double-click on an empty list: the append row is shown and edited in the column under the mouse
    void revealAppendRow(const QPoint& viewportPos);
    void checkRevealedRow();
    void setMessage(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action);
    void setEmptyText(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action);
    // The text and the action of the message, else of the empty view, else the default
    void applyText();
    // The action line again: its plain part has the color of the text label (a theme change)
    void updateActionText();
    bool hasVisibleNotifier();

    QAbstractItemView* m_view;
    QLabel* m_image;
    QLabel* m_text;
    QLabel* m_action;                    // the link-styled action of SetMessage
    FTranslationHandler m_defaultText;
    FAction m_actionHandler;             // the action shown (applyText)
    FTranslationHandler m_actionText;    // the action text shown (applyText)
    FTranslationHandler m_messageText;   // SetMessage
    FTranslationHandler m_messageActionText;
    FAction m_messageAction;
    FTranslationHandler m_emptyText;     // SetEmptyText
    FTranslationHandler m_emptyActionText;
    FAction m_emptyAction;
    bool m_actionUpdateQueued = false;
    bool m_hasMessage = false;
    QPointer<QAbstractItemModel> m_model;
    QVector<QMetaObject::Connection> m_modelConnections;
    bool m_updateQueued = false;
    bool m_stateCheckQueued = false;
    qint32 m_stateRows = -1;             // rows under the root at the last updateState (a model that changes silently)
    QPersistentModelIndex m_stateRoot;   // the root of the view at the last updateState (setRootIndex has no signal)
    bool m_appendRowHidden = false;      // the append row of an empty table is hidden here
    bool m_wantAppendRowHidden = false;  // updateState: the append row is the only row and not an input grid row
    bool m_rowSyncQueued = false;
    bool m_revealed = false;             // the user double-clicked the empty list: its append row is shown to type into
    QMetaObject::Connection m_focusConnection;
    QSet<QObject*> m_notifiers;          // NotifierFrame children of the view (and its viewport), watched
};

// The empty state of an area that is not an item view (a card without its object, a list of cards; WPS-3710): the picture, the
// text and the link of WidgetsTableEmptyState - the same look (QSS by the same objectNames). Lies over its parent (follows its
// size, on top of its other children); visibility is set by the caller. A click on the link runs the action.
class WidgetsEmptyState : public QFrame
{
    using Super = QFrame;
public:
    explicit WidgetsEmptyState(QWidget* parent);

    // The text, an optional link under it and its action, as WidgetsTableEmptyState::SetMessage (<a>...</a> marks a link inside
    // a sentence)
    void SetText(const FTranslationHandler& text, const FTranslationHandler& actionText = nullptr, const FAction& action = nullptr);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void fit();
    void updateActionText();

    QLabel* m_image;
    QLabel* m_text;
    QLabel* m_action;
    FTranslationHandler m_actionText;
    FAction m_actionHandler;
    bool m_actionUpdateQueued = false;
};

#endif // WIDGETSTABLEEMPTYSTATE_H
