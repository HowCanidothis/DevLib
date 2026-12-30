#include "widgetsglobaltableactionsscope.h"

#include <QApplication>
#include <QClipboard>
#include <QHeaderView>
#include <QAction>
#include <QTableView>

#include "WidgetsModule/Attachments/widgetsactivetableattachment.h"
#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Widgets/widgetstableemptystate.h"

struct WidgetsGlobalTableActionsScopeHandlerData
{
    FAction Action;
    QAction* UiAction;
    LocalPropertyBool Visibility;
    LocalPropertyBool Enablity;
    TranslatedString Text;

    WidgetsGlobalTableActionsScopeHandlerData(QAction* uiAction, const FAction& action)
        : Action(action)
        , UiAction(uiAction)
        , Visibility(false)
        , Enablity(false)
    {

    }
};

const WidgetsGlobalTableActionsScopeHandler& WidgetsGlobalTableActionsScopeHandler::SetShortcut(const QKeySequence& shortcut) const
{
    if(m_data != nullptr) {
        m_data->UiAction->setShortcut(shortcut);
    }
    return *this;
}

FAction WidgetsGlobalTableActionsScopeHandler::GetAction() const
{
    return m_data == nullptr ? []{} : m_data->Action;
}

const WidgetsGlobalTableActionsScopeHandler& WidgetsGlobalTableActionsScopeHandler::SetVisible(bool visible) const
{
    m_data->Visibility = visible;
    m_data->Enablity = visible;
    return *this;
}

WidgetsGlobalTableActionsScopeHandler::WidgetsGlobalTableActionsScopeHandler(QAction* uiAction, const FAction& action)
    : m_data(::make_shared<WidgetsGlobalTableActionsScopeHandlerData>(uiAction, action))
{
}

void WidgetsGlobalTableActionsScopeHandler::Trigger()
{
    if(IsValid() && m_data->Enablity && m_data->Visibility) {
        m_data->Action();
    }
}

LocalPropertyBool& WidgetsGlobalTableActionsScopeHandler::Visibility() const { return m_data->Visibility; }
LocalPropertyBool& WidgetsGlobalTableActionsScopeHandler::Enablity() const { return m_data->Enablity; }
TranslatedString& WidgetsGlobalTableActionsScopeHandler::Text() const { return m_data->Text; }

const WidgetsGlobalTableActionsScopeHandler& WidgetsGlobalTableActionsScopeHandler::SetAction(const FAction& action) const
{
    m_data->Action = action;
    return *this;
}

static QVector<QStringList> clipboardData()
{
    QVector<QStringList> ret;

    QClipboard* clipboard = qApp->clipboard();
    auto rows = clipboard->text().split('\n', QString::SkipEmptyParts);
    for(const auto& row : rows){
        ret.append(row.split(QRegExp(R"(\s+)")));
    }
    return ret;
}

WidgetsGlobalTableActionsScope::WidgetsGlobalTableActionsScope()
    : Super("TableEdit")
    , Singletone<WidgetsGlobalTableActionsScope>(this)
{
    if(!WidgetsGlobalTableActionId::m_delayedRegistration.isEmpty()) {
        for(const auto& info : WidgetsGlobalTableActionId::m_delayedRegistration) {
            registerAction(info.Id, info.Mode, info.Icon);
        }

        WidgetsGlobalTableActionId::m_delayedRegistration.clear();
    }

    auto updateActiveTable = [this]{
        auto& activeTable = WidgetsActiveTableViewAttachment::GetInstance()->ActiveTable;

        if(activeTable == nullptr) {
            m_currentHandlers = nullptr;
            return;
        }
        m_currentHandlers = WidgetWrapper(activeTable).Injected<WidgetsGlobalTableActionsScopeHandlers>("a_tableActionsHandlers");
    };

    auto updateHandlers = [this]{
        m_currentHandlersConnections.clear();

        auto offAction = [](QAction* action) {
            ActionWrapper(action).WidgetVisibility() = false;
            ActionWrapper(action).WidgetEnablity() = false;
        };

        if(m_currentHandlers == nullptr) {
            for(auto* action : GetActions()) {
                offAction(action);
            }
            return;
        }

        for(auto* action : GetActions()) {
            auto handler = m_currentHandlers->Handlers.find(action);
            if(handler == m_currentHandlers->Handlers.end()) {
                offAction(action);
                continue;
            }

            (*ActionWrapper(action).Injected<FConnector>("a_connector"))(*handler);
        }
    };

    m_currentHandlers.Subscribe(updateHandlers);
    WidgetsActiveTableViewAttachment::GetInstance()->ActiveTable.SetAndSubscribe(updateActiveTable);
}



