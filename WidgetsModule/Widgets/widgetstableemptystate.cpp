#include "widgetstableemptystate.h"

#include <QAbstractItemView>
#include <QTableView>
#include <QHeaderView>
#include <QBoxLayout>
#include <QEvent>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QMenu>
#include <QApplication>
#include <QMouseEvent>

#include <WidgetsModule/internal.hpp>
#include <WidgetsModule/TableViews/widgetsadjustabletableview.h>
#include <PropertiesModule/Ui/styleutils.h>

namespace {
const qint32 ImageSize = 96; // the web skeleton picture (max-height 96)
const qint32 CompactImageSize = 48; // a short table (EOU Casing Program, a drawer open): the same picture, smaller (SD3-09)
const qint32 Spacing = 8;    // the web picture - text gap and the body padding (spacer * 2)
const qint32 ContentGap = 8; // WPS-3710 (Cloud empty state): the picture - title and the description - button gaps are 16px
const char* SuppressedProperty = "w_tableEmptyStateSuppressed";
const char* HideAppendRowProperty = "w_tableEmptyStateHidesAppendRow";
const char* AlwaysHideAppendRowProperty = "w_tableEmptyStateNoAppendRow";

// The action line of an empty state (rich text): a part marked <a>...</a> is the link - the color of the line (QSS: accent) -
// inside a sentence in the color of the text label (secondary); without the mark the whole line is the link.
QString actionHtml(const QString& text, const QLabel* textLabel)
{
    const qint32 start = text.indexOf(QStringLiteral("<a>"));
    const qint32 end = start >= 0 ? text.indexOf(QStringLiteral("</a>"), start) : -1;
    if(start < 0 || end < 0) {
        return text.toHtmlEscaped();
    }
    textLabel->ensurePolished(); // the QSS color of the label
    const QString color = textLabel->palette().color(textLabel->foregroundRole()).name();
    auto plain = [&color](const QString& part) {
        return part.isEmpty() ? QString() : QStringLiteral("<span style=\"color:%1\">%2</span>").arg(color, part.toHtmlEscaped());
    };
    return plain(text.left(start)) + text.mid(start + 3, end - start - 3).toHtmlEscaped() + plain(text.mid(end + 4));
}
}

WidgetsEmptyStateContent::WidgetsEmptyStateContent(const FTranslationHandler& title, const FTranslationHandler& description)
    : Title(title)
    , Description(description)
{
}

WidgetsEmptyStateContent& WidgetsEmptyStateContent::SetButton(const FTranslationHandler& text, const FAction& action, bool plusIcon)
{
    ButtonText = text;
    ButtonAction = action;
    ButtonPlusIcon = plusIcon;
    return *this;
}

// A read-only view leaves its buttons enabled and marks them (ForceDisabled of the connectors)
static bool isButtonEnabled(const QAbstractButton* button)
{
    return button->isEnabled() && !button->property(WidgetProperties::ForceDisabled).toBool();
}

WidgetsEmptyStateContent& WidgetsEmptyStateContent::SetAddButton(const FTranslationHandler& text, QAbstractButton* headerButton)
{
    Q_ASSERT(headerButton != nullptr);
    QPointer<QAbstractButton> guarded(headerButton);
    SetButton(text, [guarded]{
        if(guarded.isNull() || !isButtonEnabled(guarded.data())) {
            return; // a disabled header button does nothing
        }
        // A drop-down header button (setMenu: Well Design "+ Add Section") opens its own menu under the HEADER button, as a
        // click on it does (BHA / Casing "+ Add Item": the click connector pops the popup under the header button); the empty
        // state never pops a copy of the menu under its own button.
        if(auto* pushButton = qobject_cast<QPushButton*>(guarded.data())) {
            if(pushButton->menu() != nullptr) {
                pushButton->showMenu();
                return;
            }
        } else if(auto* toolButton = qobject_cast<QToolButton*>(guarded.data())) {
            if(toolButton->menu() != nullptr) {
                toolButton->showMenu();
                return;
            }
        }
        guarded->click(); // the header action
    }, true);
    return SetEnabledFrom(headerButton);
}

WidgetsEmptyStateContent& WidgetsEmptyStateContent::SetEnabledFrom(QAbstractButton* button)
{
    EnabledFrom = button;
    return *this;
}

