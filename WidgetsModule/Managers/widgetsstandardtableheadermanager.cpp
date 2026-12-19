#include "widgetsstandardtableheadermanager.h"

#include <QHeaderView>
#include <QDataStream>
#include <QTimer>
#include <algorithm>

#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/TableViews/widgetstableviewbase.h"

namespace {
// The bytes of a v2 state start with this (a v1 QHeaderView::saveState blob starts with its own version marker)
const QByteArray HeaderStateMagic("WHS2");

// The mouse on the header viewport: a section moved while it is down (or in its release) is the user's (the drop of a dragged
// section is done by QHeaderView in its mouse release, after this filter)
class WidgetsHeaderUserTracker : public QObject
{
    using Super = QObject;
public:
    WidgetsHeaderUserTracker(QHeaderView* header)
        : Super(header)
    {
        header->viewport()->installEventFilter(this);
    }

    bool IsMouseAction() const { return m_pressed || m_releasing; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if(event->type() == QEvent::MouseButtonPress) {
            m_pressed = true;
        } else if(event->type() == QEvent::MouseButtonRelease) {
            m_pressed = false;
            m_releasing = true;
            QTimer::singleShot(0, this, [this]{ m_releasing = false; });
        }
        return Super::eventFilter(watched, event);
    }

private:
    bool m_pressed = false;
    bool m_releasing = false;
};
}

QByteArray WidgetsHeaderState::ToBytes() const
{
    QByteArray result;
    QDataStream stream(&result, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_5_15);
    stream.writeRawData(HeaderStateMagic.constData(), HeaderStateMagic.size());
    stream << Version << qint32(Columns.size());
    for(const auto& column : Columns) {
        stream << column.Key << column.Visual << column.Hidden << column.UserWidth;
    }
    stream << SortKey << SortOrder;
    return result;
}

bool WidgetsHeaderState::IsV2(const QByteArray& bytes)
{
    return bytes.startsWith(HeaderStateMagic);
}

bool WidgetsHeaderState::FromBytes(const QByteArray& bytes)
{
    if(!IsV2(bytes)) {
        return false;
    }
    QDataStream stream(bytes.mid(HeaderStateMagic.size()));
    stream.setVersion(QDataStream::Qt_5_15);
    qint32 count = 0;
    stream >> Version >> count;
    if(Version != 2 || count < 0 || count > 10000) {
        return false;
    }
    Columns.clear();
    Columns.reserve(count);
    for(qint32 i = 0; i < count; ++i) {
        WidgetsHeaderColumnState column;
        stream >> column.Key >> column.Visual >> column.Hidden >> column.UserWidth;
        Columns.append(column);
    }
    stream >> SortKey >> SortOrder;
    return stream.status() == QDataStream::Ok;
}

WidgetsStandardTableHeaderManager::WidgetsStandardTableHeaderManager()
{}

QByteArray WidgetsStandardTableHeaderManager::ColumnKey(const QHeaderView* headerView, qint32 logical)
{
    return WidgetsColumnLayout::ColumnKey(headerView->model(), logical);
}

QByteArray WidgetsStandardTableHeaderManager::saveState(QHeaderView* headerView)
{
    WidgetsHeaderState state;
    const auto* table = qobject_cast<WidgetsTableViewBase*>(headerView->parentWidget());
    // The user widths of the column layout only (never its automatic widths); a header of another view has no layout: its
    // section sizes are kept as before
    const auto userWidths = table != nullptr ? table->GetUserColumnWidths() : QHash<QByteArray, qint32>();
    for(qint32 logical = 0; logical < headerView->count(); ++logical) {
        WidgetsHeaderColumnState column;
        column.Key = ColumnKey(headerView, logical);
        column.Visual = headerView->visualIndex(logical);
        column.Hidden = headerView->isSectionHidden(logical);
        if(table != nullptr) {
            column.UserWidth = userWidths.value(column.Key, -1);
        } else if(!column.Hidden) {
            column.UserWidth = headerView->sectionSize(logical);
        }
        state.Columns.append(column);
    }
    if(headerView->isSortIndicatorShown() && headerView->sortIndicatorSection() >= 0 && headerView->sortIndicatorSection() < headerView->count()) {
        state.SortKey = ColumnKey(headerView, headerView->sortIndicatorSection());
        state.SortOrder = qint8(headerView->sortIndicatorOrder());
    }
    return state.ToBytes();
}