QVector<WidgetsGlobalTableActionId::ActionInfo> WidgetsGlobalTableActionId::m_delayedRegistration;

FAction WidgetsGlobalTableActionsScope::CreateDefaultDeleteHandler(QTableView* table)
{
    return [table]{
        auto* model = table->model();
        auto indexs = WidgetTableViewWrapper(table).SelectedRowsSorted();
        if(indexs.isEmpty()){
            return ;
        }
        int startSeries = indexs.first();
        int counter = startSeries + 1;

        QVector<std::pair<qint32,qint32>> toRemove; // first - from, second - count
        for(const auto& index : adapters::range(indexs.begin() + 1, indexs.end())){
            if(counter != index){
                toRemove.append({startSeries, counter - startSeries});
                startSeries = index;
                counter = startSeries + 1;
            } else {
                ++counter;
            }
        }
        toRemove.append({startSeries, counter - startSeries});
        while(!toRemove.isEmpty()){
            const auto& info = toRemove.takeLast();
            model->removeRows(info.first, info.second);
        }
        table->setCurrentIndex(QModelIndex());
    };
}

FAction WidgetsGlobalTableActionsScope::CreateDefaultPasteHandler(QTableView* table)
{
    return [table]{
            auto setModelData = [](QTableView* tableView, const QModelIndex& currentIndex, const QVector<QStringList>& data){
                if(!currentIndex.isValid()) {
                    return;
                }
                auto* model = tableView->model();
                const auto* header = tableView->horizontalHeader();

                auto currentRow = currentIndex.row();
                // Several rows are changed one by one: a model that checks a value by the next rows (the MD of a station) must know
                // that they are not pasted yet. The text of a table ends with an empty row.
                const auto rows = std::count_if(data.begin(), data.end(), [](const QStringList& row) { return !row.join(QString()).trimmed().isEmpty(); });
                model->setProperty("a_pastingRows", rows > 1);
                QVector<std::pair<qint32,qint32>> toSelect;
                for(const auto& row : data) {
                    auto currentColumn = header->visualIndex(currentIndex.column());
                    for(const auto& value : row) {
                        // The next visible column; -1 after the last one: the extra values of the row are skipped
                        qint32 li = header->logicalIndex(currentColumn++);
                        while(li != -1 && header->isSectionHidden(li)) {
                            li = header->logicalIndex(currentColumn++);
                        }
                        auto index = model->index(currentRow, li);
                        if(index.flags().testFlag(Qt::ItemIsEditable)) {
                            QLocale currentLocale;
                            bool ok;
                            auto doubleValue = currentLocale.toDouble(value, &ok);
                            if(ok) {
                                model->setData(index, doubleValue);
                            } else {
                                model->setData(index, value);
                            }
                            toSelect.append(std::make_pair(currentRow, li));
                        }
                    }
                    currentRow++;
                }
                model->setProperty("a_pastingRows", false);
                QItemSelection selection;
                for(const auto& item : toSelect) {
                    selection.append(QItemSelectionRange(model->index(item.first, item.second)));
                }
                tableView->selectionModel()->select(selection, QItemSelectionModel::Clear | QItemSelectionModel::Select);
            };
            // The table without its "new" row (SetHideAppendRow) takes new records when no row is selected (a click under the rows)
            QModelIndex target = table->currentIndex();
            if(!target.isValid() || !table->selectionModel()->hasSelection()) {
                const auto appendCell = WidgetsTableEmptyState::HiddenAppendCell(table);
                if(appendCell.isValid()) {
                    target = appendCell;
                }
            }
            setModelData(table, target, clipboardData());
        };
}

QList<QString> WidgetsGlobalTableActionsScope::ClipboardRows()
{
    QList<QString> ret;

    QClipboard* clipboard = qApp->clipboard();
    auto rows = clipboard->text().split('\n');
    for(const auto& row : rows){
        ret.append(row);
    }
    return ret;
}