WidgetsEmptyStateParts::WidgetsEmptyStateParts(QFrame* frame)
    : m_frame(frame)
    , m_image(new QLabel())
    , m_text(new QLabel())
    , m_action(new QLabel())
    , m_title(new QLabel())
    , m_description(new QLabel())
    , m_buttonRow(new QWidget())
    , m_button(new QPushButton())
{
    Q_ASSERT(frame != nullptr);
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(Spacing, Spacing, Spacing, Spacing);
    layout->setSpacing(Spacing);
    layout->addStretch(1);
    m_image->setObjectName(QStringLiteral("TableEmptyStateImage")); // the picture: style/widgets.qss (image)
    m_image->setFixedSize(ImageSize, ImageSize);
    layout->addWidget(m_image, 0, Qt::AlignHCenter);

    // WPS-3710 content: the title, the description and the primary button (hidden in the legacy look)
    m_title->setObjectName(QStringLiteral("TableEmptyStateTitle"));
    m_title->setAlignment(Qt::AlignCenter);
    m_title->setWordWrap(true);
    m_title->setContentsMargins(0, ContentGap, 0, 0); // hidden with the title
    m_title->setVisible(false);
    layout->addWidget(m_title);
    m_description->setObjectName(QStringLiteral("TableEmptyStateDescription"));
    m_description->setAlignment(Qt::AlignCenter);
    m_description->setWordWrap(true);
    m_description->setVisible(false);
    layout->addWidget(m_description);

    // The legacy look. The full width of the state, the text centered: a long message wraps instead of being cut (SD3-05: "No
    // boundaries are")
    m_text->setObjectName(QStringLiteral("TableEmptyStateText"));
    m_text->setAlignment(Qt::AlignCenter);
    m_text->setWordWrap(true);
    layout->addWidget(m_text);
    m_action->setObjectName(QStringLiteral("TableEmptyStateAction"));
    m_action->setAlignment(Qt::AlignCenter);
    m_action->setVisible(false);
    m_action->setWordWrap(true);
    m_action->setTextFormat(Qt::RichText); // actionHtml: a link inside a sentence
    m_action->setCursor(Qt::PointingHandCursor);
    layout->addWidget(m_action);

    // The button row: a widget of its own, so that its gap goes with it
    m_buttonRow->setObjectName(QStringLiteral("TableEmptyStateButtonRow"));
    auto* buttonLayout = new QHBoxLayout(m_buttonRow);
    buttonLayout->setContentsMargins(0, ContentGap, 0, 0);
    buttonLayout->setSpacing(0);
    m_button->setObjectName(QStringLiteral("TableEmptyStateButton"));
    m_button->setCursor(Qt::PointingHandCursor);
    // Not focused by a click: the button goes away with the state when its action fills the view (the append row it edits)
    m_button->setFocusPolicy(Qt::TabFocus);
    buttonLayout->addWidget(m_button, 0, Qt::AlignHCenter);
    m_buttonRow->setVisible(false);
    layout->addWidget(m_buttonRow);
    layout->addStretch(1);

    QObject::connect(m_button, &QPushButton::clicked, frame, [this]{
        auto handler = m_buttonHandler; // the handler may change the content
        if(handler != nullptr) {
            handler();
        }
    });
    m_text->installEventFilter(frame);   // a theme change: the action line follows the text color (UpdateActionText)
    m_action->installEventFilter(frame); // WidgetsEmptyState: a click on the link line
}

void WidgetsEmptyStateParts::SetText(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action)
{
    m_hasButton = false;
    m_buttonHandler = nullptr;
    setEnabledFrom(nullptr);
    m_title->setVisible(false);
    m_description->setVisible(false);
    m_buttonRow->setVisible(false);

    WidgetLabelWrapper(m_text).SetText(text);
    m_text->setVisible(true);
    const bool hasAction = actionText != nullptr && action != nullptr;
    m_actionHandler = hasAction ? action : nullptr;
    m_actionText = hasAction ? actionText : nullptr;
    UpdateActionText();
    m_action->setVisible(hasAction);
}

void WidgetsEmptyStateParts::SetContent(const WidgetsEmptyStateContent& content)
{
    m_actionHandler = nullptr;
    m_actionText = nullptr;
    m_text->setVisible(false);
    m_action->setVisible(false);

    WidgetLabelWrapper(m_title).SetText(content.Title);
    m_title->setVisible(true);
    if(content.Description != nullptr) {
        WidgetLabelWrapper(m_description).SetText(content.Description);
    }
    m_description->setVisible(content.Description != nullptr);

    m_hasButton = content.HasButton();
    m_buttonHandler = m_hasButton ? content.ButtonAction : nullptr;
    if(m_hasButton) {
        WidgetPushButtonWrapper(m_button).SetText(content.ButtonText);
        // The primary button of the theme (accent fill, hover / pressed / disabled by the role); "+ Add ..." with the plus icon of
        // the role. The icon of the plus role stays on the button after the role change: removed for the plain role.
        const ButtonRole role = content.ButtonPlusIcon ? ButtonRole::AddIconAccented : ButtonRole::Save;
        if(m_buttonRole != (qint32)role) {
            m_buttonRole = (qint32)role;
            WidgetPushButtonWrapper(m_button).SetControl(role, true);
            if(role == ButtonRole::Save) {
                m_button->setIcon(QIcon());
            }
        }
    }
    setEnabledFrom(m_hasButton ? content.EnabledFrom.data() : nullptr);
    m_buttonRow->setVisible(m_hasButton);
}

