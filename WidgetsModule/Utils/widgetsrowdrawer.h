#ifndef WIDGETSROWDRAWER_H
#define WIDGETSROWDRAWER_H

#include <functional>

#include <PropertiesModule/internal.hpp>

class QAbstractItemView;

// The drawer with the details of a table row (the BHA and casing summaries, the BHA, the mud reports, the inventory, the
// catalog): as on Cloud it is closed at first and a click on a row opens it, the gear only shows and toggles its state. The
// selection itself (the keyboard, the page opening) does not open it.
class WidgetsRowDrawer
{
public:
    // expanded - the open state returned by the binding of the gear; hasRecord - the drawer has a row to show
    static void OpenOnRowClick(QAbstractItemView* view, LocalPropertyBool* expanded, const std::function<bool ()>& hasRecord);
};

#endif // WIDGETSROWDRAWER_H
