#ifndef WIDGETSTREEVIEWBASE_H
#define WIDGETSTREEVIEWBASE_H

#include <QAccessible>
#include <QTreeView>

// Base of every tree view of the project (WidgetsObserver asserts it in debug).
// QAccessibleTree (Qt 5.15) reads the view items without running the delayed items layout. After a model change they keep
// indexes into freed model data (QSortFilterProxyModel mappings) until the layout timer fires (never for a hidden view, the
// timer lays out visible views only), and a UI Automation query crashes on them. So while accessibility is active
// (UI Automation clients, screen readers, autotests) the items are laid out at once after a model change and when it gets active.
class WidgetsTreeViewBase : public QTreeView, private QAccessible::ActivationObserver
{
    Q_OBJECT
    using Super = QTreeView;

public:
    explicit WidgetsTreeViewBase(QWidget* parent = nullptr);
    ~WidgetsTreeViewBase() override;

    void setModel(QAbstractItemModel* model) override;

private:
    void accessibilityActiveChanged(bool active) override;
    void updateAccessibleLayout();

    QVector<QMetaObject::Connection> m_modelConnections;
};

#endif // WIDGETSTREEVIEWBASE_H