void WidgetsEmptyStateParts::setEnabledFrom(QAbstractButton* button)
{
    if(m_enabledFrom.data() != button) {
        if(!m_enabledFrom.isNull()) {
            m_enabledFrom->removeEventFilter(m_frame);
        }
        m_enabledFrom = button;
        if(button != nullptr) {
            button->installEventFilter(m_frame); // EnabledChange, ForceDisabled: UpdateButtonEnabled
        }
    }
    UpdateButtonEnabled();
}

void WidgetsEmptyStateParts::UpdateButtonEnabled()
{
    // A header button that is gone (its view replaced) no longer limits the button
    m_button->setEnabled(m_enabledFrom.isNull() || isButtonEnabled(m_enabledFrom.data()));
}

void WidgetsEmptyStateParts::RunAction() const
{
    auto handler = m_actionHandler; // the handler may change the message
    if(handler != nullptr) {
        handler();
    }
}

qint32 WidgetsEmptyStateParts::HeightHint() const
{
    return ImageSize + textHeight() + 4 * Spacing;
}

// The texts and the button under the picture
qint32 WidgetsEmptyStateParts::textHeight() const
{
    qint32 result = 0;
    qint32 parts = 0;
    for(QWidget* widget : { static_cast<QWidget*>(m_title), static_cast<QWidget*>(m_description), static_cast<QWidget*>(m_text),
                            static_cast<QWidget*>(m_action), m_buttonRow }) {
        if(widget->isVisibleTo(m_frame)) {
            result += widget->sizeHint().height();
            ++parts;
        }
    }
    return result + qMax(0, parts - 1) * Spacing;
}

void WidgetsEmptyStateParts::Fit(qint32 height)
{
    // The picture is full, smaller (the QSS image scales to the label) or none
    const qint32 textHeight = this->textHeight();
    qint32 imageSize = 0;
    if(height >= ImageSize + textHeight + 4 * Spacing) {
        imageSize = ImageSize;
    } else if(height >= CompactImageSize + textHeight + 3 * Spacing) {
        imageSize = CompactImageSize;
    }
    if(imageSize > 0 && m_image->width() != imageSize) {
        m_image->setFixedSize(imageSize, imageSize);
    }
    m_image->setVisible(imageSize > 0);
}

void WidgetsEmptyStateParts::UpdateActionText()
{
    if(m_actionText == nullptr) {
        return;
    }
    const FTranslationHandler actionText = m_actionText;
    const QLabel* textLabel = m_text; // a child of this state, as the action label
    WidgetLabelWrapper(m_action).SetText([actionText, textLabel]{
        return actionHtml(actionText(), textLabel);
    });
}

void WidgetsTableEmptyState::Attach(QAbstractItemView* view, const FTranslationHandler& text)
{
    Q_ASSERT(view != nullptr);
    if(find(view) != nullptr) {
        return;
    }
    new WidgetsTableEmptyState(view, text);
}

WidgetsTableEmptyState* WidgetsTableEmptyState::find(const QAbstractItemView* view)
{
    auto* frame = view->viewport()->findChild<QFrame*>(QStringLiteral("TableEmptyState"), Qt::FindDirectChildrenOnly);
    return static_cast<WidgetsTableEmptyState*>(frame);
}

void WidgetsTableEmptyState::SetSuppressed(QAbstractItemView* view, bool suppressed)
{
    Q_ASSERT(view != nullptr);
    if(view->property(SuppressedProperty).toBool() == suppressed) {
        return;
    }
    view->setProperty(SuppressedProperty, suppressed);
    refresh(view);
}

void WidgetsTableEmptyState::SetHideAppendRowWhenEmpty(QAbstractItemView* view, bool hide)
{
    Q_ASSERT(view != nullptr);
    if(view->property(HideAppendRowProperty).toBool() == hide) {
        return;
    }
    view->setProperty(HideAppendRowProperty, hide);
    refresh(view);
}

void WidgetsTableEmptyState::SetHideAppendRow(QAbstractItemView* view, bool hide)
{
    Q_ASSERT(view != nullptr);
    Attach(view);
    if(view->property(AlwaysHideAppendRowProperty).toBool() == hide) {
        return;
    }
    view->setProperty(AlwaysHideAppendRowProperty, hide);
    if(!hide) {
        auto* table = qobject_cast<QTableView*>(view);
        const qint32 row = appendRowOf(view);
        if(table != nullptr && row >= 0) {
            table->setRowHidden(row, false);
        }
    }
    refresh(view);
}

qint32 WidgetsTableEmptyState::appendRowOf(const QAbstractItemView* view)
{
    const QAbstractItemModel* model = view->model();
    if(model == nullptr) {
        return -1;
    }
    const auto root = view->rootIndex();
    for(const qint32 row : { model->rowCount(root) - 1, 0 }) {
        if(row >= 0 && model->index(row, 0, root).data(LastEditRowRole).toBool()) {
            return row;
        }
    }
    return -1;
}