QByteArray WidgetsStandardTableHeaderManager::convertV1(const QByteArray& blob, QHeaderView* headerView) const
{
    // v1 (QHeaderView::saveState): order, hidden columns and the sort are read in a temporary header of the same model; its
    // widths are dropped - automatic and user widths cannot be told apart there (B_columns.md 2.8, Q11)
    if(blob.isEmpty() || headerView->model() == nullptr) {
        return QByteArray();
    }
    QHeaderView temporary(headerView->orientation());
    temporary.setModel(headerView->model());
    if(!temporary.restoreState(blob)) {
        return QByteArray();
    }
    WidgetsHeaderState state;
    for(qint32 logical = 0; logical < temporary.count(); ++logical) {
        WidgetsHeaderColumnState column;
        column.Key = ColumnKey(headerView, logical);
        column.Visual = temporary.visualIndex(logical);
        column.Hidden = temporary.isSectionHidden(logical);
        state.Columns.append(column);
    }
    if(temporary.sortIndicatorSection() >= 0 && temporary.sortIndicatorSection() < temporary.count()) {
        state.SortKey = ColumnKey(headerView, temporary.sortIndicatorSection());
        state.SortOrder = qint8(temporary.sortIndicatorOrder());
    }
    return state.ToBytes();
}

bool WidgetsStandardTableHeaderManager::restoreState(const QByteArray& array, QHeaderView* headerView)
{
    WidgetsHeaderState state;
    if(!state.FromBytes(array) || headerView->count() == 0) {
        return false;
    }
    QHash<QByteArray, qint32> logicalByKey;
    for(qint32 logical = 0; logical < headerView->count(); ++logical) {
        logicalByKey.insert(ColumnKey(headerView, logical), logical);
    }
    QVector<WidgetsHeaderColumnState> matched;
    for(const auto& column : state.Columns) {
        if(logicalByKey.contains(column.Key)) {
            matched.append(column);
        }
    }
    if(matched.isEmpty()) {
        return false; // SD3-04 / R3-18: another column set - the view's own order and visibility stay
    }
    const auto params = m_params.value(headerView);
    std::stable_sort(matched.begin(), matched.end(), [](const WidgetsHeaderColumnState& a, const WidgetsHeaderColumnState& b) { return a.Visual < b.Visual; });

    const bool wasApplying = m_applying;
    guards::LambdaGuard guard([this, wasApplying]{ m_applying = wasApplying; }, [this]{ m_applying = true; });
    // The saved order; columns unknown to the state go after them (Cloud mergeHeadersWithColState)
    qint32 target = 0;
    for(const auto& column : matched) {
        const qint32 logical = logicalByKey.value(column.Key);
        const qint32 from = headerView->visualIndex(logical);
        if(from >= 0 && from != target) {
            headerView->moveSection(from, target);
        }
        ++target;
    }
    QHash<QByteArray, qint32> userWidths;
    for(const auto& column : matched) {
        const qint32 logical = logicalByKey.value(column.Key);
        bool hidden = column.Hidden;
        auto foundIt = params.ColumnsParams.constFind(logical);
        if(foundIt != params.ColumnsParams.cend() && !foundIt.value().CanBeHidden) {
            hidden = !foundIt.value().Visible; // ShowAlways / Remove: the user cannot change them
        }
        if(headerView->isSectionHidden(logical) != hidden) {
            headerView->setSectionHidden(logical, hidden);
        }
        if(column.UserWidth > 0) {
            userWidths.insert(column.Key, column.UserWidth);
        }
    }
    if(state.SortOrder >= 0 && headerView->isSortIndicatorShown() && logicalByKey.contains(state.SortKey)) {
        const qint32 logical = logicalByKey.value(state.SortKey);
        const auto order = Qt::SortOrder(state.SortOrder);
        if(headerView->sortIndicatorSection() != logical || headerView->sortIndicatorOrder() != order) {
            headerView->setSortIndicator(logical, order);
        }
    }
    if(auto* table = qobject_cast<WidgetsTableViewBase*>(headerView->parentWidget())) {
        table->SetUserColumnWidths(userWidths); // laid out by the column layout (a user width is fixed at it)
    } else {
        for(auto it = userWidths.cbegin(); it != userWidths.cend(); ++it) {
            headerView->resizeSection(logicalByKey.value(it.key()), it.value());
        }
    }
    return true;
}