namespace {
QSet<Latin1Name>& editActionIds()
{
    static QSet<Latin1Name> result;
    return result;
}
}

bool WidgetsGlobalTableActionsScope::IsEditAction(const Latin1Name& id)
{
    return editActionIds().contains(id);
}

bool WidgetsGlobalTableActionsScope::IsTableReadOnly(const QTableView* table)
{
    if(table == nullptr) {
        return false;
    }
    const auto handlers = table->property("a_tableActionsHandlers").value<WidgetsGlobalTableActionsScopeHandlersPtr>();
    return handlers != nullptr && handlers->IsReadOnly.Native();
}

QAction* WidgetsGlobalTableActionsScope::registerAction(const Latin1Name& id, EnableIfMode mode, const Name& icon)
{
    Q_ASSERT(FindAction(id) == nullptr);
    if(mode & EIM_TableIsEditable) {
        editActionIds().insert(id);
    }
    auto* action = createAction(id, [this, id]{
        auto* action = FindAction(id);
        if(m_currentHandlers == nullptr) {
            // TEMP diagnostic (07.12.2026): a table action fired without an active table. Remove after the cause is found.
            // qFatal: CrashTracer writes the message with the stack to bin_debug/crash (Debug), as the former Q_ASSERT(false) did.
            // Debug only: in Release the action is ignored, as before.
#ifdef QT_DEBUG
            QWidget* focus = QApplication::focusWidget();
            QWidget* activeWindow = QApplication::activeWindow();
            qFatal("TableAction without active table: id=%s shortcut='%s' isEnabled=%d propEnabled=%d isVisible=%d propVisible=%d "
                   "activeTable=%p focus=%s#%s activeWindow=%s#%s '%s'",
                   id.AsLatin1String().c_str(), qPrintable(action->shortcut().toString()),
                   action->isEnabled(), ActionWrapper(action).WidgetEnablity().Native(),
                   action->isVisible(), ActionWrapper(action).WidgetVisibility().Native(),
                   (void*)WidgetsActiveTableViewAttachment::GetInstance()->ActiveTable.Native(),
                   focus != nullptr ? focus->metaObject()->className() : "null", focus != nullptr ? qPrintable(focus->objectName()) : "",
                   activeWindow != nullptr ? activeWindow->metaObject()->className() : "null",
                   activeWindow != nullptr ? qPrintable(activeWindow->objectName()) : "",
                   activeWindow != nullptr ? qPrintable(activeWindow->windowTitle()) : "");
#endif
            return;
        }
        auto foundIt = m_currentHandlers->Handlers.find(action);
        if(foundIt == m_currentHandlers->Handlers.end()) {
            return;
        }
        foundIt.value().m_data->Action();
    });
    if(!icon.IsNull()){
        ActionWrapper(action).SetIcon(icon);
    }
    // Off until a table becomes active: m_currentHandlers starts as nullptr, and assigning nullptr again
    // (updateActiveTable with no active table) does not call updateHandlers, so offAction would never run.
    ActionWrapper(action).WidgetVisibility() = false;
    ActionWrapper(action).WidgetEnablity() = false;
    switch(mode)
    {
    case EIM_TableSelectionOnlyOne:
        ActionWrapper(action).Injected<FConnector>("a_connector", [this, action]() -> FConnector* {
            return new FConnector([this, action](const WidgetsGlobalTableActionsScopeHandler& handler){
                auto& hasSelection = WidgetsActiveTableViewAttachment::GetInstance()->SelectedRowsCount;
                ActionWrapper(action).WidgetVisibility().ConnectFrom(CONNECTION_DEBUG_LOCATION, handler.Visibility()).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetEnablity().ConnectFrom(CONNECTION_DEBUG_LOCATION, [](bool enabled, qint32 hasSelection){
                    return hasSelection == 1 && enabled;
                }, handler.Enablity(), hasSelection).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetText()->ConnectFrom(CONNECTION_DEBUG_LOCATION, handler.Text()).MakeSafe(m_currentHandlersConnections);
            });
        });
    case EIM_TableSelectionOnlyOneAndIsEditable:
        ActionWrapper(action).Injected<FConnector>("a_connector", [this, action]() -> FConnector* {
            return new FConnector([this, action](const WidgetsGlobalTableActionsScopeHandler& handler){
                auto& isReadOnly = m_currentHandlers->IsReadOnly;
                auto& selectedRowsCount = WidgetsActiveTableViewAttachment::GetInstance()->SelectedRowsCount;
                ActionWrapper(action).WidgetVisibility().ConnectFrom(CONNECTION_DEBUG_LOCATION, [](bool visible, bool readOnly) {
                    return !readOnly && visible;
                }, handler.Visibility(), isReadOnly).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetEnablity().ConnectFrom(CONNECTION_DEBUG_LOCATION, [](bool enabled, qint32 selected){
                    return enabled && selected == 1;
                }, handler.Enablity(), selectedRowsCount).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetText()->ConnectFrom(CONNECTION_DEBUG_LOCATION, handler.Text()).MakeSafe(m_currentHandlersConnections);
            });
        });
    case EIM_TableHasSelectionAndIsEditable:
        ActionWrapper(action).Injected<FConnector>("a_connector", [this, action]() -> FConnector* {
            return new FConnector([this, action](const WidgetsGlobalTableActionsScopeHandler& handler){
                auto& isReadOnly = m_currentHandlers->IsReadOnly;
                auto& hasSelection = WidgetsActiveTableViewAttachment::GetInstance()->HasSelection;
                ActionWrapper(action).WidgetVisibility().ConnectFrom(CONNECTION_DEBUG_LOCATION, [](bool visible, bool readOnly) {
                    return !readOnly && visible;
                }, handler.Visibility(), isReadOnly).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetEnablity().ConnectFrom(CONNECTION_DEBUG_LOCATION, [](bool enabled, bool hasSelection){
                    return enabled && hasSelection;
                }, handler.Enablity(), hasSelection).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetText()->ConnectFrom(CONNECTION_DEBUG_LOCATION, handler.Text()).MakeSafe(m_currentHandlersConnections);
            });
        });
    case EIM_TableIsEditable:
        ActionWrapper(action).Injected<FConnector>("a_connector", [this, action]() -> FConnector* {
            return new FConnector([this, action](const WidgetsGlobalTableActionsScopeHandler& handler){
                ActionWrapper(action).WidgetVisibility().ConnectFrom(CONNECTION_DEBUG_LOCATION, [](bool visible, bool readOnly) {
                    return !readOnly && visible;
                }, handler.Visibility(), m_currentHandlers->IsReadOnly).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetEnablity().ConnectFrom(CONNECTION_DEBUG_LOCATION, [](bool enabled){
                    return enabled;
                }, handler.Enablity()).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetText()->ConnectFrom(CONNECTION_DEBUG_LOCATION, handler.Text()).MakeSafe(m_currentHandlersConnections);
            });
        });
    case EIM_TableHasSelection:
        ActionWrapper(action).Injected<FConnector>("a_connector", [this, action]() -> FConnector* {
            return new FConnector([this, action](const WidgetsGlobalTableActionsScopeHandler& handler){
                auto& hasSelection = WidgetsActiveTableViewAttachment::GetInstance()->HasSelection;
                ActionWrapper(action).WidgetVisibility().ConnectFrom(CONNECTION_DEBUG_LOCATION, handler.Visibility()).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetEnablity().ConnectFrom(CONNECTION_DEBUG_LOCATION, [handler](bool enabled, bool hasSelection){
                    return hasSelection && enabled;
                }, handler.Enablity(), hasSelection).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetText()->ConnectFrom(CONNECTION_DEBUG_LOCATION, handler.Text()).MakeSafe(m_currentHandlersConnections);
            });
        });
    default:
        ActionWrapper(action).Injected<FConnector>("a_connector", [this, action]() -> FConnector* {
            return new FConnector([this, action](const WidgetsGlobalTableActionsScopeHandler& handler){
                ActionWrapper(action).WidgetVisibility().ConnectFrom(CONNECTION_DEBUG_LOCATION, handler.Visibility()).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetEnablity().ConnectFrom(CONNECTION_DEBUG_LOCATION, handler.Enablity()).MakeSafe(m_currentHandlersConnections);
                ActionWrapper(action).WidgetText()->ConnectFrom(CONNECTION_DEBUG_LOCATION, handler.Text()).MakeSafe(m_currentHandlersConnections);
            });
        });
        break;
    }

    return action;
}