bool WidgetsTableEmptyState::AddRecord(QAbstractItemView* view, qint32 column, const QVariant& value, qint32 editColumn)
{
    Q_ASSERT(view != nullptr);
    const qint32 appendRow = appendRowOf(view);
    if(appendRow < 0) {
        return false;
    }
    QAbstractItemModel* model = view->model();
    const auto root = view->rootIndex();
    const qint32 rows = model->rowCount(root);
    model->setData(model->index(appendRow, column, root), value);
    if(model->rowCount(root) <= rows) {
        return false; // refused, or the model adds it later (a calculated list)
    }
    if(editColumn >= 0) {
        // The new record is the one before the append row
        const qint32 newAppendRow = appendRowOf(view);
        const qint32 record = newAppendRow > 0 ? newAppendRow - 1 : model->rowCount(root) - 1;
        const QModelIndex index = model->index(record, editColumn, root);
        view->setFocus();
        view->scrollTo(index);
        view->setCurrentIndex(index);
        view->edit(index);
    }
    return true;
}

QModelIndex WidgetsTableEmptyState::HiddenAppendCell(const QAbstractItemView* view)
{
    Q_ASSERT(view != nullptr);
    const qint32 row = view->property(AlwaysHideAppendRowProperty).toBool() ? appendRowOf(view) : -1;
    if(row < 0) {
        return QModelIndex();
    }
    const auto* table = qobject_cast<const QTableView*>(view);
    const auto root = view->rootIndex();
    for(qint32 column = 0; column < view->model()->columnCount(root); ++column) {
        const QModelIndex index = view->model()->index(row, column, root);
        if((table == nullptr || !table->isColumnHidden(column)) && index.flags().testFlag(Qt::ItemIsEditable)) {
            return index;
        }
    }
    return QModelIndex();
}

qint32 WidgetsTableEmptyState::HeightHint(const QAbstractItemView* view)
{
    const auto* state = find(view);
    if(state == nullptr || state->isHidden() || !(state->m_hasMessage ? state->m_messageIsContent : state->m_emptyIsContent)) {
        return 0;
    }
    return state->m_parts.HeightHint();
}

void WidgetsTableEmptyState::SetMessage(QAbstractItemView* view, const FTranslationHandler& text, const FTranslationHandler& actionText,
                                        const FAction& action)
{
    Q_ASSERT(view != nullptr);
    if(auto* state = find(view)) {
        state->setMessage(text, actionText, action);
    }
}

void WidgetsTableEmptyState::SetMessageContent(QAbstractItemView* view, const WidgetsEmptyStateContent& content)
{
    Q_ASSERT(view != nullptr);
    if(auto* state = find(view)) {
        state->setMessageContent(content);
    }
}

void WidgetsTableEmptyState::SetEmptyText(QAbstractItemView* view, const FTranslationHandler& text, const FTranslationHandler& actionText,
                                          const FAction& action)
{
    Q_ASSERT(view != nullptr);
    if(auto* state = find(view)) {
        state->setEmptyText(text, actionText, action);
    }
}

void WidgetsTableEmptyState::SetEmptyContent(QAbstractItemView* view, const WidgetsEmptyStateContent& content)
{
    Q_ASSERT(view != nullptr);
    if(auto* state = find(view)) {
        state->setEmptyContent(content);
    }
}

bool WidgetsTableEmptyState::EditAppendRow(QAbstractItemView* view)
{
    Q_ASSERT(view != nullptr);
    QAbstractItemModel* model = view->model();
    if(model == nullptr) {
        return false;
    }
    if(auto* state = find(view)) {
        // An empty list hides its append row: shown and edited as by a double-click on the empty list
        if(!view->property(AlwaysHideAppendRowProperty).toBool() && state->m_wantAppendRowHidden && !state->m_hasMessage && !state->m_model.isNull() && state->appendRowInputColumns() > 0) {
            state->revealAppendRow(QPoint(-1, -1)); // no column under the mouse: the first editable one
            return true;
        }
    }
    auto* table = qobject_cast<QTableView*>(view);
    const auto root = view->rootIndex();
    const qint32 rows = model->rowCount(root);
    // The append row is the last one (or the first one of a reversed sort)
    for(const qint32 row : { rows - 1, 0 }) {
        if(row < 0 || !model->index(row, 0, root).data(LastEditRowRole).toBool()) {
            continue;
        }
        for(qint32 column = 0; column < model->columnCount(root); ++column) {
            const QModelIndex index = model->index(row, column, root);
            if((table != nullptr && table->isColumnHidden(column)) || !index.flags().testFlag(Qt::ItemIsEditable)) {
                continue;
            }
            if(table != nullptr && table->isRowHidden(row)) {
                table->setRowHidden(row, false);
            }
            view->setFocus();
            view->scrollTo(index);
            view->setCurrentIndex(index);
            view->edit(index);
            return true;
        }
        return false;
    }
    return false;
}

