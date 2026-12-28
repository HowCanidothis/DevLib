#include "widgetsabstractviewrowattachment.h"

#include <QTableView>
#include <QAction>
#include <QCursor>
#include <QLayout>
#include <QScrollBar>
#include <QTimer>
#include <QHeaderView>
#include <QPainter>
#include <QPaintEvent>
#include <QPixmap>
#include <QSet>
#include <algorithm>

#include "WidgetsModule/Attachments/widgetsactivetableattachment.h"
#include "WidgetsModule/Managers/widgetsdialogsmanager.h"
#include "WidgetsModule/Utils/widgetstyleutils.h"
#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Actions/widgetsglobaltableactionsscope.h"
#include "WidgetsModule/Managers/widgetsthememanager.h"
#include "WidgetsModule/TableViews/widgetstableviewbase.h"

// "Table actions: Always" (Appearance; Cloud ag-grid-overrides.scss: the ActionsCell buttons without ai-table-actions-hover):
// the row pane on every row of a table. One pane widget serves all the rows, so the other rows get its picture, rendered for
// each row (a row may show other buttons) and kept until the model or the pane children change; the row under the mouse gets
// the pane itself over the picture. Lies over the viewport below its children, transparent for the mouse: a click lands on
// the row, and the hover brings the real pane under the cursor first. The pictures are never rendered in paintEvent (CR-04):
// a paint notes the rows without one and a deferred pass renders them. They are rendered from a copy of the pane made by the
// same creator and never shown (R1-59, ghostPixmap): the pane over its row, its CurrentIndex and their listeners stay as they are.
class WidgetsAbstractViewRowAttachmentGhosts : public QWidget
{
    using Super = QWidget;
public:
    WidgetsAbstractViewRowAttachmentGhosts(WidgetsAbstractViewRowAttachment* attachment, QTableView* view)
        : Super(view->viewport())
        , m_attachment(attachment)
        , m_view(view)
    {
        setObjectName(QStringLiteral("WidgetsTVRAGhosts"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        setGeometry(view->viewport()->rect());
        lower();
        view->viewport()->installEventFilter(this); // removed with this widget
        WidgetsThemeManager::GetInstance().TableActions.OnChanged.Connect(CDL, [this]{
            updateVisibility();
        }).MakeSafe(m_connections);
        // The pictures carry the colors of the style: a new theme draws them anew
        WidgetsThemeManager::GetInstance().OnApplied.Connect(CDL, [this]{
            Invalidate();
        }).MakeSafe(m_connections);
        updateVisibility();
    }

    void Invalidate()
    {
        if(m_rendering) {
            return; // a CurrentIndex listener changed the model while the pictures were rendered: no render loop
        }
        m_cache.clear();
        m_pending.clear();
        if(isVisible()) {
            update();
        }
    }

    // The pictures of the rows first..last only (dataChanged): the other rows keep theirs
    void InvalidateRows(qint32 first, qint32 last)
    {
        if(m_rendering) {
            return;
        }
        for(qint32 row = first; row <= last; ++row) {
            m_cache.remove(row);
        }
        if(isVisible()) {
            update();
        }
    }

    // A model set later (Attach before setModel): the cache follows its changes too
    void WatchModel(QAbstractItemModel* model)
    {
        // CR3-02: the pictures follow the padlock (the table handlers' IsReadOnly) too
        if(!m_readOnlyWatched) {
            const auto handlers = m_view->property("a_tableActionsHandlers").value<WidgetsGlobalTableActionsScopeHandlersPtr>();
            if(handlers != nullptr) {
                m_readOnlyWatched = true;
                handlers->IsReadOnly.OnChanged.Connect(CDL, [this]{ Invalidate(); }).MakeSafe(m_connections);
            }
        }
        m_modelConnections.Clear();
        if(model == nullptr) {
            return;
        }
        auto invalidate = [this]{ Invalidate(); };
        m_modelConnections.connect(model, &QAbstractItemModel::modelReset, invalidate);
        m_modelConnections.connect(model, &QAbstractItemModel::layoutChanged, invalidate);
        m_modelConnections.connect(model, &QAbstractItemModel::rowsInserted, invalidate);
        m_modelConnections.connect(model, &QAbstractItemModel::rowsRemoved, invalidate);
        m_modelConnections.connect(model, &QAbstractItemModel::rowsMoved, invalidate);
        m_modelConnections.connect(model, &QAbstractItemModel::dataChanged, [this](const QModelIndex& topLeft, const QModelIndex& bottomRight){
            if(!topLeft.isValid() || !bottomRight.isValid() || topLeft.parent() != m_view->rootIndex()) {
                Invalidate();
                return;
            }
            InvalidateRows(topLeft.row(), bottomRight.row());
        });
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if(watched == m_view->viewport() && event->type() == QEvent::Resize) {
            setGeometry(m_view->viewport()->rect());
        }
        return Super::eventFilter(watched, event);
    }

    void moveEvent(QMoveEvent* event) override
    {
        Super::moveEvent(event);
        // Scrolling moves the children of the viewport with its pixels: the pictures stay over the whole viewport
        if(pos() != QPoint()) {
            move(0, 0);
        }
    }

    void paintEvent(QPaintEvent* event) override
    {
        auto* model = m_view->model();
        if(model == nullptr) {
            return;
        }
        if(model != m_model) {
            m_model = model;
            m_cache.clear();
            m_pending.clear();
            WatchModel(model);
        }
        const QHeaderView* rows = m_view->verticalHeader();
        qint32 first = rows->visualIndexAt(event->rect().top());
        qint32 last = rows->visualIndexAt(event->rect().bottom());
        if(first < 0) {
            first = 0;
        }
        if(last < 0) {
            last = rows->count() - 1;
        }
        QPainter painter(this);
        for(qint32 visual = first; visual <= last; ++visual) {
            const qint32 row = rows->logicalIndex(visual);
            if(rows->isSectionHidden(row) || m_attachment->isShownOnRow(m_view, row)) {
                continue;
            }
            const QModelIndex index = model->index(row, 0, m_view->rootIndex());
            if(!index.isValid() || index.data(LastEditRowRole).toBool()) {
                continue;
            }
            auto foundIt = m_cache.constFind(row);
            if(foundIt == m_cache.constEnd()) {
                m_pending.insert(row); // rendered after this paint
                continue;
            }
            const QPixmap& picture = foundIt.value();
            if(picture.isNull()) {
                continue;
            }
            const QSize size = picture.size() / picture.devicePixelRatioF();
            const QRect rowRect(0, m_view->rowViewportPosition(row), width(), m_view->rowHeight(row));
            painter.drawPixmap(m_attachment->panePos(m_view, rowRect, size), picture);
        }
        if(!m_pending.isEmpty()) {
            scheduleRender();
        }
    }

private:
    void scheduleRender()
    {
        if(m_renderQueued) {
            return;
        }
        m_renderQueued = true;
        QTimer::singleShot(0, this, [this]{
            m_renderQueued = false;
            renderPending();
        });
    }

    // The pictures of the rows noted by paintEvent, outside the paint; then one repaint draws them
    void renderPending()
    {
        const QSet<qint32> rows = m_pending;
        m_pending.clear();
        auto* model = m_view->model();
        if(model == nullptr || model != m_model || !isVisible()) {
            return;
        }
        m_rendering = true;
        for(const qint32 row : rows) {
            if(m_cache.contains(row)) {
                continue;
            }
            const QModelIndex index = model->index(row, 0, m_view->rootIndex());
            if(index.isValid()) {
                m_cache.insert(row, m_attachment->ghostPixmap(index, m_view));
            }
        }
        m_rendering = false;
        update();
    }

    void updateVisibility()
    {
        const bool always = WidgetsThemeManager::GetInstance().TableActions == WidgetsControlsVisibility::Always;
        m_cache.clear();
        m_pending.clear();
        setVisible(always);
        lower(); // below the pane and the editors, over the cells
    }

    WidgetsAbstractViewRowAttachment* m_attachment;
    QTableView* m_view;
    QAbstractItemModel* m_model = nullptr;
    QHash<qint32, QPixmap> m_cache; // by row; null - no visible children on the row
    QSet<qint32> m_pending;         // rows painted without a picture: rendered by renderPending
    bool m_renderQueued = false;
    bool m_readOnlyWatched = false;
    bool m_rendering = false;       // renderPending is running: model changes from CurrentIndex listeners are ignored
    QtLambdaConnections m_modelConnections;
    DispatcherConnectionsSafe m_connections;
};

void WidgetsAbstractViewRowAttachment::ConnectButton(const Latin1Name& action, const WidgetPushButtonWrapper& button, const FTranslationHandler& dialogText, const WidgetsDialogsManagerButtonStruct& confirmButton)
{
    // A button that changes the table (Delete, Clone...) is not offered on a read-only table (UT2-10: a locked form showed Delete)
    button.GetWidget()->setProperty("w_rowEditAction", WidgetsGlobalTableActionsScope::IsEditAction(action));
    button.SetOnClicked([this, action, dialogText, confirmButton]{
        if(SelectCurrentRow()) {
            auto* targetAction = WidgetsGlobalTableActionsScope::GetInstance().FindAction(action);
            if(!targetAction->isVisible() || !targetAction->isEnabled()) {
                return;
            }
            if(dialogText != nullptr) {
                if(!WidgetsDialogsManager::GetInstance().ShowTempDialog(DescCustomDialogParams().SetTitle(dialogText)
                                                                        .AddButton(WidgetsDialogsManagerDefaultButtons::CancelButton())
                                                                        .AddButton(confirmButton))) {
                    return;
                }
            }
            targetAction->trigger();
        }
    });
}

// The template of the pictures is created first (the argument is evaluated before the delegated constructor): a creator that
// keeps its widgets in captured variables (WidgetsProjectsTreeView, WPSCTemplateControls: the delegate takes the buttons for
// ChildRect) ends with the widgets of the live pane. The creator is still called only inside this constructor.
WidgetsAbstractViewRowAttachment::WidgetsAbstractViewRowAttachment(const std::function<QWidget* (WidgetsAbstractViewRowAttachment*)>& widgetCreator, Side side)
    : WidgetsAbstractViewRowAttachment(widgetCreator, side, new WidgetsAbstractViewRowAttachment(widgetCreator, side, nullptr))
{
}

WidgetsAbstractViewRowAttachment::WidgetsAbstractViewRowAttachment(const std::function<QWidget* (WidgetsAbstractViewRowAttachment*)>& widgetCreator, Side side, WidgetsAbstractViewRowAttachment* ghostTemplate)
    : m_target(nullptr)
    , m_side(side)
    , m_laidOut(false)
    , m_renderingGhost(false)
    , m_ghostTemplate(ghostTemplate)
    , m_alive(::make_shared<bool>(true))
{
    m_pane = widgetCreator(this);
    Q_ASSERT(m_pane->parent() == nullptr);
    if(m_pane->objectName().isEmpty()) {
        m_pane->setObjectName("WidgetsTVRAWidget");
    }
    m_pane->setAttribute(Qt::WA_StyledBackground); // a plain QWidget pane paints its QSS background (widgets.qss) only with it
    StyleUtils::InstallSizeAdjuster(m_pane);
    // A child shown or hidden by its own rule (read-only, conflict state): the pictures of "Table actions: Always" are stale
    auto alive = m_alive;
    for(auto* child : m_pane->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        WidgetWrapper(child).AddEventFilter([this, alive](QObject*, QEvent* event){
            // Not the switch of the pane to another row (CR2-03: hovering rows with other buttons cleared every picture)
            if(*alive && !m_renderingGhost && !m_switchingRow && (event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent)) {
                invalidateGhosts();
            }
            return false;
        });
    }
    // The pane may get its final size after it is placed (the style sheet polish, the deferred size adjuster): placed again,
    // otherwise it stays centered by the former height (the row buttons of the Data Browser root row were 4px above the text).
    WidgetWrapper(m_pane).AddEventFilter([this, alive](QObject*, QEvent* event){
        if(!*alive || m_renderingGhost || event->type() != QEvent::Resize) {
            return false;
        }
        updateReservedWidth();
        if(m_pane->parentWidget() == nullptr) {
            return false;
        }
        // Over the viewport of the target view (the view is taken from the parent: m_target is only compared)
        auto* view = qobject_cast<QAbstractItemView*>(m_pane->parentWidget()->parentWidget());
        const QModelIndex index = CurrentIndex.Native();
        if(view != nullptr && view == m_target && m_pane->parentWidget() == view->viewport() && index.isValid()) {
            m_pane->move(panePos(view, view->visualRect(index), m_pane->size()));
        }
        return false;
    });
    // "Table actions" On hover / Always: the strip reserved for the pane follows the mode (user decision 19.12, UT4-07)
    WidgetsThemeManager::GetInstance().TableActions.OnChanged.Connect(CDL, [this, alive]{
        if(*alive) {
            OnSideChanged();
            if(m_laidOut) {
                m_pane->adjustSize(); // without the arrow or with it again
            }
            updateReservedWidth();
        }
    });
}

WidgetsAbstractViewRowAttachment::~WidgetsAbstractViewRowAttachment()
{
    *m_alive = false;
    for(const auto& ghosts : m_ghosts) {
        delete ghosts.data(); // they paint this attachment's pane
    }
    delete m_ghostTemplate; // never over a view: its pane has no parent and goes with it
    // A pane over a viewport is deleted with it; a hidden pane has no parent.
    if(m_pane->parent() == nullptr) {
        delete m_pane;
    }
}

void WidgetsAbstractViewRowAttachment::Attach(QAbstractItemView* v)
{
    v->setFocusProxy(v);
    v->setMouseTracking(true);
    m_ghosts.erase(std::remove_if(m_ghosts.begin(), m_ghosts.end(), [](const QPointer<QWidget>& ghosts){ return ghosts.isNull(); }), m_ghosts.end());
    m_views.erase(std::remove_if(m_views.begin(), m_views.end(), [](const QPointer<QAbstractItemView>& view){ return view.isNull(); }), m_views.end());
    if(auto* table = qobject_cast<QTableView*>(v)) {
        m_ghosts.append(new WidgetsAbstractViewRowAttachmentGhosts(this, table));
        if(m_side == Side::Right) {
            m_views.append(table); // the cells keep their content beside the pane (updateReservedWidth)
        }
    }
    v->connect(v->viewport(), &QTableView::destroyed, [this,v]{
        if(m_pane->parent() == v->viewport()) {
            v->setTabKeyNavigation(false);
            m_pane->setParent(nullptr);
            v->setTabKeyNavigation(true);
        }
    });
    v->connect(v, &QTableView::entered, [this, v](const QModelIndex& index) {
        showOn(v, index);
    });
    v->connect(v, &QTableView::viewportEntered, [this, v] {
        hidePane(v);
    });
    // Mouse out of the table: the pane must not stay on the last hovered row.
    WidgetWrapper(v->viewport()).AddEventFilter([this, v](QObject*, QEvent* event){
        if(event->type() == QEvent::Leave && m_target == v) {
            hidePane(v);
        }
        return false;
    });
    // Children positions for ChildRect before the first hover. The layout of a never shown pane does not place its children
    // (they stay at 0,0): a show off screen (the hidden pane has no parent: it is a window). Deferred after Attach, not
    // in paint: a window shown while a menu with the view is open closes the menu.
    QTimer::singleShot(0, v, [this, v] {
        if(m_laidOut || m_pane->parent() != nullptr || m_pane->isVisible()) {
            return; // a shown pane is laid out by showOn
        }
        m_pane->setAttribute(Qt::WA_DontShowOnScreen, true);
        m_pane->setAttribute(Qt::WA_ShowWithoutActivating, true);
        m_pane->show();
        m_pane->adjustSize();
        m_pane->hide();
        m_pane->setAttribute(Qt::WA_DontShowOnScreen, false);
        m_laidOut = true;
        updateReservedWidth();
        v->viewport()->update();
    });
    // A pane laid out before (shared by several tables): this table gets its reserved width too
    QTimer::singleShot(0, v, [this] {
        updateReservedWidth();
    });
    // Rows move under a still mouse while scrolling: the pane follows the row under the cursor.
    v->connect(v->verticalScrollBar(), &QScrollBar::valueChanged, v, [this, v] {
        if(m_target == v) {
            refresh(v);
        }
    });
    // Rows change under a still mouse (e.g. a click on a pane button reorders the list): placed again after the view lays the rows out.
    auto* model = v->model();
    if(model != nullptr) {
        auto refreshLater = [this, v] {
            QTimer::singleShot(0, v, [this, v] {
                refresh(v);
            });
        };
        v->connect(model, &QAbstractItemModel::modelReset, v, refreshLater);
        v->connect(model, &QAbstractItemModel::layoutChanged, v, refreshLater);
        v->connect(model, &QAbstractItemModel::rowsInserted, v, refreshLater);
        v->connect(model, &QAbstractItemModel::rowsRemoved, v, refreshLater);
    }
}

void WidgetsAbstractViewRowAttachment::refresh(QAbstractItemView* v)
{
    // underMouse: the view may be not placed yet (a popup being shown), then the cursor position maps to a wrong row.
    const bool hovered = v->viewport()->underMouse() || (m_pane->isVisible() && m_pane->underMouse());
    const QPoint pos = v->viewport()->mapFromGlobal(QCursor::pos());
    if(!v->isVisible() || !hovered || !v->viewport()->rect().contains(pos)) {
        if(m_target == v) {
            hidePane(v);
        }
        return;
    }
    showOn(v, v->indexAt(pos));
}

void WidgetsAbstractViewRowAttachment::showOn(QAbstractItemView* v, const QModelIndex& index)
{
    if(!index.isValid() || index.data(LastEditRowRole).toBool()) {
        hidePane(v);
        return;
    }
    m_switchingRow = true;
    restoreEditButtons();
    CurrentIndex = index; // children update their visibility for the row (the pictures of the rows stay valid)
    hideEditButtons(v);
    m_switchingRow = false;
    if(!hasActionsFor(v)) {
        v->setTabKeyNavigation(false);
        m_pane->hide();
        m_pane->setParent(nullptr);
        v->setTabKeyNavigation(true);
        m_target = v; // still follows the row on scrolling
        return;
    }
    m_pane->setParent(v->viewport());
    // Qt marks a window created with an empty size (the pane without visible children, the show off screen in Attach) and never
    // clears the mark once it is a child: move() and show() then do not repaint, copies of the buttons stay on the passed rows
    m_pane->setAttribute(Qt::WA_OutsideWSRange, false);
    m_pane->show();
    // The pane may already be visible (e.g. moving from a folder row to a leaf row), then show() is a no-op
    // and the size adjuster resizes the pane only later (deferred). Bring the size up to date now,
    // otherwise the position below is computed from the stale size.
    m_pane->adjustSize();
    m_laidOut = true;
    m_pane->move(panePos(v, v->visualRect(index), m_pane->size()));
    m_target = v;
}

void WidgetsAbstractViewRowAttachment::hidePane(QAbstractItemView* v)
{
    v->setTabKeyNavigation(false);
    m_pane->hide();
    m_pane->setParent(nullptr);
    v->setTabKeyNavigation(true);
    m_switchingRow = true;
    restoreEditButtons();
    CurrentIndex = QModelIndex();
    m_switchingRow = false;
    m_target = nullptr;
}

WidgetsAbstractViewRowAttachment::Side WidgetsAbstractViewRowAttachment::CurrentSide() const
{
    if(!m_moved || WidgetsThemeManager::GetInstance().TableActions == WidgetsControlsVisibility::Always) {
        return m_side;
    }
    return m_side == Side::Right ? Side::Left : Side::Right;
}

void WidgetsAbstractViewRowAttachment::MoveToOtherSide()
{
    m_moved = !m_moved;
    OnSideChanged(); // the pane swaps its arrow
    const QModelIndex index = CurrentIndex.Native();
    if(m_target != nullptr && m_pane->parentWidget() == m_target->viewport() && index.isValid()) {
        m_pane->adjustSize();
        m_pane->move(panePos(m_target, m_target->visualRect(index), m_pane->size()));
    }
}

bool WidgetsAbstractViewRowAttachment::hasVisibleChild() const
{
    for(auto* child : m_pane->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        if(!child->isHidden() && !child->property(ToolProperty).toBool()) {
            return true;
        }
    }
    return false;
}

void WidgetsAbstractViewRowAttachment::hideEditButtons(const QAbstractItemView* v)
{
    // CR3-02: per row, a read-only table (a locked form) hides the buttons that change it (Delete, Clone) also in a pane with
    // Open / Edit; put back by restoreEditButtons before the pane takes another row
    restoreEditButtons();
    if(!WidgetsGlobalTableActionsScope::IsTableReadOnly(qobject_cast<const QTableView*>(v))) {
        return;
    }
    for(auto* child : m_pane->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        if(child->property("w_rowEditAction").toBool() && !child->isHidden()) {
            child->hide();
            m_readOnlyHidden.append(child);
        }
    }
}

void WidgetsAbstractViewRowAttachment::restoreEditButtons()
{
    for(const auto& child : m_readOnlyHidden) {
        if(!child.isNull()) {
            child->show();
        }
    }
    m_readOnlyHidden.clear();
}

bool WidgetsAbstractViewRowAttachment::hasActionsFor(const QAbstractItemView* v) const
{
    // A read-only table (a locked form): its buttons that change the table do not count, a pane of only those is not shown
    const bool readOnly = WidgetsGlobalTableActionsScope::IsTableReadOnly(qobject_cast<const QTableView*>(v));
    for(auto* child : m_pane->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        if(!child->isHidden() && !child->property(ToolProperty).toBool() && !(readOnly && child->property("w_rowEditAction").toBool())) {
            return true;
        }
    }
    return false;
}

bool WidgetsAbstractViewRowAttachment::isShownOnRow(const QAbstractItemView* v, qint32 row) const
{
    return m_pane->isVisible() && m_pane->parent() == v->viewport() && CurrentIndex.Native().row() == row;
}

void WidgetsAbstractViewRowAttachment::updateReservedWidth()
{
    if(!m_laidOut) {
        return; // the size of a pane never laid out is not its size yet
    }
    // The strip at the right edge is reserved only in "Table actions: Always" (user decision 19.12, UT4-07: in On hover the
    // empty strip made titles wrap beside visible free width). On hover no strip: the pane overlays the last column's values
    // while a row is hovered, except a last column that is a control (a check box): the column layout then leaves the strip
    // too (SetRowPaneHover, WPS-3709 C1: the pane covered the "Default" check box of Survey Tools, it could not be clicked).
    // Only a table whose rows really show the pane reserves it (a read-only table with edit buttons only shows none). The
    // widest pane seen is kept (rows may show fewer buttons): the cells do not move from row to row.
    const bool always = WidgetsThemeManager::GetInstance().TableActions == WidgetsControlsVisibility::Always;
    for(const auto& view : m_views) {
        if(view.isNull()) {
            continue;
        }
        const bool hasActions = hasActionsFor(view.data());
        const qint32 paneWidth = edgeMargin(view) + m_pane->width();
        const qint32 current = view->property("rowPaneReservedWidth").toInt();
        const qint32 reserved = always && hasActions ? qMax(current, paneWidth) : 0;
        if(reserved != current) {
            view->setProperty("rowPaneReservedWidth", reserved); // read by QStyledItemDelegateBase::paint (a safety net)
            view->viewport()->update();
        }
        // The column layout leaves the pane its strip at the right (B_columns.md 2.5: the values never go under the pane;
        // a scrolled table widens its last column by it); a change of the mode lays the columns out again. Both setters
        // return at once on the same value.
        if(auto* table = qobject_cast<WidgetsTableViewBase*>(view.data())) {
            table->SetRowPaneReserve(reserved);
            table->SetRowPaneHover(!always && hasActions ? qMax(table->GetRowPaneHover(), paneWidth) : 0);
        }
    }
}

void WidgetsAbstractViewRowAttachment::invalidateGhosts()
{
    for(const auto& ghosts : m_ghosts) {
        if(!ghosts.isNull()) {
            static_cast<WidgetsAbstractViewRowAttachmentGhosts*>(ghosts.data())->Invalidate();
        }
    }
}

QPixmap WidgetsAbstractViewRowAttachment::ghostPixmap(const QModelIndex& index, const QAbstractItemView* view)
{
    // The children take their visibility for the row from CurrentIndex: it is set on the template (the same creator, its own
    // CurrentIndex), so the live pane keeps its row, children and geometry and the listeners of CurrentIndex do not see the
    // rows being drawn (R1-59). Called outside paint events only (WidgetsAbstractViewRowAttachmentGhosts::renderPending):
    // the listeners of the template's children may still change the model.
    auto* source = m_ghostTemplate;
    if(source == nullptr) {
        return QPixmap();
    }
    QWidget* pane = source->m_pane;
    if(!source->m_laidOut) {
        // A never shown pane keeps its children hidden until it is shown (a child without its own visibility rule): shown as
        // the show of the pane would do, without a window (a window shown while a menu with the view is open closes the menu)
        pane->setAttribute(Qt::WA_DontShowOnScreen, true);
        for(auto* child : pane->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
            if(child->isHidden() && !child->testAttribute(Qt::WA_WState_ExplicitShowHide)) {
                child->setVisible(true);
            }
        }
        source->m_laidOut = true;
    }
    QPixmap result;
    source->m_renderingGhost = true;
    source->restoreEditButtons();
    source->CurrentIndex = QPersistentModelIndex(index);
    source->hideEditButtons(view);
    if(source->hasActionsFor(view)) {
        pane->ensurePolished();
        pane->adjustSize();
        if(pane->layout() != nullptr) {
            pane->layout()->invalidate(); // placed by the size just set: the pane is hidden, no resize event lays it out
            pane->layout()->activate();
        }
        const qreal ratio = view->devicePixelRatioF(); // the screen of the table (the template has no window of its own)
        result = QPixmap(pane->size() * ratio);
        result.setDevicePixelRatio(ratio);
        result.fill(Qt::transparent);
        pane->render(&result, QPoint(), QRegion(), QWidget::DrawWindowBackground | QWidget::DrawChildren);
    }
    source->m_renderingGhost = false;
    return result;
}

qint32 WidgetsAbstractViewRowAttachment::edgeMargin(const QAbstractItemView* v)
{
    static constexpr qint32 DefaultEdgeMargin = 8;
    const QVariant margin = v->property("rowButtonsMargin");
    return margin.isValid() ? margin.toInt() : DefaultEdgeMargin;
}

QPoint WidgetsAbstractViewRowAttachment::panePos(const QAbstractItemView* v, const QRect& rowRect, const QSize& paneSize) const
{
    // A row taller than the styled tree row height (rowHeight, e.g. a row with a separator below): centered on its top part.
    const QVariant rowHeight = v->property("rowHeight");
    const qint32 height = rowHeight.isValid() && rowHeight.toInt() > 0 ? qMin(rowHeight.toInt(), rowRect.height()) : rowRect.height();
    const qint32 y = rowRect.top() + (height - paneSize.height()) / 2;
    if(CurrentSide() == Side::Left) {
        // The row inset of a styled tree (WidgetsStyledTreeView rowInset), if the view has it.
        const QVariant rowInset = v->property("rowInset");
        // rowRect of a table is the rectangle of the cell under the mouse: the pane stands at the left edge of the view
        const qint32 left = qobject_cast<const QTableView*>(v) != nullptr ? 0 : rowRect.left();
        return QPoint(left + (rowInset.isValid() ? rowInset.toInt() : 0) + edgeMargin(v), y);
    }
    return QPoint(v->viewport()->width() - paneSize.width() - edgeMargin(v), y);
}

QSize WidgetsAbstractViewRowAttachment::paneSize() const
{
    if(!m_laidOut) {
        // Not laid out yet (layOutHiddenPane is deferred after Attach): the size at least; the children positions may be stale.
        // Showing the pane here (inside a paint) would close an open menu with the view.
        m_pane->ensurePolished();
        m_pane->resize(m_pane->sizeHint());
    }
    return m_pane->size();
}

QRect WidgetsAbstractViewRowAttachment::ChildRect(const QWidget* child, const QAbstractItemView* view, const QRect& rowRect) const
{
    if(child == nullptr || !m_pane->isAncestorOf(child)) {
        return QRect();
    }
    const QSize size = paneSize();
    return QRect(child->mapTo(m_pane, QPoint(0, 0)), child->size()).translated(panePos(view, rowRect, size));
}

qint32 WidgetsAbstractViewRowAttachment::ReservedWidth(const QAbstractItemView* view) const
{
    return edgeMargin(view) + paneSize().width();
}

bool WidgetsAbstractViewRowAttachment::IsShownOn(const QModelIndex& index) const
{
    return m_pane->isVisible() && CurrentIndex.Native() == index;
}

bool WidgetsAbstractViewRowAttachment::SelectCurrentRow()
{
    QModelIndex mi(CurrentIndex.Native());
    if(!mi.isValid()) {
        return false;
    }
    auto* sm = m_target->selectionModel();
    if(sm == nullptr) {
        return false;
    }
    sm->setCurrentIndex(mi, QItemSelectionModel::Current);
    sm->select(mi, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);

    if(auto* tv = qobject_cast<QTableView*>(m_target)) {
        WidgetsActiveTableViewAttachment::GetInstance()->ActiveTable = tv;
    }
    return true;
}