WidgetsGlobalTableActionsScopeHandlersPtr WidgetsGlobalTableActionsScope::EditHandlers(QTableView* table)
{
    return WidgetWrapper(table).Injected<WidgetsGlobalTableActionsScopeHandlers>("a_tableActionsHandlers", []{
        return new WidgetsGlobalTableActionsScopeHandlers();
    });
}

WidgetsGlobalTableActionsScopeHandlersPtr WidgetsGlobalTableActionsScope::AddDefaultHandlers(QTableView* table, bool assert)
{
    auto result = WidgetWrapper(table).Injected<WidgetsGlobalTableActionsScopeHandlers>("a_tableActionsHandlers", []{
        return new WidgetsGlobalTableActionsScopeHandlers();
    });

    Q_ASSERT(!assert || result->Handlers.isEmpty());

    auto action = GetInstance().FindAction(GlobalActionCopyWithHeadersId);
    result->AddHandler([]{ return tr("Copy With Headers"); }, QKeySequence(Qt::CTRL + Qt::SHIFT + Qt::Key_C), action, [table]{
        WidgetTableViewWrapper(table).CopySelectedTableContentsToClipboard(true);
    });
#ifndef BUILD_MASTER
    action = GetInstance().FindAction(GlobalActionDebugJSONId);
    result->AddHandler([]{ return tr("Debug JSON"); }, QKeySequence(), action, [table]{
        WidgetTableViewWrapper(table).DebugJson();
    }).SetVisible(true);

    action = GetInstance().FindAction(GlobalActionDebugSelectId);
    result->AddHandler([]{ return tr("Debug Select Random Rows"); }, QKeySequence(), action, [table]{
        WidgetTableViewWrapper(table).DebugSelect();
    }).SetVisible(true);
#endif

    action = GetInstance().FindAction(GlobalActionCopyId);
    auto copyHandler = [table]{
        WidgetTableViewWrapper(table).CopySelectedTableContentsToClipboard();
    };

    result->AddHandler([]{ return tr("Copy"); }, QKeySequence(Qt::CTRL + Qt::Key_C), action, copyHandler);

    action = GetInstance().FindAction(GlobalActionPasteId);
    result->AddHandler([]{ return tr("Paste"); }, QKeySequence(Qt::CTRL + Qt::Key_V), action, CreateDefaultPasteHandler(table));


    action = GetInstance().FindAction(GlobalActionDeleteId);
    auto deleteHandler = CreateDefaultDeleteHandler(table);

    result->AddHandler([]{ return tr("Delete Row(s)"); }, QKeySequence(Qt::SHIFT + Qt::Key_Delete), action, deleteHandler);

    action = GetInstance().FindAction(GlobalActionCutId);
    result->AddHandler([]{ return tr("Cut"); }, QKeySequence(Qt::CTRL + Qt::Key_X), action, [copyHandler, deleteHandler]{
        copyHandler();
        deleteHandler();
    });

    action = GetInstance().FindAction(GlobalActionInsertId);
    result->AddHandler([]{ return tr("Insert"); }, QKeySequence(Qt::CTRL + Qt::Key_Insert), action, [table]{
        auto* model = table->model();
        auto selectedRows = WidgetTableViewWrapper(table).SelectedRowsSorted();
        int rowIndex = model->rowCount();

        if(!selectedRows.isEmpty()){
            rowIndex = selectedRows.last();
        }

        model->insertRow(rowIndex);
    });

    return result;
}