void WidgetsTableEmptyState::refresh(QAbstractItemView* view)
{
    if(auto* state = find(view)) {
        state->updateState();
    }
}

WidgetsTableEmptyState::WidgetsTableEmptyState(QAbstractItemView* view, const FTranslationHandler& text)
    : Super(view->viewport())
    , m_view(view)
    , m_parts(this)
    , m_defaultText(text != nullptr ? text : TR(QObject::tr("No data available")))
{
    setObjectName(QStringLiteral("TableEmptyState"));
    // The clicks and the context menu go to the view; a state with a button takes the clicks (applyText), the ones it leaves
    // (QWidget ignores them) go on to the viewport
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    m_parts.SetText(m_defaultText, nullptr, nullptr);

    view->viewport()->installEventFilter(this);
    view->installEventFilter(this); // its notifier frames (ChildPolished)
    fitViewport();
    setModel(view->model());
}

void WidgetsTableEmptyState::fitViewport()
{
    setGeometry(m_view->viewport()->rect());
    m_parts.Fit(height());
}

bool WidgetsTableEmptyState::hasVisibleNotifier()
{
    // A notifier frame of the view (NotifierFrame over a table: the errors of its calculation) shows the view's message:
    // the empty state is not drawn under it (UT3-07: the AC per Well link ran across the picture). Watched for show / hide.
    bool result = false;
    for(QObject* parent : { static_cast<QObject*>(m_view), static_cast<QObject*>(m_view->viewport()) }) {
        for(QObject* child : parent->children()) {
            // NotifierFrame has no Q_OBJECT: its class name is TopNotifierFrame
            if(!child->isWidgetType() || !child->inherits("TopNotifierFrame")) {
                continue;
            }
            if(!m_notifiers.contains(child)) {
                m_notifiers.insert(child);
                child->installEventFilter(this);
                connect(child, &QObject::destroyed, this, [this, child]{ m_notifiers.remove(child); });
            }
            result = result || !static_cast<QWidget*>(child)->isHidden(); // shown (also while the view is hidden)
        }
    }
    return result;
}

bool WidgetsTableEmptyState::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == m_parts.Text()) {
        if((event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) && m_parts.HasAction() && !m_actionUpdateQueued) {
            m_actionUpdateQueued = true;
            QMetaObject::invokeMethod(this, [this]{
                m_actionUpdateQueued = false;
                m_parts.UpdateActionText();
            }, Qt::QueuedConnection);
        }
        return Super::eventFilter(watched, event);
    }
    if(watched == m_parts.EnabledFrom()) {
        if(event->type() == QEvent::EnabledChange || event->type() == QEvent::DynamicPropertyChange) {
            m_parts.UpdateButtonEnabled(); // the header Add button the empty-state button repeats
        }
        return Super::eventFilter(watched, event);
    }
    if(watched != m_view->viewport() && m_notifiers.contains(watched)) {
        if(event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent || event->type() == QEvent::Show
           || event->type() == QEvent::Hide) {
            QMetaObject::invokeMethod(this, [this]{ updateState(); }, Qt::QueuedConnection);
        }
        return Super::eventFilter(watched, event);
    }
    if(watched == m_view) {
        if(event->type() == QEvent::ChildPolished) {
            QMetaObject::invokeMethod(this, [this]{ updateState(); }, Qt::QueuedConnection); // maybe a new notifier frame
        }
        return Super::eventFilter(watched, event);
    }
    if(watched == m_view->viewport()) {
        switch(event->type()) {
        case QEvent::Resize:
            fitViewport();
            break;
        case QEvent::Show:
            updateState(); // the view may have become read-only (or editable) while hidden: its append row follows
            break;
        case QEvent::MouseButtonDblClick:
            // An empty list: the double-click brings its append row back to type the first record into
            if(isVisible() && m_wantAppendRowHidden && !m_view->property(AlwaysHideAppendRowProperty).toBool() && !m_hasMessage && !m_model.isNull() && appendRowInputColumns() > 0) {
                revealAppendRow(static_cast<QMouseEvent*>(event)->pos());
                return true;
            }
            break;
        case QEvent::MouseButtonRelease:
            if(isVisible() && m_parts.HasAction() && m_parts.Action()->isVisible()
               && m_parts.Action()->geometry().contains(mapFrom(m_view->viewport(), static_cast<QMouseEvent*>(event)->pos()))) {
                m_parts.RunAction();
                return true;
            }
            break;
        case QEvent::MouseMove:
            if(isVisible() && m_parts.HasAction() && m_parts.Action()->isVisible()) {
                const bool overAction = m_parts.Action()->geometry().contains(mapFrom(m_view->viewport(), static_cast<QMouseEvent*>(event)->pos()));
                if(overAction) {
                    m_view->viewport()->setCursor(Qt::PointingHandCursor);
                } else if(m_view->viewport()->cursor().shape() == Qt::PointingHandCursor) {
                    m_view->viewport()->unsetCursor();
                }
            }
            break;
        case QEvent::Paint:
            // The viewport scroll (QWidget::scroll) moves the children: the state stays over the whole viewport
            if(pos() != QPoint(0, 0)) {
                move(0, 0);
            }
            // R5-05: a state that no longer matches the rows (a model that filled its rows without rowsInserted / modelReset,
            // a new root index) is checked again after this paint - the picture was left over a filled table on light WP
            // pages. Deferred: no visibility change from inside the paint.
            if(!m_stateCheckQueued && !m_model.isNull() && m_view->model() == m_model.data()
               && (m_model->rowCount(m_view->rootIndex()) != m_stateRows || QPersistentModelIndex(m_view->rootIndex()) != m_stateRoot)) {
                m_stateCheckQueued = true;
                QMetaObject::invokeMethod(this, [this]{
                    m_stateCheckQueued = false;
                    updateState();
                }, Qt::QueuedConnection);
            }
            // The view has no signal for setModel: a new model is noticed at the next paint of the viewport
            if(m_view->model() != m_model.data() && !m_updateQueued) {
                m_updateQueued = true;
                QMetaObject::invokeMethod(this, [this]{
                    m_updateQueued = false;
                    setModel(m_view->model());
                }, Qt::QueuedConnection);
            }
            break;
        default:
            break;
        }
    }
    return Super::eventFilter(watched, event);
}