void WidgetsStandardTableHeaderManager::applyParams(const DescTableViewParams& params, QHeaderView* headerView) const
{
    WidgetHeaderViewWrapper header(headerView);
    Q_ASSERT(params.ColumnsParams.isEmpty() || header->count() != 0);
    for(auto it(params.ColumnsParams.begin()), e(params.ColumnsParams.end()); it != e; ++it) {
        header.SectionVisibility(it.key()) = it.value().Visible;
        if(it.value().ReplacePlaceTo != -1) {
            header.MoveSection(it.key(), it.value().ReplacePlaceTo);
        }
    }
}

void WidgetsStandardTableHeaderManager::State::SetFromSession(const QByteArray& state)
{
    CurrentState = state;
    auto& manager = WidgetsStandardTableHeaderManager::GetInstance();
    for(auto* headerView : Headers) {
        if(!WidgetsHeaderState::IsV2(CurrentState)) {
            CurrentState = manager.convertV1(CurrentState, headerView);
        }
        manager.restoreState(CurrentState, headerView);
    }
}

WidgetsStandardTableHeaderManager::StateObject::StateObject()
    : m_data(::make_shared<WidgetsStandardTableHeaderManager::State>())
{}

void WidgetsStandardTableHeaderManager::Register(const DescTableViewParams& params, QHeaderView* headerView)
{
    const auto& stateName = params.StateTag;
    m_params.insert(headerView, params);
    // The view's own order and visibility first: a saved state of the tag overrides them below. No widths here:
    // WidgetsColumnLayout is their one owner.
    applyParams(params, headerView);

    // User actions on the header: a section dragged, a sort click (the column menu calls NotifyUserAction, the user widths come
    // from WidgetsTableViewBase::UserColumnsChanged). Programmatic changes and the column layout write nothing.
    auto* tracker = new WidgetsHeaderUserTracker(headerView);
    QObject::connect(headerView, &QHeaderView::sectionMoved, tracker, [this, headerView, tracker](int, int, int){
        if(!m_applying && tracker->IsMouseAction()) {
            onUserAction(headerView);
        }
    });
    QObject::connect(headerView, &QHeaderView::sectionClicked, tracker, [this, headerView](int logical){
        if(!m_applying && headerView->isSortIndicatorShown() && headerView->sortIndicatorSection() == logical) {
            onUserAction(headerView);
        }
    });
    if(auto* table = qobject_cast<WidgetsTableViewBase*>(headerView->parentWidget())) {
        QObject::connect(table, &WidgetsTableViewBase::UserColumnsChanged, tracker, [this, headerView]{
            onUserAction(headerView);
        });
    }
    QObject::connect(headerView, &QHeaderView::destroyed, [this, headerView]{
        auto foundTag = m_tags.find(headerView);
        if(foundTag != m_tags.end()) {
            auto foundState = m_states.find(foundTag.value());
            if(foundState != m_states.end()) {
                foundState.value().GetData()->Headers.remove(headerView);
            }
            m_tags.erase(foundTag);
        }
        m_params.remove(headerView);
        m_pendingApply.remove(headerView);
    });

    if(stateName.IsNull()) {
        return;
    }
    m_tags.insert(headerView, stateName);

    auto foundIt = m_states.find(stateName);
    if(foundIt == m_states.end()) {
        // Nothing stored until the user does something (HeaderState v2)
        foundIt = m_states.insert(stateName, StateObject());
    }
    const auto data = foundIt.value().GetData();
    data->Headers.insert(headerView);
    if(data->CurrentState.isEmpty()) {
        return;
    }
    if(headerView->count() == 0) {
        // The model comes later: the state is applied once its sections exist
        m_pendingApply.insert(headerView);
        QObject::connect(headerView, &QHeaderView::sectionCountChanged, tracker, [this, headerView](int, int newCount){
            if(newCount <= 0 || !m_pendingApply.remove(headerView)) {
                return;
            }
            auto foundTag = m_tags.constFind(headerView);
            if(foundTag == m_tags.cend()) {
                return;
            }
            auto foundState = m_states.find(foundTag.value());
            if(foundState == m_states.end()) {
                return;
            }
            const auto state = foundState.value().GetData();
            if(!state->CurrentState.isEmpty()) {
                if(!WidgetsHeaderState::IsV2(state->CurrentState)) {
                    state->CurrentState = convertV1(state->CurrentState, headerView);
                }
                restoreState(state->CurrentState, headerView);
            }
        });
        return;
    }
    if(!WidgetsHeaderState::IsV2(data->CurrentState)) {
        data->CurrentState = convertV1(data->CurrentState, headerView); // the session keeps v2 from now on
    }
    restoreState(data->CurrentState, headerView);
}