WidgetsGlobalTableActionsScopeHandlers& WidgetsGlobalTableActionsScopeHandlers::ShowAll()
{
    for(const auto& handler : Handlers) {
        handler.Visibility() = true;
        handler.Enablity() = true;
    }
    return *this;
}

WidgetsGlobalTableActionsScopeHandlers& WidgetsGlobalTableActionsScopeHandlers::SetActionsVisible(const QVector<Latin1Name>& ids, bool visible)
{
    for(const auto& id : ids) {
        auto handler = FindHandler(id);
        handler.SetVisible(visible);
    }
    return *this;
}

WidgetsGlobalTableActionsScopeHandler WidgetsGlobalTableActionsScopeHandlers::AddHandler(const FTranslationHandler& handler, const QKeySequence& sequence, QAction* action, const FAction& actionHandler)
{
    auto ret = *Handlers.insert(action, WidgetsGlobalTableActionsScopeHandler(action, actionHandler));
    action->setShortcut(sequence);
    ret.Text().SetTranslationHandler(handler);
    return ret;
}

WidgetsGlobalTableActionsScopeHandler WidgetsGlobalTableActionsScopeHandlers::AddHandler(const FTranslationHandler& handler, const QKeySequence& sequence, const class WidgetsGlobalTableActionId& globalActionId, const FAction& actionHandler)
{
    return AddHandler(handler, sequence, WidgetsGlobalTableActionsScope::GetInstance().FindAction(globalActionId), actionHandler);
}

