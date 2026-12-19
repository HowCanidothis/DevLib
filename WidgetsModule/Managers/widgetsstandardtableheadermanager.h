#ifndef WIDGETSSTANDARDTABLEATTACHMENT_H
#define WIDGETSSTANDARDTABLEATTACHMENT_H

#include <QSet>
#include <QVector>

#include "WidgetsModule/widgetsdeclarations.h"

class QHeaderView;

// The saved header state of the tables, per StateTag (by id): applied to all the tables of a tag when one of them changes, stored
// in the session (WPSCViewManagerState). HeaderState v2 (B_columns.md 2.8, user decision 3): only what the USER did is written -
// the order (a section dragged), shown / hidden columns (the column menu), the sort (a click), the widths the user resized and
// Reset; never the automatic widths of the column layout. Columns are matched by their key (ColumnKeyRole), not by position.
// A user action is applied to the other tables of the tag at once (no delay); the source table is not restored again.
// The serialized form stays QHash<Latin1Name, QByteArray>: the bytes are self-describing (v2 magic, a v1 QHeaderView::saveState
// blob is converted on the first apply - its widths dropped), so the session format version does not change.
struct WidgetsHeaderColumnState
{
    QByteArray Key;
    qint32 Visual = 0;
    bool Hidden = false;
    qint32 UserWidth = -1;
};

struct WidgetsHeaderState
{
    qint32 Version = 2;
    QVector<WidgetsHeaderColumnState> Columns;
    QByteArray SortKey;
    qint8 SortOrder = -1; // Qt::SortOrder, -1 - none

    QByteArray ToBytes() const;
    // false: not a v2 state (empty, a v1 blob or damaged)
    bool FromBytes(const QByteArray& bytes);
    static bool IsV2(const QByteArray& bytes);
};

class WidgetsStandardTableHeaderManager : public SingletoneGlobal<WidgetsStandardTableHeaderManager>
{
    template<class T> friend class SingletoneGlobal;
    WidgetsStandardTableHeaderManager();
public:

    void Register(const DescTableViewParams& params, QHeaderView* headerView);
    // The user changed the header (column menu, ...): its state is saved for the tag and applied to the other tables of the tag.
    // Section moves by the mouse, sort clicks and the user widths of WidgetsTableViewBase are caught here already.
    void NotifyUserAction(QHeaderView* headerView);
    // "Reset columns" (Cloud Reset Columns): every user width removed, the order and visibility of the view's DescTableViewParams,
    // the sort of the view kept; saved at once and applied to the other tables of the tag
    void ResetColumns(QHeaderView* headerView);

    static QByteArray ColumnKey(const QHeaderView* headerView, qint32 logical);

    template<class Buffer>
    void Serialize(Buffer& buffer)
    {
       buffer << buffer.Sect("States", m_states);
    }

protected:
    // The v2 state of the header (keys, order, hidden, sort, the user widths of the column layout)
    virtual QByteArray saveState(QHeaderView* headerView);
    // A state applied to the header (v1 converted first); false - nothing matched (another column set): the view's params stay
    virtual bool restoreState(const QByteArray& array, QHeaderView* headerView);

private:
    template<class T> friend struct Serializer;
    struct State
    {
        QByteArray CurrentState;
        QSet<QHeaderView*> Headers;

        // A state read from the session: applied to the registered headers at once
        void SetFromSession(const QByteArray& state);
    };

    class StateObject
    {
        SharedPointer<State> m_data;
    public:
        StateObject();
        void Initialize(const Latin1Name&) {}

        const SharedPointer<State>& GetData() const { return m_data; }
    };

    void onUserAction(QHeaderView* headerView);
    void applyParams(const DescTableViewParams& params, QHeaderView* headerView) const;
    QByteArray convertV1(const QByteArray& blob, QHeaderView* headerView) const;
    void resetHeader(QHeaderView* headerView);

private:
    QHash<Latin1Name, StateObject> m_states;
    QHash<QHeaderView*, DescTableViewParams> m_params;  // every registered header: Reset and the always-shown columns
    QHash<QHeaderView*, Latin1Name> m_tags;
    QSet<QHeaderView*> m_pendingApply;                    // registered without sections: the state applied when they come
    bool m_applying = false;
};

template<>
struct Serializer<QHash<Latin1Name, WidgetsStandardTableHeaderManager::StateObject>>
{
    typedef QHash<Latin1Name, WidgetsStandardTableHeaderManager::StateObject> target_type;
    using T = Latin1Name;
    using T2 = WidgetsStandardTableHeaderManager::StateObject;
    template<class Buffer>
    static void Write(Buffer& buffer, const target_type& data)
    {
        qint32 count = data.size();
        buffer.BeginKeyValueArray(buffer, count);
        for(auto it(data.begin()), e(data.end()); it != e; it++) {
            buffer.KeyValue(buffer, const_cast<T&>(it.key()), it.value().GetData()->CurrentState);
        }
    }

    template<class Buffer>
    static void Read(Buffer& buffer, target_type& data)
    {
        qint32 count = data.size();
        buffer.BeginKeyValueArray(buffer, count);
        while(count--) {
            T key; QByteArray value;
            buffer.KeyValue(buffer, key, value);
            auto foundIt = data.find(key);
            if(foundIt == data.end()) {
                WidgetsStandardTableHeaderManager::StateObject object;
                object.GetData()->CurrentState = value;
                data.insert(key, object);
            } else {
                foundIt.value().GetData()->SetFromSession(value);
            }
        }
    }
};

#endif // WIDGETSSTANDARTTABLEATTACHMENT_H
