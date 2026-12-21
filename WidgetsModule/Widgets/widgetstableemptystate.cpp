#include "widgetstableemptystate.h"

#include <QAbstractItemView>
#include <QTableView>
#include <QBoxLayout>
#include <QEvent>
#include <QLabel>
#include <QApplication>
#include <QMouseEvent>

#include <WidgetsModule/internal.hpp>

namespace {
const qint32 ImageSize = 96; // the web skeleton picture (max-height 96)
const qint32 CompactImageSize = 48; // a short table (EOU Casing Program, a drawer open): the same picture, smaller (SD3-09)
const qint32 Spacing = 8;    // the web picture - text gap and the body padding (spacer * 2)
const char* SuppressedProperty = "w_tableEmptyStateSuppressed";
const char* HideAppendRowProperty = "w_tableEmptyStateHidesAppendRow";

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

void WidgetsTableEmptyState::Attach(QAbstractItemView* view, const FTranslationHandler& text)
{
    Q_ASSERT(view != nullptr);
    if(view->viewport()->findChild<QFrame*>(QStringLiteral("TableEmptyState"), Qt::FindDirectChildrenOnly) != nullptr) {
        return;
    }
    new WidgetsTableEmptyState(view, text);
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

void WidgetsTableEmptyState::SetMessage(QAbstractItemView* view, const FTranslationHandler& text, const FTranslationHandler& actionText,
                                        const FAction& action)
{
    Q_ASSERT(view != nullptr);
    auto* frame = view->viewport()->findChild<QFrame*>(QStringLiteral("TableEmptyState"), Qt::FindDirectChildrenOnly);
    if(frame != nullptr) {
        static_cast<WidgetsTableEmptyState*>(frame)->setMessage(text, actionText, action);
    }
}

void WidgetsTableEmptyState::SetEmptyText(QAbstractItemView* view, const FTranslationHandler& text, const FTranslationHandler& actionText,
                                          const FAction& action)
{
    Q_ASSERT(view != nullptr);
    auto* frame = view->viewport()->findChild<QFrame*>(QStringLiteral("TableEmptyState"), Qt::FindDirectChildrenOnly);
    if(frame != nullptr) {
        static_cast<WidgetsTableEmptyState*>(frame)->setEmptyText(text, actionText, action);
    }
}

bool WidgetsTableEmptyState::EditAppendRow(QAbstractItemView* view)
{
    Q_ASSERT(view != nullptr);
    QAbstractItemModel* model = view->model();
    if(model == nullptr) {
        return false;
    }
    auto* frame = view->viewport()->findChild<QFrame*>(QStringLiteral("TableEmptyState"), Qt::FindDirectChildrenOnly);
    if(frame != nullptr) {
        auto* state = static_cast<WidgetsTableEmptyState*>(frame);
        // An empty list hides its append row: shown and edited as by a double-click on the empty list
        if(state->m_wantAppendRowHidden && !state->m_hasMessage && !state->m_model.isNull() && state->appendRowInputColumns() > 0) {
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
    auto* frame = view->viewport()->findChild<QFrame*>(QStringLiteral("TableEmptyState"), Qt::FindDirectChildrenOnly);
    if(frame != nullptr) {
        static_cast<WidgetsTableEmptyState*>(frame)->updateState();
    }
}

WidgetsTableEmptyState::WidgetsTableEmptyState(QAbstractItemView* view, const FTranslationHandler& text)
    : Super(view->viewport())
    , m_view(view)
    , m_image(new QLabel())
    , m_text(new QLabel())
    , m_action(new QLabel())
    , m_defaultText(text != nullptr ? text : TR(QObject::tr("No data available")))
{
    setObjectName(QStringLiteral("TableEmptyState"));
    setAttribute(Qt::WA_TransparentForMouseEvents); // the clicks and the context menu go to the view
    setFocusPolicy(Qt::NoFocus);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(Spacing, Spacing, Spacing, Spacing);
    layout->setSpacing(Spacing);
    layout->addStretch(1);
    m_image->setObjectName(QStringLiteral("TableEmptyStateImage")); // the picture: style/widgets.qss (image)
    m_image->setFixedSize(ImageSize, ImageSize);
    layout->addWidget(m_image, 0, Qt::AlignHCenter);
    m_text->setObjectName(QStringLiteral("TableEmptyStateText"));
    m_text->setAlignment(Qt::AlignCenter);
    m_text->setWordWrap(true);
    WidgetLabelWrapper(m_text).SetText(m_defaultText);
    // The full width of the state, the text centered: a long message wraps instead of being cut (SD3-05: "No boundaries are")
    layout->addWidget(m_text);
    // The action of the view's message (SetMessage): a link under the text. The state is transparent for the mouse: the click
    // on it is taken from the viewport (eventFilter).
    m_action->setObjectName(QStringLiteral("TableEmptyStateAction"));
    m_action->setAlignment(Qt::AlignCenter);
    m_action->setVisible(false);
    m_action->setWordWrap(true);
    m_action->setTextFormat(Qt::RichText); // actionHtml: a link inside a sentence
    layout->addWidget(m_action);
    layout->addStretch(1);

    m_text->installEventFilter(this); // a theme change: the action line follows the text color (updateActionText)
    view->viewport()->installEventFilter(this);
    view->installEventFilter(this); // its notifier frames (ChildPolished)
    fitViewport();
    setModel(view->model());
}

void WidgetsTableEmptyState::fitViewport()
{
    setGeometry(m_view->viewport()->rect());
    const qint32 actionHeight = m_action->isVisibleTo(this) ? m_action->sizeHint().height() + Spacing : 0;
    const qint32 textHeight = m_text->sizeHint().height() + actionHeight;
    qint32 imageSize = 0;
    if(height() >= ImageSize + textHeight + 4 * Spacing) {
        imageSize = ImageSize;
    } else if(height() >= CompactImageSize + textHeight + 3 * Spacing) {
        imageSize = CompactImageSize; // the QSS image scales to the label
    }
    if(imageSize > 0 && m_image->width() != imageSize) {
        m_image->setFixedSize(imageSize, imageSize);
    }
    m_image->setVisible(imageSize > 0);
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
    if(watched == m_text) {
        if((event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) && m_actionText != nullptr && !m_actionUpdateQueued) {
            m_actionUpdateQueued = true;
            QMetaObject::invokeMethod(this, [this]{
                m_actionUpdateQueued = false;
                updateActionText();
            }, Qt::QueuedConnection);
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
            if(isVisible() && m_wantAppendRowHidden && !m_hasMessage && !m_model.isNull() && appendRowInputColumns() > 0) {
                revealAppendRow(static_cast<QMouseEvent*>(event)->pos());
                return true;
            }
            break;
        case QEvent::MouseButtonRelease:
            if(isVisible() && m_actionHandler != nullptr && m_action->isVisible()
               && m_action->geometry().contains(mapFrom(m_view->viewport(), static_cast<QMouseEvent*>(event)->pos()))) {
                auto handler = m_actionHandler; // the handler may change the message
                handler();
                return true;
            }
            break;
        case QEvent::MouseMove:
            if(isVisible() && m_actionHandler != nullptr && m_action->isVisible()) {
                const bool overAction = m_action->geometry().contains(mapFrom(m_view->viewport(), static_cast<QMouseEvent*>(event)->pos()));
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
    // Records came (or the row is wanted): the append row - the last one (or the first one of a reversed sort) - is shown again
    for(const qint32 row : { rows - 1, 0 }) {
        if(row >= 0 && m_model->index(row, 0, root).data(LastEditRowRole).toBool() && table->isRowHidden(row)) {
            table->setRowHidden(row, false);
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
        const bool inputGrid = appendRowOnly && !m_view->property(HideAppendRowProperty).toBool() && appendRowInputColumns() >= 2;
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
    setVisible(empty);
    if(empty) {
        raise();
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
    m_messageText = text;
    m_messageActionText = actionText;
    m_messageAction = action;
    applyText();
    updateState();
}

void WidgetsTableEmptyState::setEmptyText(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action)
{
    m_emptyText = text;
    m_emptyActionText = text != nullptr ? actionText : nullptr;
    m_emptyAction = text != nullptr ? action : nullptr;
    applyText();
    updateState();
}

void WidgetsTableEmptyState::applyText()
{
    // The message of the view (SetMessage) wins over the text of the empty view (SetEmptyText), that one over the default
    const FTranslationHandler& text = m_hasMessage ? m_messageText : (m_emptyText != nullptr ? m_emptyText : m_defaultText);
    const FTranslationHandler& actionText = m_hasMessage ? m_messageActionText : m_emptyActionText;
    const FAction& action = m_hasMessage ? m_messageAction : m_emptyAction;
    WidgetLabelWrapper(m_text).SetText(text);
    const bool hasAction = actionText != nullptr && action != nullptr;
    m_actionHandler = hasAction ? action : nullptr;
    m_actionText = hasAction ? actionText : nullptr;
    updateActionText();
    m_action->setVisible(hasAction);
    fitViewport();
}

void WidgetsTableEmptyState::updateActionText()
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

WidgetsEmptyState::WidgetsEmptyState(QWidget* parent)
    : Super(parent)
    , m_image(new QLabel())
    , m_text(new QLabel())
    , m_action(new QLabel())
{
    Q_ASSERT(parent != nullptr);
    setObjectName(QStringLiteral("WidgetsEmptyState"));
    setFocusPolicy(Qt::NoFocus);

    // The parts of WidgetsTableEmptyState (the same objectNames: the picture and the colors of style/widgets.qss)
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(Spacing, Spacing, Spacing, Spacing);
    layout->setSpacing(Spacing);
    layout->addStretch(1);
    m_image->setObjectName(QStringLiteral("TableEmptyStateImage"));
    m_image->setFixedSize(ImageSize, ImageSize);
    layout->addWidget(m_image, 0, Qt::AlignHCenter);
    m_text->setObjectName(QStringLiteral("TableEmptyStateText"));
    m_text->setAlignment(Qt::AlignCenter);
    m_text->setWordWrap(true);
    layout->addWidget(m_text);
    m_action->setObjectName(QStringLiteral("TableEmptyStateAction"));
    m_action->setAlignment(Qt::AlignCenter);
    m_action->setWordWrap(true);
    m_action->setTextFormat(Qt::RichText);
    m_action->setCursor(Qt::PointingHandCursor);
    m_action->setVisible(false);
    layout->addWidget(m_action);
    layout->addStretch(1);

    m_action->installEventFilter(this);
    m_text->installEventFilter(this);
    parent->installEventFilter(this);
    fit();
}

void WidgetsEmptyState::SetText(const FTranslationHandler& text, const FTranslationHandler& actionText, const FAction& action)
{
    WidgetLabelWrapper(m_text).SetText(text);
    const bool hasAction = actionText != nullptr && action != nullptr;
    m_actionHandler = hasAction ? action : nullptr;
    m_actionText = hasAction ? actionText : nullptr;
    updateActionText();
    m_action->setVisible(hasAction);
    fit();
}

void WidgetsEmptyState::updateActionText()
{
    if(m_actionText == nullptr) {
        return;
    }
    const FTranslationHandler actionText = m_actionText;
    const QLabel* textLabel = m_text;
    WidgetLabelWrapper(m_action).SetText([actionText, textLabel]{
        return actionHtml(actionText(), textLabel);
    });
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
    // The picture as in WidgetsTableEmptyState::fitViewport: full, smaller or none in a low area
    const qint32 actionHeight = m_action->isVisibleTo(this) ? m_action->sizeHint().height() + Spacing : 0;
    const qint32 textHeight = m_text->sizeHint().height() + actionHeight;
    qint32 imageSize = 0;
    if(height() >= ImageSize + textHeight + 4 * Spacing) {
        imageSize = ImageSize;
    } else if(height() >= CompactImageSize + textHeight + 3 * Spacing) {
        imageSize = CompactImageSize;
    }
    if(imageSize > 0 && m_image->width() != imageSize) {
        m_image->setFixedSize(imageSize, imageSize);
    }
    m_image->setVisible(imageSize > 0);
}

bool WidgetsEmptyState::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == parentWidget()) {
        if(event->type() == QEvent::Resize) {
            fit();
        }
    } else if(watched == m_action) {
        if(event->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton
           && m_actionHandler != nullptr && m_action->rect().contains(static_cast<QMouseEvent*>(event)->pos())) {
            auto handler = m_actionHandler; // the handler may change the text
            handler();
            return true;
        }
    } else if(watched == m_text) {
        if((event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) && m_actionText != nullptr && !m_actionUpdateQueued) {
            m_actionUpdateQueued = true;
            QMetaObject::invokeMethod(this, [this]{
                m_actionUpdateQueued = false;
                updateActionText();
            }, Qt::QueuedConnection);
        }
    }
    return Super::eventFilter(watched, event);
}

void WidgetsEmptyState::showEvent(QShowEvent* event)
{
    fit();
    raise(); // other children of the parent could have been raised after the state was created
    Super::showEvent(event);
}
