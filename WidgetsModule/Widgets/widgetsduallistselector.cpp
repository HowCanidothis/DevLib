#include "widgetsduallistselector.h"

#include <QBoxLayout>
#include <QEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTreeView>

#include <WidgetsModule/internal.hpp>

#include "widgetstableemptystate.h"

namespace {
const qint32 SelectedRowHeight = 40; // the web v-virtual-scroll item-height of the Selected list
const qint32 CloseSize = 24;         // mdi-close of the row (v-icon 24px)
const qint32 ClosePadding = 8;       // from the right edge of the row (v-list-item px-2 ... the append slot)

QRect closeRect(const QRect& row)
{
    return QRect(row.right() + 1 - ClosePadding - CloseSize, row.center().y() - CloseSize / 2 + 1, CloseSize, CloseSize);
}
}

// The tree of the left card: the search and the check states of the branches.
class WidgetsDualListProxyModel : public QSortFilterProxyModel
{
    using Super = QSortFilterProxyModel;
public:
    WidgetsDualListProxyModel(WidgetsDualListSelector* selector)
        : Super(selector)
        , m_selector(selector)
    {
        setRecursiveFilteringEnabled(true); // a parent of a matching node is shown
        setFilterCaseSensitivity(Qt::CaseInsensitive);
        setFilterKeyColumn(0);
    }

    // A branch of the source (a well without trajectories stays a branch when the search hides its children)
    bool IsBranch(const QModelIndex& index) const
    {
        return index.isValid() && sourceModel() != nullptr && sourceModel()->hasChildren(mapToSource(index));
    }

    bool IsCheckableLeaf(const QModelIndex& index) const
    {
        const auto itemFlags = Super::flags(index);
        return itemFlags.testFlag(Qt::ItemIsUserCheckable) && itemFlags.testFlag(Qt::ItemIsEnabled);
    }

    void SetLeafFilter(const std::function<bool (const QModelIndex&)>& filter)
    {
        m_leafFilter = filter;
        invalidateFilter();
    }

    // The shown leaves under parent: all / checked
    void CountLeaves(const QModelIndex& parent, qint32& total, qint32& checked) const
    {
        for(qint32 row = 0; row < rowCount(parent); ++row) {
            const auto child = index(row, 0, parent);
            if(IsBranch(child)) {
                CountLeaves(child, total, checked);
            } else if(IsCheckableLeaf(child)) {
                ++total;
                if(Super::data(child, Qt::CheckStateRole).toInt() == Qt::Checked) {
                    ++checked;
                }
            }
        }
    }

    // The shown leaves under parent (the root: all shown leaves)
    void CollectLeaves(const QModelIndex& parent, QVector<QPersistentModelIndex>& sourceLeaves) const
    {
        for(qint32 row = 0; row < rowCount(parent); ++row) {
            const auto child = index(row, 0, parent);
            if(IsBranch(child)) {
                CollectLeaves(child, sourceLeaves);
            } else if(IsCheckableLeaf(child)) {
                sourceLeaves.append(mapToSource(child));
            }
        }
    }

