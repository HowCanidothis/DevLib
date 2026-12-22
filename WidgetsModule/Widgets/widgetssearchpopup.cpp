#include "widgetssearchpopup.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCursor>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QScrollBar>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QStyle>
#include <QVBoxLayout>
#include <QWidgetAction>

#include <WidgetsModule/internal.hpp>

namespace {
const qint32 MaxListHeight = 300; // Cloud: listMaxHeight 300 (SelectWithSearch/selectWithSearchPanel.ts:63)
const qint32 AnchorGap = 2;       // Cloud: the menu offset 2px under the button (SelectWithSearch/Desktop.vue:92)
const qint32 Gap = 8;             // Cloud: the Search field margins mx-2 and the list padding pa-2 (SelectWithSearchPanel.vue:6,102)
const qint32 RowHeight = 48;      // Cloud: the list item height 48 (SelectWithSearch/SelectWithSearchPanel.vue:286, Vuetify v-list-item)
const int ItemIndexRole = Qt::UserRole + 1;
}

WidgetsSearchPopup::WidgetsSearchPopup(QAbstractButton* anchor, const FItems& items, const FSelected& onSelected)
    : m_anchor(anchor)
    , m_menu(MenuWrapper::CreatePreventedFromClosingMenu(QString(), anchor))
    , m_search(new QLineEdit())
    , m_view(new WidgetsStyledTreeView())
    , m_model(new QStandardItemModel(this))
    , m_filter(new QSortFilterProxyModel(this))
    , m_items(items)
    , m_onSelected(onSelected)
    , m_blockReopen(false)
{
    Q_ASSERT(anchor != nullptr && items != nullptr && onSelected != nullptr);
    setObjectName(QStringLiteral("SearchPopup"));
    setAutoFillBackground(false); // the menu draws the background and the rounded corners

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Gap);

    // Cloud: "Search" with the magnifier and the clear button (SelectWithSearchPanel.vue:14,17,18)
    m_search->setObjectName(QStringLiteral("SearchPopupEdit"));
    m_search->setPlaceholderText(QObject::tr("Search"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(IconsManager::GetInstance().GetIcon(Name("Search")), QLineEdit::LeadingPosition);
    m_search->installEventFilter(this); // the arrows and Enter choose a row (SelectWithSearchPanel.vue:19-21)
    layout->addWidget(m_search);

    m_filter->setSourceModel(m_model);
    m_filter->setFilterCaseSensitivity(Qt::CaseInsensitive);

    m_view->setObjectName(QStringLiteral("SearchPopupList"));
    m_view->setFrameShape(QFrame::NoFrame);
    m_view->setHeaderHidden(true);
    m_view->setRootIsDecorated(false);
    m_view->setUniformRowHeights(true);
    m_view->setSelectionMode(QAbstractItemView::NoSelection);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_view->setFocusPolicy(Qt::NoFocus); // the typing stays in the Search field
    m_view->setMouseTracking(true);      // the hover highlight of the rows
    m_view->setModel(m_filter);
    auto* delegate = new WidgetsStyledTreeDelegate(m_view);
    delegate->ExpandedIsOpen = false;
    delegate->IsOpenRow = [this](const QModelIndex& index) {
        return m_keyboardRow.isValid() && index.row() == m_keyboardRow.row();
    };
    m_view->setItemDelegate(delegate);
    layout->addWidget(m_view, 1);

    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& text) {
        m_keyboardRow = QPersistentModelIndex();
        m_filter->setFilterFixedString(text.trimmed());
        m_view->viewport()->update();
    });
    connect(m_view, &QAbstractItemView::clicked, this, [this](const QModelIndex& index) {
        select(index);
    });

    auto* action = new QWidgetAction(m_menu);
    action->setDefaultWidget(this);
    m_menu->addAction(action);
    connect(m_menu, &QMenu::aboutToHide, this, [this] {
        // A press on the anchor closes the popup and its click would show it again: that click is skipped
        m_blockReopen = !m_anchor.isNull() && QApplication::mouseButtons().testFlag(Qt::LeftButton)
                        && m_anchor->rect().contains(m_anchor->mapFromGlobal(QCursor::pos()));
    });
}

void WidgetsSearchPopup::Show()
{
    if(m_blockReopen) {
        m_blockReopen = false;
        return;
    }
    if(m_anchor.isNull() || m_menu->isVisible()) {
        return;
    }
    rebuild();
    fit();
    m_menu->popup(m_anchor->mapToGlobal(QPoint(0, m_anchor->height() + AnchorGap)));
    // Cloud: the Search field takes the focus when the menu is open (SelectWithSearch/Desktop.vue:7)
    QMetaObject::invokeMethod(this, [this] {
        m_search->setFocus(Qt::PopupFocusReason);
    }, Qt::QueuedConnection);
}

