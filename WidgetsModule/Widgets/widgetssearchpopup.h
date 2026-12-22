#ifndef WIDGETSSEARCHPOPUP_H
#define WIDGETSSEARCHPOPUP_H

#include <functional>

#include <QPersistentModelIndex>
#include <QPointer>
#include <QStringList>
#include <QWidget>

class QAbstractButton;
class QLineEdit;
class QMenu;
class QSortFilterProxyModel;
class QStandardItemModel;
class WidgetsStyledTreeView;

// The "+ Add items" popup of Cloud (SelectWithSearch of the BHA / casing component tables, AddEquipmentComponent.vue): a Search
// field over the list of the item types, under the Add button of a view header. A click on a row, Enter on the row chosen by the
// arrows or Enter with one row left by the search gives the index of the item; the popup stays open to add several items in a
// row (Cloud: close-on-select false). The list is asked from items on every show (the current language and types).
//   auto* popup = new WidgetsSearchPopup(ui->BtnAddItem, [] { return names; }, [](qint32 index) { ... });
//   the click on the button (also its click() from the empty state "+ Add Item") calls popup->Show()
// Lives in a menu owned by the anchor button. Looks: the menu and the WidgetsStyledTreeView rules of the theme (QMenu ...).
class WidgetsSearchPopup : public QWidget
{
    using Super = QWidget;
public:
    using FItems = std::function<QStringList ()>;
    using FSelected = std::function<void (qint32 index)>;

    WidgetsSearchPopup(QAbstractButton* anchor, const FItems& items, const FSelected& onSelected);

    // Under the anchor button, whoever asks (the header button or the empty state button that repeats it). The click on the
    // anchor that closes the open popup does not open it again.
    void Show();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void rebuild();
    void fit();
    void moveKeyboardRow(qint32 step);
    void select(const QModelIndex& index);

    QPointer<QAbstractButton> m_anchor;
    QMenu* m_menu;
    QLineEdit* m_search;
    WidgetsStyledTreeView* m_view;
    QStandardItemModel* m_model;
    QSortFilterProxyModel* m_filter;
    FItems m_items;
    FSelected m_onSelected;
    QPersistentModelIndex m_keyboardRow; // the row chosen by the arrows (drawn as the open row)
    bool m_blockReopen;
};

#endif // WIDGETSSEARCHPOPUP_H