void WidgetsTableEmptyState::setModel(QAbstractItemModel* model)
{
    for(const auto& connection : m_modelConnections) {
        disconnect(connection);
    }
    m_modelConnections.clear();
    m_model = model;
    if(model != nullptr) {
        auto update = [this]{ updateState(); };
        m_modelConnections.append(connect(model, &QAbstractItemModel::rowsInserted, this, update));
        m_modelConnections.append(connect(model, &QAbstractItemModel::rowsRemoved, this, update));
        m_modelConnections.append(connect(model, &QAbstractItemModel::rowsMoved, this, update));
        m_modelConnections.append(connect(model, &QAbstractItemModel::modelReset, this, update));
        m_modelConnections.append(connect(model, &QAbstractItemModel::layoutChanged, this, update));
    }
    updateState();
}

qint32 WidgetsTableEmptyState::appendRowInputColumns() const
{
    if(m_view->editTriggers() == QAbstractItemView::NoEditTriggers) {
        return 0;
    }
    const auto* table = qobject_cast<QTableView*>(m_view);
    const auto root = m_view->rootIndex();
    const qint32 columns = m_model->columnCount(root);
    qint32 result = 0;
    for(qint32 column = 0; column < columns; ++column) {
        if(table != nullptr && table->isColumnHidden(column)) {
            continue;
        }
        if(m_model->index(0, column, root).flags().testFlag(Qt::ItemIsEditable)) {
            ++result;
        }
    }
    return result;
}

void WidgetsTableEmptyState::applyAppendRowHidden()
{
    auto* table = qobject_cast<QTableView*>(m_view);
    if(table == nullptr || m_model.isNull()) {
        return;
    }
    if(m_view->property(AlwaysHideAppendRowProperty).toBool()) {
        syncAppendRowAlwaysHidden();
        return;
    }
    const auto root = m_view->rootIndex();
    const qint32 rows = m_model->rowCount(root);
    if(m_wantAppendRowHidden) {
        m_appendRowHidden = true;
        // Hidden again every time: a model reset shows all the rows of the header
        if(rows == 1 && !table->isRowHidden(0)) {
            table->setRowHidden(0, true);
        }
        return;
    }
    if(!m_appendRowHidden) {
        return; // only the row hidden here is shown again
    }
    m_appendRowHidden = false;
    // Records came (or the row is wanted): the section hidden here is shown again. It was section 0; after a reset or a layout
    // change of a model that puts the first record before the "new" row, section 0 holds that record (WPS-3709 C2: the first
    // projection stayed hidden in the Projections Summary), after an insert the hidden section moved with the "new" row to the end.
    if(rows > 0 && table->isRowHidden(0)) {
        table->setRowHidden(0, false);
    }
    if(rows > 1 && table->isRowHidden(rows - 1) && m_model->index(rows - 1, 0, root).data(LastEditRowRole).toBool()) {
        table->setRowHidden(rows - 1, false);
    }
}