WidgetsGlobalTableActionsScopeHandler WidgetsGlobalTableActionsScopeHandlers::FindHandler(const Latin1Name& id)
{
    auto* action = WidgetsGlobalTableActionsScope::GetInstance().FindAction(id);
    Q_ASSERT(action != nullptr);
    return Handlers[action];
}

WidgetsGlobalTableActionId::WidgetsGlobalTableActionId(const char* id, WidgetsGlobalTableActionsScope::EnableIfMode mode, const Name& icon)
    : Super(id)
{
    if(mode & WidgetsGlobalTableActionsScope::EIM_TableIsEditable) {
        editActionIds().insert(*this); // known before the scope exists (row buttons are made early)
    }
    if(WidgetsGlobalTableActionsScope::IsInitialized()) {
        WidgetsGlobalTableActionsScope::GetInstance().registerAction(*this, mode, icon);
    } else {
        m_delayedRegistration.append({*this, mode, icon});
    }
}

namespace ActionIcons {
IMPLEMENT_GLOBAL(Name, NoIcon, "");
IMPLEMENT_GLOBAL_NAME_1(Open)
IMPLEMENT_GLOBAL_NAME_1(Clone)
IMPLEMENT_GLOBAL_NAME_1(Copy)
IMPLEMENT_GLOBAL_NAME_1(Cut)
IMPLEMENT_GLOBAL_NAME_1(Paste)
IMPLEMENT_GLOBAL_NAME_1(Delete)
IMPLEMENT_GLOBAL_NAME_1(Insert)
IMPLEMENT_GLOBAL_NAME_1(Download)
IMPLEMENT_GLOBAL_NAME_1(ResolveConflictServer)
IMPLEMENT_GLOBAL_NAME_1(ResolveConflictClient)
IMPLEMENT_GLOBAL_NAME_1(Settings)
IMPLEMENT_GLOBAL_NAME_1(Burger)
IMPLEMENT_GLOBAL_NAME_1(DropDown)
}

IMPLEMENT_GLOBAL_ACTION(GlobalActionDebugSelectId, WidgetsGlobalTableActionsScope::EIM_Default, ActionIcons::NoIcon)
IMPLEMENT_GLOBAL_ACTION(GlobalActionDebugJSONId, WidgetsGlobalTableActionsScope::EIM_TableHasSelection, ActionIcons::NoIcon)
IMPLEMENT_GLOBAL_ACTION(GlobalActionCopyId, WidgetsGlobalTableActionsScope::EIM_TableHasSelection, ActionIcons::Copy)
IMPLEMENT_GLOBAL_ACTION(GlobalActionCopyWithHeadersId, WidgetsGlobalTableActionsScope::EIM_TableHasSelection, ActionIcons::Copy)
IMPLEMENT_GLOBAL_ACTION(GlobalActionCutId, WidgetsGlobalTableActionsScope::EIM_TableHasSelectionAndIsEditable, ActionIcons::Cut)
IMPLEMENT_GLOBAL_ACTION(GlobalActionPasteId, WidgetsGlobalTableActionsScope::EIM_TableIsEditable, ActionIcons::Paste)
IMPLEMENT_GLOBAL_ACTION(GlobalActionDeleteId, WidgetsGlobalTableActionsScope::EIM_TableHasSelectionAndIsEditable, ActionIcons::Delete)
IMPLEMENT_GLOBAL_ACTION(GlobalActionInsertId, WidgetsGlobalTableActionsScope::EIM_TableIsEditable, ActionIcons::Insert)
IMPLEMENT_GLOBAL_ACTION(GlobalActionImportId, WidgetsGlobalTableActionsScope::EIM_TableIsEditable, ActionIcons::Download)
