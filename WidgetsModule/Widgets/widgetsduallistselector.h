#ifndef WIDGETSDUALLISTSELECTOR_H
#define WIDGETSDUALLISTSELECTOR_H

#include <QPersistentModelIndex>
#include <QPointer>
#include <QWidget>

#include <PropertiesModule/internal.hpp>

class QAbstractItemModel;
class QLabel;
class QLineEdit;
class QListView;
class QPushButton;
class QStandardItemModel;
class QTreeView;

// Two lists of a choice from a tree, the web WellPlanningOffsetDialog (Offsets, Assign Targets, EDM wellbores): on the left a
// card with the title, the chip with the number of the shown leaves, the search and "Select All" over the tree with check
// boxes (all nodes open; a click on a branch opens / closes it; the context menu of a branch - Expand / Collapse of its
// subtree, as the project tree); on the right a card "Selected" with the warning chip of the
// number, "Clear Selection" (while something is selected) and the list of the checked leaves (the path, the leaf icon, x in
// the row removes it). The cards share the width, 8px between them; the tree rows 32px, the list rows 40px.
// The state is the check state of the source model (Qt::CheckStateRole of column 0; leaves - the items without children,
// Qt::ItemIsUserCheckable): the selector writes it with setData, the caller reads SelectedIndexes() / SelectedCount or the
// model itself. A branch shows the state of its shown leaves (checked / partially / unchecked) and a click on it checks or
// unchecks them all; the search (case insensitive, column 0) shows the matching nodes with their parents and the whole
// subtree of a matching branch; "Select All" checks the shown leaves.
// Looks: web.qss (QWidget[a_dualList=true] ...: QFrame#DualListToolbar / #DualListBody, QLabel#DualListTitle, the chips
// a_chip, BtnSelectAll / BtnClearSelection).
class WidgetsDualListSelector : public QWidget
{
    using Super = QWidget;
public:
    explicit WidgetsDualListSelector(QWidget* parent = nullptr);
    ~WidgetsDualListSelector() override;

    // treeModel lives longer than the selector or is removed before it (the selector follows its resets).
    // selectedModel - the "Selected" list is taken from it, when treeModel hides a part of the checked leaves (its own filters): the same
    // tree and check states without these filters. nullptr - treeModel.
    void SetSourceModel(QAbstractItemModel* treeModel, QAbstractItemModel* selectedModel = nullptr);
    void SetLeftTitle(const FTranslationHandler& title);
    void SetRightTitle(const FTranslationHandler& title);
    // The text of a selected row (the source index of the leaf); by default the path "Parent / ... / Leaf" of column 0.
    void SetSelectedTextHandler(const std::function<QString (const QModelIndex& sourceIndex)>& handler);
    // The leaves shown on the left (with the search); the selection keeps the leaves it hides. nullptr - all.
    void SetLeafFilter(const std::function<bool (const QModelIndex& sourceIndex)>& filter);
    void HideSelectAll();
    // A third card on the left of the two, for what narrows the list (the project tree of Assign Targets).
    void AddFilterCard(const FTranslationHandler& title, QWidget* view);

    // The checked leaves (indexes of selectedModel, see SetSourceModel) in the tree order.
    QList<QModelIndex> SelectedIndexes() const;
    LocalPropertyInt SelectedCount;

    QTreeView* TreeView() const { return m_tree; }
    QLineEdit* SearchEdit() const { return m_search; }

    // The web dialog body (924 x 600 without the title and the buttons)
    QSize sizeHint() const override;

private:
    void connectSource();
    void rebuildSelection();
    void updateLeafCount();
    void setChecked(const QVector<QPersistentModelIndex>& indexes, Qt::CheckState state);
    void showContextMenu(const QPoint& pos);
    void beginBulk();
    void endBulk();
    QString selectedText(const QModelIndex& sourceIndex) const;
    bool eventFilter(QObject* watched, QEvent* event) override;

    friend class WidgetsDualListProxyModel;
    class WidgetsDualListProxyModel* m_proxy;
    QPointer<QAbstractItemModel> m_source;
    QPointer<QAbstractItemModel> m_selectedSource; // of the Selected list; m_source, if it has no own one
    QVector<QMetaObject::Connection> m_sourceConnections;
    QStandardItemModel* m_selectedModel;
    QVector<QPersistentModelIndex> m_selected;
    std::function<QString (const QModelIndex&)> m_selectedText;
    qint32 m_bulk = 0;

    QLabel* m_leftTitle;
    QLabel* m_leafCount;
    QLineEdit* m_search;
    QPushButton* m_selectAll;
    QTreeView* m_tree;
    QLabel* m_rightTitle;
    QLabel* m_selectedCount;
    QPushButton* m_clear;
    QListView* m_list;
};

#endif // WIDGETSDUALLISTSELECTOR_H