    QVariant data(const QModelIndex& index, qint32 role) const override
    {
        if(role == Qt::CheckStateRole && index.column() == 0 && IsBranch(index)) {
            qint32 total = 0;
            qint32 checked = 0;
            CountLeaves(index, total, checked);
            return static_cast<qint32>(checked == 0 ? Qt::Unchecked : checked == total ? Qt::Checked : Qt::PartiallyChecked);
        }
        return Super::data(index, role);
    }

    Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        auto result = Super::flags(index);
        if(index.column() == 0 && IsBranch(index)) {
            result |= Qt::ItemIsUserCheckable;
            result &= ~Qt::ItemIsAutoTristate; // the state of a branch is computed here
        }
        return result;
    }

    bool setData(const QModelIndex& index, const QVariant& value, qint32 role) override
    {
        if(role == Qt::CheckStateRole && index.column() == 0 && IsBranch(index)) {
            // A partially checked branch becomes checked (the view sends Checked for it), as the web toggleNode
            QVector<QPersistentModelIndex> leaves;
            CollectLeaves(index, leaves);
            if(value.toInt() == Qt::Unchecked) {
                m_selector->setChecked(leaves, Qt::Unchecked);
                return true;
            }
            qint32 total = 0;
            qint32 checkedBefore = 0;
            CountLeaves(index, total, checkedBefore);
            m_selector->setChecked(leaves, Qt::Checked);
            qint32 checkedAfter = 0;
            total = 0;
            CountLeaves(index, total, checkedAfter);
            // The source refuses to check the rest of the leaves: the branch stays partially checked, the click unchecks it
            if(checkedAfter == checkedBefore && checkedAfter != 0) {
                m_selector->setChecked(leaves, Qt::Unchecked);
            }
            return true;
        }
        return Super::setData(index, value, role);
    }

protected:
    bool filterAcceptsRow(qint32 sourceRow, const QModelIndex& sourceParent) const override
    {
        if(m_leafFilter != nullptr) {
            const auto source = sourceModel()->index(sourceRow, 0, sourceParent);
            if(!sourceModel()->hasChildren(source) && !m_leafFilter(source)) {
                return false;
            }
        }
        if(Super::filterAcceptsRow(sourceRow, sourceParent)) {
            return true;
        }
        // The whole subtree of a matching branch is shown (the trajectories of a found well)
        for(QModelIndex parent = sourceParent; parent.isValid(); parent = parent.parent()) {
            if(Super::filterAcceptsRow(parent.row(), parent.parent())) {
                return true;
            }
        }
        return false;
    }

private:
    WidgetsDualListSelector* m_selector;
    std::function<bool (const QModelIndex&)> m_leafFilter;
};

namespace {
// The rows of the Selected list: the standard item (icon, the text elided at the left, hover by the style) and the x that
// removes the row (mdi-close, the web error color), in the place kept by the item padding-right (web.qss).
class WidgetsDualListSelectedDelegate : public QStyledItemDelegate
{
    using Super = QStyledItemDelegate;
public:
    using Super::Super;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        Super::paint(painter, option, index);
        const QRect area = closeRect(option.rect);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        QPen pen(QColor(255, 82, 82)); // the web error (#ff5252), the color of the remove icon
        pen.setWidthF(2.0);
        painter->setPen(pen);
        // mdi-close: a 14px cross in the 24px box
        const QRectF cross = QRectF(area).adjusted(5, 5, -5, -5);
        painter->drawLine(cross.topLeft(), cross.bottomRight());
        painter->drawLine(cross.topRight(), cross.bottomLeft());
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        auto result = Super::sizeHint(option, index);
        result.setHeight(qMax(result.height(), SelectedRowHeight));
        // No width of the text: the row takes the list width (QListView top-to-bottom) and the long path is elided instead of
        // a horizontal scroll bar under a cut path (DR-19); the full path is the tooltip of the row.
        result.setWidth(SelectedRowHeight);
        return result;
    }
};

QFrame* createCard(QVBoxLayout*& toolbarRow, QHBoxLayout*& toolbar, QVBoxLayout*& body)
{
    auto* card = new QFrame();
    card->setObjectName(QStringLiteral("DualListCard"));
    toolbarRow = new QVBoxLayout(card);
    toolbarRow->setContentsMargins(0, 0, 0, 0);
    toolbarRow->setSpacing(2); // the web toolbar margin-bottom 2px (ai-wrapper-bg-margin)

    auto* toolbarFrame = new QFrame();
    toolbarFrame->setObjectName(QStringLiteral("DualListToolbar"));
    toolbarFrame->setMinimumHeight(48); // ai-wrapper-bg-toolbar
    toolbar = new QHBoxLayout(toolbarFrame);
    toolbar->setContentsMargins(8, 0, 8, 0); // px-2
    toolbar->setSpacing(8);
    toolbarRow->addWidget(toolbarFrame);

    auto* bodyFrame = new QFrame();
    bodyFrame->setObjectName(QStringLiteral("DualListBody"));
    body = new QVBoxLayout(bodyFrame);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    toolbarRow->addWidget(bodyFrame, 1);
    return card;
}

