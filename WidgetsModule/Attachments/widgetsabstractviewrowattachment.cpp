#include "widgetsabstractviewrowattachment.h"

#include <QTableView>
#include <QAction>
#include <QCursor>
#include <QLayout>
#include <QScrollBar>
#include <QTimer>

#include "WidgetsModule/Attachments/widgetsactivetableattachment.h"
#include "WidgetsModule/Managers/widgetsdialogsmanager.h"
#include "WidgetsModule/Utils/widgetstyleutils.h"
#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Actions/widgetsglobaltableactionsscope.h"

void WidgetsAbstractViewRowAttachment::ConnectButton(const Latin1Name& action, const WidgetPushButtonWrapper& button, const FTranslationHandler& dialogText, const WidgetsDialogsManagerButtonStruct& confirmButton)
{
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

WidgetsAbstractViewRowAttachment::WidgetsAbstractViewRowAttachment(const std::function<QWidget* (WidgetsAbstractViewRowAttachment*)>& widgetCreator, Side side)
    : m_target(nullptr)
    , m_side(side)
    , m_laidOut(false)
{
    m_pane = widgetCreator(this);
    Q_ASSERT(m_pane->parent() == nullptr);
    if(m_pane->objectName().isEmpty()) {
        m_pane->setObjectName("WidgetsTVRAWidget");
    }
    m_pane->setAttribute(Qt::WA_StyledBackground); // a plain QWidget pane paints its QSS background (widgets.qss) only with it
    StyleUtils::InstallSizeAdjuster(m_pane);
}

WidgetsAbstractViewRowAttachment::~WidgetsAbstractViewRowAttachment()
{
    // A pane over a viewport is deleted with it; a hidden pane has no parent.
    if(m_pane->parent() == nullptr) {
        delete m_pane;
    }
}

void WidgetsAbstractViewRowAttachment::Attach(QAbstractItemView* v)
{
    v->setFocusProxy(v);
    v->setMouseTracking(true);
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
        v->viewport()->update();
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
    CurrentIndex = index; // children update their visibility for the row
    bool hasVisibleChild = false;
    for(auto* child : m_pane->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        if(!child->isHidden()) {
            hasVisibleChild = true;
            break;
        }
    }
    if(!hasVisibleChild) {
        v->setTabKeyNavigation(false);
        m_pane->hide();
        m_pane->setParent(nullptr);
        v->setTabKeyNavigation(true);
        m_target = v; // still follows the row on scrolling
        return;
    }
    m_pane->setParent(v->viewport());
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
    CurrentIndex = QModelIndex();
    m_target = nullptr;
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
    if(m_side == Side::Left) {
        // The row inset of a styled tree (WidgetsStyledTreeView rowInset), if the view has it.
        const QVariant rowInset = v->property("rowInset");
        return QPoint(rowRect.left() + (rowInset.isValid() ? rowInset.toInt() : 0) + edgeMargin(v), y);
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
