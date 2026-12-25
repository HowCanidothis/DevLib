#ifndef WIDGETSTABLEEMPTYSTATE_H
#define WIDGETSTABLEEMPTYSTATE_H

#include <QFrame>
#include <QPointer>
#include <QSet>
#include <QPersistentModelIndex>
#include <QAbstractButton>

#include <PropertiesModule/internal.hpp>

class QAbstractItemModel;
class QAbstractItemView;
class QLabel;
class QPushButton;

// The content of an empty state (WPS-3710, the Cloud empty state of Well Plans: the picture, "No well plans yet", "Create a
// plan to design the wellbore trajectory." and the filled "+ Add Plan" button under them): a title without a final period, an
// optional description sentence and an optional primary button (accent fill, Title Case text). Built in place:
//   WidgetsEmptyStateContent(TR(tr("No well plans yet")), TR(tr("Create a plan ..."))).SetAddButton(TR(tr("Add Plan")), ui->BtnAdd)
struct WidgetsEmptyStateContent
{
    explicit WidgetsEmptyStateContent(const FTranslationHandler& title = nullptr, const FTranslationHandler& description = nullptr);

    // The button runs action; plusIcon: "+ Add ..." (the plus icon of ButtonRole::AddIconAccented), else ButtonRole::Save.
    WidgetsEmptyStateContent& SetButton(const FTranslationHandler& text, const FAction& action, bool plusIcon = false);
    // "+ <text>": the same action as the Add button of the view header (a click on it) and enabled with it (lock, read-only).
    // A header button with a menu (QPushButton / QToolButton::setMenu) shows that menu under the header button (showMenu).
    WidgetsEmptyStateContent& SetAddButton(const FTranslationHandler& text, QAbstractButton* headerButton);
    // The button is enabled while this one is (the header button it repeats); nullptr - always enabled.
    WidgetsEmptyStateContent& SetEnabledFrom(QAbstractButton* button);

    bool HasButton() const { return ButtonText != nullptr && ButtonAction != nullptr; }

    FTranslationHandler Title;
    FTranslationHandler Description;   // nullptr - none
    FTranslationHandler ButtonText;    // nullptr - no button
    FAction ButtonAction;
    bool ButtonPlusIcon = false;
    QPointer<QAbstractButton> EnabledFrom;
};

// The parts of an empty state, one implementation for WidgetsTableEmptyState and WidgetsEmptyState (one look: style/widgets.qss
// by the objectNames): the picture, then either the content (TableEmptyStateTitle, TableEmptyStateDescription and the primary
// button TableEmptyStateButton) or the legacy look (the 11px secondary TableEmptyStateText with the link line
// TableEmptyStateAction under it). Lays the parts out in a new vertical layout of the frame. The owner forwards to it the events
// of Text() (PaletteChange / StyleChange: UpdateActionText) and of EnabledFrom() (EnabledChange: UpdateButtonEnabled); it is
// installed as their event filter here.
class WidgetsEmptyStateParts
{
public:
    explicit WidgetsEmptyStateParts(QFrame* frame);

    // The legacy look: the text and an optional link line (actionText: <a>...</a> marks a link inside a sentence)
    void SetText(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action);
    void SetContent(const WidgetsEmptyStateContent& content);
    // The height of the content with the full picture
    qint32 HeightHint() const;
    // The picture by the height of the frame: full, smaller or none (a low area shows the texts and the button only)
    void Fit(qint32 height);
    // The link line again: its plain part has the color of the text label (a theme change)
    void UpdateActionText();
    void UpdateButtonEnabled();

    bool HasButton() const { return m_hasButton; }
    // The legacy link line is shown with an action
    bool HasAction() const { return m_actionHandler != nullptr; }
    void RunAction() const;

    QLabel* Text() const { return m_text; }
    QLabel* Action() const { return m_action; }
    QAbstractButton* EnabledFrom() const { return m_enabledFrom.data(); }

private:
    void setEnabledFrom(QAbstractButton* button);
    qint32 textHeight() const;

    QFrame* m_frame;
    QLabel* m_image;
    QLabel* m_text;
    QLabel* m_action;
    QLabel* m_title;
    QLabel* m_description;
    QWidget* m_buttonRow;
    QPushButton* m_button;
    FAction m_actionHandler;             // the link line shown
    FTranslationHandler m_actionText;
    FAction m_buttonHandler;             // the button shown
    QPointer<QAbstractButton> m_enabledFrom;
    qint32 m_buttonRole = 0;
    bool m_hasButton = false;
};