QLabel* createChip(bool accent)
{
    auto* chip = new QLabel(QStringLiteral("0"));
    chip->setProperty("a_chip", true); // web.qss: v-chip size small (20px)
    // The Selected counter: the accent chip (onAccent on accent, as the Thread Targets Selected counter); the tonal warning chip
    // (orange on a light cell) was hard to read in light mode (DR2-09).
    chip->setProperty("a_accent", accent);
    chip->setAlignment(Qt::AlignCenter);
    return chip;
}
}

WidgetsDualListSelector::WidgetsDualListSelector(QWidget* parent)
    : Super(parent)
    , m_proxy(new WidgetsDualListProxyModel(this))
    , m_selectedModel(new QStandardItemModel(this))
    , m_leftTitle(new QLabel())
    , m_leafCount(createChip(false))
    , m_search(new QLineEdit())
    , m_selectAll(new QPushButton())
    , m_tree(new WidgetsTreeViewBase())
    , m_rightTitle(new QLabel())
    , m_selectedCount(createChip(true))
    , m_clear(new QPushButton())
    , m_list(new QListView())
{
    setProperty("a_dualList", true); // web.qss: the cards, the chips, the text buttons
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8); // pr-1 + pl-1 of the web columns

    // Left: the tree
    QVBoxLayout* card = nullptr;
    QHBoxLayout* toolbar = nullptr;
    QVBoxLayout* body = nullptr;
    layout->addWidget(createCard(card, toolbar, body), 1);
    m_leftTitle->setObjectName(QStringLiteral("DualListTitle"));
    toolbar->addWidget(m_leftTitle);
    m_leafCount->setObjectName(QStringLiteral("DualListShownCount"));
    toolbar->addWidget(m_leafCount);
    m_search->setObjectName(QStringLiteral("DualListSearch"));
    m_search->setProperty("a_search", true); // the filled pill of the Cloud toolbar search (widgets.qss), as in Targets / Boundaries
    m_search->setClearButtonEnabled(true);
    WidgetLineEditWrapper(m_search).AddIconAction(IconsManager::GetInstance().GetIcon(Name("Search"))); // the icon of the application (Icons::Search)
    toolbar->addWidget(m_search, 1);
    m_selectAll->setObjectName(QStringLiteral("BtnSelectAll"));
    m_selectAll->setCursor(Qt::PointingHandCursor);
    toolbar->addWidget(m_selectAll);

    m_tree->setObjectName(QStringLiteral("DualListTree"));
    m_tree->setModel(m_proxy);
    m_tree->setHeaderHidden(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setSelectionMode(QAbstractItemView::NoSelection);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setExpandsOnDoubleClick(false);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QWidget::customContextMenuRequested, this, &WidgetsDualListSelector::showContextMenu);
    body->addWidget(m_tree);
    WidgetsTableEmptyState::Attach(m_tree);

    // Right: the selected leaves
    layout->addWidget(createCard(card, toolbar, body), 1);
    m_rightTitle->setObjectName(QStringLiteral("DualListTitle"));
    toolbar->addWidget(m_rightTitle);
    m_selectedCount->setObjectName(QStringLiteral("DualListSelectedCount"));
    toolbar->addWidget(m_selectedCount);
    toolbar->addStretch(1);
    m_clear->setObjectName(QStringLiteral("BtnClearSelection"));
    m_clear->setCursor(Qt::PointingHandCursor);
    m_clear->hide();
    toolbar->addWidget(m_clear);

    m_list->setObjectName(QStringLiteral("DualListSelected"));
    m_list->setModel(m_selectedModel);
    m_list->setItemDelegate(new WidgetsDualListSelectedDelegate(m_list));
    m_list->setUniformItemSizes(true);
    m_list->setSelectionMode(QAbstractItemView::NoSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setTextElideMode(Qt::ElideMiddle); // the start (database / project) and the end (the trajectory) of the path stay
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setMouseTracking(true);
    m_list->viewport()->installEventFilter(this);
    body->addWidget(m_list);

    WidgetLabelWrapper(m_leftTitle).SetText(TR(tr("Items")));
    WidgetLabelWrapper(m_rightTitle).SetText(TR(tr("Selected")));
    WidgetAbstractButtonWrapper(m_selectAll).SetText(TR(tr("Select All")));
    WidgetAbstractButtonWrapper(m_clear).SetText(TR(tr("Clear Selection")));
    m_search->setPlaceholderText(tr("Search"));
    WidgetAbstractButtonWrapper(m_clear).SetToolTip(TR(tr("Remove all from the selection")));

    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& text) {
        m_proxy->setFilterFixedString(text.trimmed());
        m_tree->expandAll();
        updateLeafCount();
    });
    connect(m_selectAll, &QPushButton::clicked, this, [this] {
        QVector<QPersistentModelIndex> leaves;
        m_proxy->CollectLeaves(QModelIndex(), leaves);
        setChecked(leaves, Qt::Checked);
    });
    connect(m_clear, &QPushButton::clicked, this, [this] {
        setChecked(m_selected, Qt::Unchecked);
    });
    // open-on-click of the web tree: a click on a branch row opens / closes it (a click on its check box does not come here)
    connect(m_tree, &QTreeView::clicked, this, [this](const QModelIndex& index) {
        const auto first = index.siblingAtColumn(0);
        if(m_proxy->IsBranch(first)) {
            m_tree->setExpanded(first, !m_tree->isExpanded(first));
        }
    });
}