void WidgetsTableEmptyState::syncAppendRowAlwaysHidden()
{
    auto* table = qobject_cast<QTableView*>(m_view);
    if(table == nullptr || m_view->model() != m_model.data()) {
        return;
    }
    const qint32 rows = m_model->rowCount(m_view->rootIndex());
    if(table->verticalHeader()->count() != rows) {
        return; // the header has not handled the change yet: the deferred call follows
    }
    const qint32 appendRow = appendRowOf(m_view);
    if(appendRow >= 0 && !table->isRowHidden(appendRow)) {
        table->setRowHidden(appendRow, true);
    }
    // A section hidden for the append row that holds a record now (a reset keeps the hidden sections by their numbers)
    if(table->verticalHeader()->hiddenSectionCount() > (appendRow >= 0 ? 1 : 0)) {
        for(qint32 row = 0; row < rows; ++row) {
            if(row != appendRow && table->isRowHidden(row)) {
                table->setRowHidden(row, false);
            }
        }
    }
}

void WidgetsTableEmptyState::updateState()
{
    bool empty = true;
    m_wantAppendRowHidden = false;
    m_stateRows = -1;
    m_stateRoot = QPersistentModelIndex();
    if(!m_model.isNull()) {
        const auto root = m_view->rootIndex();
        const qint32 rows = m_model->rowCount(root);
        m_stateRows = rows;
        m_stateRoot = root;
        // An editable table (TViewModelsEditTable) always has the "new" last row. With it alone the table is empty and shows
        // ONE empty state, the same on every page (UT2-25): an input grid (two or more input columns) keeps the unnumbered "-"
        // row to type the first record into; a list with one input column (records come from its Add button: Daily Report,
        // BHA, Casing, Projections), a read-only view and SetHideAppendRowWhenEmpty show the picture with the row hidden.
        const bool appendRowOnly = rows == 1 && m_model->index(0, 0, root).data(LastEditRowRole).toBool();
        if(!appendRowOnly) {
            m_revealed = false;
        }
        const bool inputGrid = appendRowOnly && !m_view->property(HideAppendRowProperty).toBool()
                               && !m_view->property(AlwaysHideAppendRowProperty).toBool() && appendRowInputColumns() >= 2;
        m_wantAppendRowHidden = appendRowOnly && !inputGrid && !m_revealed;
        empty = rows == 0 || m_wantAppendRowHidden;
    }
    applyAppendRowHidden();
    // The view handles the same model signal maybe after this one (its header resets the hidden rows): applied again after it
    if(!m_rowSyncQueued) {
        m_rowSyncQueued = true;
        QMetaObject::invokeMethod(this, [this]{
            m_rowSyncQueued = false;
            applyAppendRowHidden();
        }, Qt::QueuedConnection);
    }
    if(m_hasMessage) {
        empty = true; // the view's own message (an error) is shown over the table
    }
    if(m_view->property(SuppressedProperty).toBool() || hasVisibleNotifier()) {
        empty = false;
    }
    const bool shown = !isHidden();
    setVisible(empty);
    if(empty) {
        raise();
    }
    if(shown != empty && dynamic_cast<WidgetsAdjustableTableView*>(m_view) != nullptr) {
        // The table is as high as its rows: the room for the content of the state (HeightHint) comes and goes with it
        QMetaObject::invokeMethod(this, [this]{ m_view->doItemsLayout(); }, Qt::QueuedConnection);
    }
}

void WidgetsTableEmptyState::revealAppendRow(const QPoint& viewportPos)
{
    auto* table = qobject_cast<QTableView*>(m_view);
    if(table == nullptr || m_model.isNull()) {
        return;
    }
    m_revealed = true;
    updateState();
    const auto root = m_view->rootIndex();
    qint32 column = table->columnAt(viewportPos.x());
    if(column < 0 || !m_model->index(0, column, root).flags().testFlag(Qt::ItemIsEditable)) {
        column = -1;
        for(qint32 c = 0; c < m_model->columnCount(root); ++c) {
            if(!table->isColumnHidden(c) && m_model->index(0, c, root).flags().testFlag(Qt::ItemIsEditable)) {
                column = c;
                break;
            }
        }
    }
    if(column >= 0) {
        const QModelIndex index = m_model->index(0, column, root);
        m_view->setFocus(); // also from a button (EditAppendRow), not only a double-click on the view
        m_view->setCurrentIndex(index);
        m_view->edit(index);
    }
    // Hidden again when the user leaves the row without a record (the focus out of the view, no editor open)
    disconnect(m_focusConnection);
    m_focusConnection = connect(qApp, &QApplication::focusChanged, this, [this]{
        QMetaObject::invokeMethod(this, [this]{ checkRevealedRow(); }, Qt::QueuedConnection);
    });
}