// The empty state of a table / tree / list (the web Skeleton of the tables, "no_data_available.svg"): the picture (96px) and
// the text ("No data available", 11px secondary) in the middle of the view, while its model has no rows under the root
// index (no model, an empty model, a filter that hides every row). One empty state only, the same on every page: the "new"
// last row of an editable table (LastEditRowRole) alone stays the empty state of a grid the user types into (an unnumbered
// "-" row in two or more input columns, no picture); a list (one input column: records are added by its Add button), a
// read-only view and SetHideAppendRowWhenEmpty show the picture with that row hidden, and a double-click on the empty list
// brings the row back to type into. Lies over the viewport (under the header), transparent for the mouse while it has no
// button (a state with a button takes the clicks; those it does not use go on to the viewport); follows the model changes and
// a model set later (setModel). Looks: style/widgets.qss (QFrame#TableEmptyState and the parts of WidgetsEmptyStateParts). A
// view lower than the picture with the texts shows the texts only.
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
    // The records of the view are added by its Add button only: the append row is hidden all the time, with records too, and no
    // double-click brings it back. The row stays in the model (the Add button creates a record from it: AddRecord; so do the
    // import, the paste and the autotests). Attaches the state when the view has none.
    static void SetHideAppendRow(QAbstractItemView* view, bool hide = true);
    // A new record from the append row (shown or hidden), as value typed in its column; then the record is made current and
    // edited in editColumn (-1 - not edited). false - no append row (read-only) or no record came.
    static bool AddRecord(QAbstractItemView* view, qint32 column, const QVariant& value, qint32 editColumn = -1);
    // The first input cell of the append row hidden by SetHideAppendRow: a paste without a selected row adds the records there.
    // Invalid - the row is shown or there is none.
    static QModelIndex HiddenAppendCell(const QAbstractItemView* view);
    // The height the shown title / description / button need under the header (0 - no such state is shown): the size hint of a
    // table as high as its rows (WidgetsAdjustableTableView)
    static qint32 HeightHint(const QAbstractItemView* view);
    // The view's own message instead of "No data available" (e.g. "No boundaries are selected"), with an optional link-styled
    // action under it (a click on it runs action); shown over the view while the message is set. text nullptr: no message
    // (also clears SetMessageContent). actionText: the whole line is the link; a part marked <a>...</a> is the link inside a
    // sentence in the text color (a click on the line runs action). Legacy look: new views use SetMessageContent.
    static void SetMessage(QAbstractItemView* view, const FTranslationHandler& text, const FTranslationHandler& actionText = nullptr,
                           const FAction& action = nullptr);
    // WPS-3710: the view's message as a title, a description and a button (WidgetsEmptyStateContent), shown over the view while
    // set, as SetMessage; SetMessage(view, nullptr) clears it.
    static void SetMessageContent(QAbstractItemView* view, const WidgetsEmptyStateContent& content);
    // The text of the empty view instead of "No data available", with an optional link as SetMessage; unlike SetMessage it is
    // shown only while the view has no rows, a message wins. text nullptr: the default. Legacy look: new views use
    // SetEmptyContent. Call it after the view is created (WidgetsTableViewBase attaches the state in its constructor).
    static void SetEmptyText(QAbstractItemView* view, const FTranslationHandler& text, const FTranslationHandler& actionText = nullptr,
                             const FAction& action = nullptr);
    // WPS-3710: the empty view shows a title, a description and a button (Cloud "No well plans yet" + "+ Add Plan") instead
    // of "No data available"; shown only while the view has no rows, a message wins. A content without a title: the default.
    static void SetEmptyContent(QAbstractItemView* view, const WidgetsEmptyStateContent& content);
    // The "new" row of an editable table (LastEditRowRole: TViewModelsEditTable) is shown, made current and edited in its first
    // editable column: the Add button of a table whose records come from that row (WPS-3709: BHA / Casing items, Slidesheet). The
    // row an empty list hides is shown as by a double-click on it. false - no editable append row (read-only, filtered out).
    static bool EditAppendRow(QAbstractItemView* view);

private:
    WidgetsTableEmptyState(QAbstractItemView* view, const FTranslationHandler& text);

    static WidgetsTableEmptyState* find(const QAbstractItemView* view);
    // The row with LastEditRowRole: the last one or the first one of a reversed sort; -1 - none
    static qint32 appendRowOf(const QAbstractItemView* view);
    bool eventFilter(QObject* watched, QEvent* event) override;
    void fitViewport();
    void setModel(QAbstractItemModel* model);
    void updateState();
    static void refresh(QAbstractItemView* view);
    // Visible input columns of the append row (0: a read-only view or row)
    qint32 appendRowInputColumns() const;
    // Hides / shows the append row as updateState decided; again after the view handled the model change (deferred)
    void applyAppendRowHidden();
    // SetHideAppendRow: only the append row is hidden, wherever the inserts and the sort moved the hidden section
    void syncAppendRowAlwaysHidden();
    // Double-click on an empty list: the append row is shown and edited in the column under the mouse
    void revealAppendRow(const QPoint& viewportPos);
    void checkRevealedRow();
    void setMessage(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action);
    void setMessageContent(const WidgetsEmptyStateContent& content);
    void setEmptyText(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action);
    void setEmptyContent(const WidgetsEmptyStateContent& content);
    // The message of the view, else the content / text of the empty view, else the default
    void applyText();
    bool hasVisibleNotifier();

    QAbstractItemView* m_view;
    WidgetsEmptyStateParts m_parts;
    FTranslationHandler m_defaultText;
    FTranslationHandler m_messageText;   // SetMessage
    FTranslationHandler m_messageActionText;
    FAction m_messageAction;
    WidgetsEmptyStateContent m_messageContent; // SetMessageContent
    bool m_messageIsContent = false;
    FTranslationHandler m_emptyText;     // SetEmptyText
    FTranslationHandler m_emptyActionText;
    FAction m_emptyAction;
    WidgetsEmptyStateContent m_emptyContent; // SetEmptyContent
    bool m_emptyIsContent = false;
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

// The empty state of an area that is not an item view (a card without its object, a list of cards; WPS-3710): the parts of
// WidgetsEmptyStateParts - the same look as WidgetsTableEmptyState. Lies over its parent (follows its size, on top of its other
// children); visibility is set by the caller.
class WidgetsEmptyState : public QFrame
{
    using Super = QFrame;
public:
    explicit WidgetsEmptyState(QWidget* parent);

    // The title, the description and the button (WPS-3710)
    void SetContent(const WidgetsEmptyStateContent& content);
    // The legacy look: the text, an optional link under it and its action, as WidgetsTableEmptyState::SetMessage (<a>...</a>
    // marks a link inside a sentence)
    void SetText(const FTranslationHandler& text, const FTranslationHandler& actionText = nullptr, const FAction& action = nullptr);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void fit();

    WidgetsEmptyStateParts m_parts;
    bool m_actionUpdateQueued = false;
};

#endif // WIDGETSTABLEEMPTYSTATE_H