void WidgetsDualListSelector::showContextMenu(const QPoint& pos)
{
    // The project tree menu (WPSCSpaceTreeView::createExpandCollapseGroup): Expand / Collapse of the subtree of a branch.
    const auto index = m_tree->indexAt(pos).siblingAtColumn(0);
    if(!index.isValid() || !m_proxy->IsBranch(index)) {
        return;
    }
    const QPersistentModelIndex root(index);
    auto forSubtree = [this, root](bool expand) {
        QModelIndexList indexes{ root };
        while(!indexes.isEmpty()) {
            const auto current = indexes.takeLast();
            for(qint32 i = 0; i < m_proxy->rowCount(current); ++i) {
                indexes.append(m_proxy->index(i, 0, current));
            }
            m_tree->setExpanded(current, expand);
        }
    };
    QMenu menu(this);
    MenuWrapper(&menu).AddAction(tr("Expand"), [forSubtree]{ forSubtree(true); }).SetIcon("TreeExpandAllIcon");
    MenuWrapper(&menu).AddAction(tr("Collapse"), [forSubtree]{ forSubtree(false); }).SetIcon("TreeCollapseAllIcon");
    menu.exec(m_tree->viewport()->mapToGlobal(pos));
}

WidgetsDualListSelector::~WidgetsDualListSelector()
{
    for(const auto& connection : m_sourceConnections) {
        disconnect(connection);
    }
}

QSize WidgetsDualListSelector::sizeHint() const
{
    return QSize(876, 480);
}

void WidgetsDualListSelector::SetLeftTitle(const FTranslationHandler& title)
{
    WidgetLabelWrapper(m_leftTitle).SetText(title);
}

void WidgetsDualListSelector::SetRightTitle(const FTranslationHandler& title)
{
    WidgetLabelWrapper(m_rightTitle).SetText(title);
}

void WidgetsDualListSelector::SetSelectedTextHandler(const std::function<QString (const QModelIndex&)>& handler)
{
    m_selectedText = handler;
    rebuildSelection();
}