void WidgetsTableEmptyState::checkRevealedRow()
{
    if(m_revealed && !m_model.isNull()) {
        const auto root = m_view->rootIndex();
        for(qint32 column = 0; column < m_model->columnCount(root); ++column) {
            if(m_view->indexWidget(m_model->index(0, column, root)) != nullptr) {
                return; // an editor (or its popup) is open on the row
            }
        }
        QWidget* focus = QApplication::focusWidget();
        if(focus != nullptr && (focus == m_view || m_view->isAncestorOf(focus))) {
            return;
        }
        m_revealed = false;
        updateState();
    }
    disconnect(m_focusConnection);
}

void WidgetsTableEmptyState::setMessage(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action)
{
    m_hasMessage = text != nullptr;
    m_messageIsContent = false;
    m_messageText = text;
    m_messageActionText = actionText;
    m_messageAction = action;
    m_messageContent = WidgetsEmptyStateContent();
    applyText();
    updateState();
}

void WidgetsTableEmptyState::setMessageContent(const WidgetsEmptyStateContent& content)
{
    m_hasMessage = content.Title != nullptr;
    m_messageIsContent = m_hasMessage;
    m_messageText = nullptr;
    m_messageActionText = nullptr;
    m_messageAction = nullptr;
    m_messageContent = content;
    applyText();
    updateState();
}

void WidgetsTableEmptyState::setEmptyText(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action)
{
    m_emptyIsContent = false;
    m_emptyContent = WidgetsEmptyStateContent();
    m_emptyText = text;
    m_emptyActionText = text != nullptr ? actionText : nullptr;
    m_emptyAction = text != nullptr ? action : nullptr;
    applyText();
    updateState();
}

void WidgetsTableEmptyState::setEmptyContent(const WidgetsEmptyStateContent& content)
{
    m_emptyIsContent = content.Title != nullptr;
    m_emptyContent = content;
    m_emptyText = nullptr;
    m_emptyActionText = nullptr;
    m_emptyAction = nullptr;
    applyText();
    updateState();
}

void WidgetsTableEmptyState::applyText()
{
    // The message of the view (SetMessage / SetMessageContent) wins over the empty view (SetEmptyContent / SetEmptyText), that
    // one over the default
    if(m_hasMessage) {
        if(m_messageIsContent) {
            m_parts.SetContent(m_messageContent);
        } else {
            m_parts.SetText(m_messageText, m_messageActionText, m_messageAction);
        }
    } else if(m_emptyIsContent) {
        m_parts.SetContent(m_emptyContent);
    } else {
        m_parts.SetText(m_emptyText != nullptr ? m_emptyText : m_defaultText, m_emptyActionText, m_emptyAction);
    }
    // The button is a widget of the state: the state takes the mouse while it has one (the rest goes on to the viewport)
    const bool transparent = !m_parts.HasButton();
    if(testAttribute(Qt::WA_TransparentForMouseEvents) != transparent) {
        setAttribute(Qt::WA_TransparentForMouseEvents, transparent);
    }
    fitViewport();
}

WidgetsEmptyState::WidgetsEmptyState(QWidget* parent)
    : Super(parent)
    , m_parts(this)
{
    Q_ASSERT(parent != nullptr);
    setObjectName(QStringLiteral("WidgetsEmptyState"));
    setFocusPolicy(Qt::NoFocus);
    parent->installEventFilter(this);
    fit();
}

void WidgetsEmptyState::SetContent(const WidgetsEmptyStateContent& content)
{
    m_parts.SetContent(content);
    fit();
}

void WidgetsEmptyState::SetText(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action)
{
    m_parts.SetText(text, actionText, action);
    fit();
}

void WidgetsEmptyState::fit()
{
    QWidget* parent = parentWidget();
    if(parent == nullptr) {
        return;
    }
    if(geometry() != parent->rect()) {
        setGeometry(parent->rect());
    }
    m_parts.Fit(height());
}

bool WidgetsEmptyState::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == parentWidget()) {
        if(event->type() == QEvent::Resize) {
            fit();
        }
    } else if(watched == m_parts.Action()) {
        if(event->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton
           && m_parts.HasAction() && m_parts.Action()->rect().contains(static_cast<QMouseEvent*>(event)->pos())) {
            m_parts.RunAction();
            return true;
        }
    } else if(watched == m_parts.Text()) {
        if((event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) && m_parts.HasAction() && !m_actionUpdateQueued) {
            m_actionUpdateQueued = true;
            QMetaObject::invokeMethod(this, [this]{
                m_actionUpdateQueued = false;
                m_parts.UpdateActionText();
            }, Qt::QueuedConnection);
        }
    } else if(watched == m_parts.EnabledFrom() && (event->type() == QEvent::EnabledChange || event->type() == QEvent::DynamicPropertyChange)) {
        m_parts.UpdateButtonEnabled();
    }
    return Super::eventFilter(watched, event);
}

void WidgetsEmptyState::showEvent(QShowEvent* event)
{
    fit();
    raise(); // other children of the parent could have been raised after the state was created
    Super::showEvent(event);
}
