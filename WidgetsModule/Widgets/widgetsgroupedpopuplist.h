#ifndef WIDGETSGROUPEDPOPUPLIST_H
#define WIDGETSGROUPEDPOPUPLIST_H

#include <QWidget>
#include <QVector>

#include <SharedModule/dispatcher.h>

#include "widgetspopuplistitem.h"

class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;

// Grouped list for a popup: search by Title, groups by Group (order of first appearance),
// star / pin / ⋮ on the row, Create New footer. Button state is driven only by the model.
// Outward - dispatchers, no Qt signals. The model is held by SharedPointer (external owner).
class WidgetsGroupedPopupList : public QWidget
{
    Q_OBJECT
    using Super = QWidget;

public:
    WidgetsGroupedPopupList(const WidgetsPopupListItemModelPtr& model, QWidget* parent = nullptr);
    ~WidgetsGroupedPopupList() override = default;

    // Create New footer: hide if creation is not provided here (e.g. a detached area).
    void SetCreateNewVisible(bool visible);

    CommonDispatcher<const Name&> OnItemSelected;     // click on Title, only for Enabled rows
    CommonDispatcher<const Name&> OnFavoriteToggled;  // click on the star (BtnFavorite)
    CommonDispatcher<const Name&> OnPinToggled;       // click on BtnPin
    CommonDispatcher<const Name&> OnMoreRequested;    // click on BtnMore
    CommonDispatcher<> OnCreateNewRequested;          // click on BtnCreateNew

private:
    struct RowWidgets
    {
        WidgetsPopupListItem Item;  // row snapshot, the widget is drawn from it
        qint32 ModelRow = -1;
        qint32 GroupIndex = -1;
        QFrame* Widget = nullptr;
        QPushButton* Title = nullptr;
        QPushButton* Favorite = nullptr;
        QPushButton* Pin = nullptr;
        QPushButton* More = nullptr;
    };

    struct GroupWidgets
    {
        QString Title;
        QLabel* Header = nullptr;   // nullptr for an empty Group: rows without a header
    };

    void onAboutToRemoveRows(qint32 first, qint32 last);
    void onRowsChanged(qint32 index, qint32 count);
    void rebuild();
    void rebuildFrom(const WidgetsPopupListItemContainer& items);
    void clearContent();
    RowWidgets createRow(const WidgetsPopupListItem& item, qint32 modelRow, qint32 groupIndex);
    void applyItem(RowWidgets& row, const WidgetsPopupListItem& item);
    void applyFilter();
    RowWidgets* findRowById(const Name& id);
    RowWidgets* findRowByModelRow(qint32 modelRow);

private:
    WidgetsPopupListItemModelPtr m_model;
    QLineEdit* m_search;
    QScrollArea* m_scroll;
    QWidget* m_content;
    QPushButton* m_createNew;
    QVector<RowWidgets> m_rows;     // in display order (by groups)
    QVector<GroupWidgets> m_groups;
    DispatcherConnectionsSafe m_connections; // last: lambdas refer to the members above
};

#endif // WIDGETSGROUPEDPOPUPLIST_H