void WidgetsDualListSelector::SetLeafFilter(const std::function<bool (const QModelIndex&)>& filter)
{
    m_proxy->SetLeafFilter(filter);
    updateLeafCount();
}

void WidgetsDualListSelector::HideSelectAll()
{
    m_selectAll->hide();
}

void WidgetsDualListSelector::AddFilterCard(const FTranslationHandler& title, QWidget* view)
{
    QVBoxLayout* card = nullptr;
    QHBoxLayout* toolbar = nullptr;
    QVBoxLayout* body = nullptr;
    static_cast<QHBoxLayout*>(layout())->insertWidget(0, createCard(card, toolbar, body), 1);
    auto* titleLabel = new QLabel();
    titleLabel->setObjectName(QStringLiteral("DualListTitle"));
    WidgetLabelWrapper(titleLabel).SetText(title);
    toolbar->addWidget(titleLabel);
    toolbar->addStretch(1);
    body->addWidget(view);
}

void WidgetsDualListSelector::SetSourceModel(QAbstractItemModel* treeModel, QAbstractItemModel* selectedModel)
{
    m_source = treeModel;
    m_selectedSource = selectedModel != nullptr ? selectedModel : treeModel;
    m_proxy->setSourceModel(treeModel);
    connectSource();
    m_tree->expandAll(); // open-all of the web tree
    rebuildSelection();
}

void WidgetsDualListSelector::connectSource()
{
    for(const auto& connection : m_sourceConnections) {
        disconnect(connection);
    }
    m_sourceConnections.clear();
    if(m_source.isNull()) {
        return;
    }
    auto changed = [this] {
        if(m_bulk == 0) {
            rebuildSelection();
        }
    };
    auto structureChanged = [this, changed] {
        m_tree->expandAll();
        changed();
    };
    auto dataChanged = [changed](const QModelIndex&, const QModelIndex&, const QVector<int>& roles) {
        if(roles.isEmpty() || roles.contains(Qt::CheckStateRole) || roles.contains(Qt::DisplayRole)) {
            changed();
        }
    };
    m_sourceConnections.append(connect(m_source.data(), &QAbstractItemModel::dataChanged, this, dataChanged));
    m_sourceConnections.append(connect(m_source.data(), &QAbstractItemModel::rowsInserted, this, structureChanged));
    m_sourceConnections.append(connect(m_source.data(), &QAbstractItemModel::rowsRemoved, this, changed));
    m_sourceConnections.append(connect(m_source.data(), &QAbstractItemModel::rowsMoved, this, changed));
    m_sourceConnections.append(connect(m_source.data(), &QAbstractItemModel::modelReset, this, structureChanged));
    m_sourceConnections.append(connect(m_source.data(), &QAbstractItemModel::layoutChanged, this, changed));
    if(m_selectedSource.isNull() || m_selectedSource == m_source) {
        return;
    }
    m_sourceConnections.append(connect(m_selectedSource.data(), &QAbstractItemModel::dataChanged, this, dataChanged));
    m_sourceConnections.append(connect(m_selectedSource.data(), &QAbstractItemModel::rowsInserted, this, changed));
    m_sourceConnections.append(connect(m_selectedSource.data(), &QAbstractItemModel::rowsRemoved, this, changed));
    m_sourceConnections.append(connect(m_selectedSource.data(), &QAbstractItemModel::rowsMoved, this, changed));
    m_sourceConnections.append(connect(m_selectedSource.data(), &QAbstractItemModel::modelReset, this, changed));
    m_sourceConnections.append(connect(m_selectedSource.data(), &QAbstractItemModel::layoutChanged, this, changed));
}

void WidgetsDualListSelector::beginBulk()
{
    ++m_bulk;
}

void WidgetsDualListSelector::endBulk()
{
    Q_ASSERT(m_bulk > 0);
    if(--m_bulk == 0) {
        rebuildSelection();
    }
}