void WidgetsStandardTableHeaderManager::NotifyUserAction(QHeaderView* headerView)
{
    if(headerView == nullptr || m_applying) {
        return;
    }
    onUserAction(headerView);
}

void WidgetsStandardTableHeaderManager::onUserAction(QHeaderView* headerView)
{
    auto foundTag = m_tags.constFind(headerView);
    if(foundTag == m_tags.cend()) {
        return; // no tag: the user widths live in the table for the session only
    }
    auto foundState = m_states.find(foundTag.value());
    if(foundState == m_states.end()) {
        return;
    }
    const auto data = foundState.value().GetData();
    data->CurrentState = saveState(headerView);
    // The other tables of the tag at once (user decision 3: no delay); the source is not restored again
    for(auto* other : data->Headers) {
        if(other != headerView) {
            restoreState(data->CurrentState, other);
        }
    }
}

void WidgetsStandardTableHeaderManager::resetHeader(QHeaderView* headerView)
{
    const bool wasApplying = m_applying;
    guards::LambdaGuard guard([this, wasApplying]{ m_applying = wasApplying; }, [this]{ m_applying = true; });
    // The model order, every column shown, then the view's params (visibility, MoveTo); the sort of the view stays
    for(qint32 logical = 0; logical < headerView->count(); ++logical) {
        const qint32 from = headerView->visualIndex(logical);
        if(from >= 0 && from != logical) {
            headerView->moveSection(from, logical);
        }
    }
    for(qint32 logical = 0; logical < headerView->count(); ++logical) {
        if(headerView->isSectionHidden(logical)) {
            headerView->setSectionHidden(logical, false);
        }
    }
    applyParams(m_params.value(headerView), headerView);
    if(auto* table = qobject_cast<WidgetsTableViewBase*>(headerView->parentWidget())) {
        table->ResetColumnWidths();
    }
}

void WidgetsStandardTableHeaderManager::ResetColumns(QHeaderView* headerView)
{
    if(headerView == nullptr) {
        return;
    }
    resetHeader(headerView);
    auto foundTag = m_tags.constFind(headerView);
    if(foundTag == m_tags.cend()) {
        return;
    }
    auto foundState = m_states.find(foundTag.value());
    if(foundState == m_states.end()) {
        return;
    }
    // Saved at once: an empty state is the default one
    const auto data = foundState.value().GetData();
    data->CurrentState.clear();
    for(auto* other : data->Headers) {
        if(other != headerView) {
            resetHeader(other);
        }
    }
}
