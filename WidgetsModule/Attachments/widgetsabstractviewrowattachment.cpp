#include "widgetsabstractviewrowattachment.h"

#include <QTableView>
#include <QAction>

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

WidgetsAbstractViewRowAttachment::WidgetsAbstractViewRowAttachment(const std::function<QWidget* (WidgetsAbstractViewRowAttachment*)>& widgetCreator)
    : m_target(nullptr)
{
    m_pane = widgetCreator(this);
    Q_ASSERT(m_pane->parent() == nullptr);
    if(m_pane->objectName().isEmpty()) {
        m_pane->setObjectName("WidgetsTVRAWidget");
    }
    StyleUtils::InstallSizeAdjuster(m_pane);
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
        if(!index.isValid() || index.data(LastEditRowRole).toBool()) {
            v->setTabKeyNavigation(false);
            m_pane->hide();
            m_pane->setParent(nullptr);
            v->setTabKeyNavigation(true);
            CurrentIndex = QModelIndex();
            m_target = nullptr;
            return;
        }
        m_pane->setParent(v->viewport());
        CurrentIndex = index;
        m_pane->show();        
        // The pane may already be visible (e.g. moving from a folder row to a leaf row), then show() is a no-op
        // and the size adjuster resizes the pane only later (deferred). Bring the size up to date now,
        // otherwise the position below is computed from the stale size.
        m_pane->adjustSize();
        QRect rect = v->visualRect(index);
        auto sh = m_pane->size();
        auto left = v->viewport()->width() - sh.width() - 8;
        m_pane->move(left, rect.top() + (rect.height() - sh.height()) / 2);
        m_target = v;
    });
    auto reset = [this, v] {
        v->setTabKeyNavigation(false);
        m_pane->hide();
        m_pane->setParent(nullptr);
        v->setTabKeyNavigation(true);
        CurrentIndex = QModelIndex();
        m_target = nullptr;
    };
    v->connect(v, &QTableView::viewportEntered, reset);
    WidgetWrapper(v->viewport()).AddEventFilter([this, v, reset](QObject*, QEvent* event){
        if(event->type() == QEvent::Leave && m_pane->parent() == v->viewport()) {
            reset();
        }
        return false;
    });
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