void WidgetsDualListSelector::setChecked(const QVector<QPersistentModelIndex>& indexes, Qt::CheckState state)
{
    if(m_source.isNull()) {
        return;
    }
    const auto copy = indexes; // indexes may be m_selected, rebuilt by the changes
    beginBulk();
    for(const auto& index : copy) {
        if(index.isValid() && index.data(Qt::CheckStateRole).toInt() != state) {
            // The index is of the tree or of the Selected list: each one is changed through its own model
            const_cast<QAbstractItemModel*>(index.model())->setData(index, static_cast<qint32>(state), Qt::CheckStateRole);
        }
    }
    endBulk();
}

QString WidgetsDualListSelector::selectedText(const QModelIndex& sourceIndex) const
{
    if(m_selectedText != nullptr) {
        return m_selectedText(sourceIndex);
    }
    QStringList path;
    for(QModelIndex index = sourceIndex; index.isValid(); index = index.parent()) {
        path.prepend(index.siblingAtColumn(0).data().toString());
    }
    return path.join(QStringLiteral(" / "));
}

void WidgetsDualListSelector::rebuildSelection()
{
    m_selected.clear();
    if(!m_selectedSource.isNull()) {
        // All checked leaves, the search and the filters of the tree do not hide them
        std::function<void (const QModelIndex&)> collect = [this, &collect](const QModelIndex& parent) {
            for(qint32 row = 0; row < m_selectedSource->rowCount(parent); ++row) {
                const auto child = m_selectedSource->index(row, 0, parent);
                if(m_selectedSource->hasChildren(child)) {
                    collect(child);
                } else if(child.data(Qt::CheckStateRole).toInt() == Qt::Checked) {
                    m_selected.append(child);
                }
            }
        };
        collect(QModelIndex());
    }

    m_selectedModel->clear();
    for(const auto& index : qAsConst(m_selected)) {
        const auto text = selectedText(index);
        auto* item = new QStandardItem(index.data(Qt::DecorationRole).value<QIcon>(), text);
        item->setToolTip(text);
        item->setEditable(false);
        m_selectedModel->appendRow(item);
    }
    SelectedCount = m_selected.size();
    m_selectedCount->setText(QString::number(m_selected.size()));
    m_clear->setVisible(!m_selected.isEmpty());
    updateLeafCount();
    m_tree->viewport()->update(); // the states of the branches
}

void WidgetsDualListSelector::updateLeafCount()
{
    qint32 total = 0;
    qint32 checked = 0;
    m_proxy->CountLeaves(QModelIndex(), total, checked);
    m_leafCount->setText(QString::number(total));
    m_selectAll->setEnabled(total != checked);
}

QList<QModelIndex> WidgetsDualListSelector::SelectedIndexes() const
{
    QList<QModelIndex> result;
    for(const auto& index : m_selected) {
        if(index.isValid()) {
            result.append(index);
        }
    }
    return result;
}

bool WidgetsDualListSelector::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == m_list->viewport()) {
        switch(event->type()) {
        case QEvent::MouseMove: {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            const auto index = m_list->indexAt(mouseEvent->pos());
            const bool overClose = index.isValid() && closeRect(m_list->visualRect(index)).contains(mouseEvent->pos());
            m_list->viewport()->setCursor(overClose ? Qt::PointingHandCursor : Qt::ArrowCursor);
            break;
        }
        case QEvent::MouseButtonRelease: {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            const auto index = m_list->indexAt(mouseEvent->pos());
            if(mouseEvent->button() == Qt::LeftButton && index.isValid() && index.row() < m_selected.size()
                    && closeRect(m_list->visualRect(index)).contains(mouseEvent->pos())) {
                setChecked({ m_selected.at(index.row()) }, Qt::Unchecked); // "Remove from selection"
                return true;
            }
            break;
        }
        default:
            break;
        }
    }
    return Super::eventFilter(watched, event);
}