void WidgetsSearchPopup::rebuild()
{
    m_keyboardRow = QPersistentModelIndex();
    m_search->clear(); // Cloud: the search is reset when the menu is closed (SelectWithSearch/Desktop.vue:8)
    m_model->clear();
    const QStringList names = m_items();
    for(qint32 i = 0; i < names.size(); ++i) {
        auto* item = new QStandardItem(names.at(i));
        item->setEditable(false);
        item->setData(i, ItemIndexRole);
        m_model->appendRow(item);
    }
}

void WidgetsSearchPopup::fit()
{
    // The list shows every row up to MaxListHeight and scrolls past it; the popup is not narrower than the anchor
    m_view->ensurePolished();
    m_view->SetRowHeight(RowHeight);
    const qint32 rows = m_model->rowCount();
    qint32 rowHeight = m_view->GetRowHeight();
    if(rowHeight <= 0) {
        rowHeight = m_view->fontMetrics().height() + Gap * 2;
    }
    const qint32 listHeight = qMin(MaxListHeight, rows * rowHeight + 2 * m_view->frameWidth());
    qint32 textWidth = 0;
    for(qint32 row = 0; row < rows; ++row) {
        textWidth = qMax(textWidth, m_view->fontMetrics().horizontalAdvance(m_model->item(row)->text()));
    }
    qint32 width = textWidth + 4 * Gap; // the text inset inside the row highlight and the list padding
    if(rows * rowHeight > MaxListHeight) {
        width += m_view->verticalScrollBar()->sizeHint().width();
    }
    // Cloud sets no minWidth (selectWithSearchPanel.ts:45-47): the menu is as wide as its content, at least the activator
    width = qMax(width, m_anchor->width());
    m_view->setFixedHeight(listHeight);
    m_search->ensurePolished();
    const qint32 height = m_search->sizeHint().height() + Gap + listHeight;
    setFixedSize(width, height);

    // The menu around: its frame and padding (QSS QMenu) are added, as the Dashboard templates popup does
    m_menu->ensurePolished();
    const QMargins margins = m_menu->contentsMargins();
    const qint32 panel = m_menu->style()->pixelMetric(QStyle::PM_MenuPanelWidth, nullptr, m_menu);
    const qint32 hMargin = m_menu->style()->pixelMetric(QStyle::PM_MenuHMargin, nullptr, m_menu);
    const qint32 vMargin = m_menu->style()->pixelMetric(QStyle::PM_MenuVMargin, nullptr, m_menu);
    m_menu->setFixedSize(width + margins.left() + margins.right() + 2 * (panel + hMargin),
                         height + margins.top() + margins.bottom() + 2 * (panel + vMargin));
}

void WidgetsSearchPopup::moveKeyboardRow(qint32 step)
{
    const qint32 rows = m_filter->rowCount();
    if(rows == 0) {
        return;
    }
    const qint32 current = m_keyboardRow.isValid() ? m_keyboardRow.row() : -1;
    const qint32 row = current < 0 ? (step > 0 ? 0 : rows - 1) : (current + step + rows) % rows;
    m_keyboardRow = QPersistentModelIndex(m_filter->index(row, 0));
    m_view->scrollTo(m_filter->index(row, 0));
    m_view->viewport()->update();
}

void WidgetsSearchPopup::select(const QModelIndex& index)
{
    if(!index.isValid()) {
        return;
    }
    const qint32 item = index.data(ItemIndexRole).toInt();
    m_onSelected(item);
}

bool WidgetsSearchPopup::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == m_search && event->type() == QEvent::KeyPress) {
        switch(static_cast<QKeyEvent*>(event)->key()) {
        case Qt::Key_Down:
            moveKeyboardRow(1);
            return true;
        case Qt::Key_Up:
            moveKeyboardRow(-1);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter: {
            // Cloud: Enter takes the chosen row, or the only row the search left (SelectWithSearchPanel.vue:389-397)
            QModelIndex index = m_keyboardRow;
            if(!index.isValid() && m_filter->rowCount() == 1) {
                index = m_filter->index(0, 0);
            }
            select(index);
            return true;
        }
        default:
            break;
        }
    }
    return Super::eventFilter(watched, event);
}
