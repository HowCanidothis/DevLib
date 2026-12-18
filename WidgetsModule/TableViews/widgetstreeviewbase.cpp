#include "widgetstreeviewbase.h"

WidgetsTreeViewBase::WidgetsTreeViewBase(QWidget* parent)
    : Super(parent)
{
    QAccessible::installActivationObserver(this);
}

WidgetsTreeViewBase::~WidgetsTreeViewBase()
{
    QAccessible::removeActivationObserver(this);
}

void WidgetsTreeViewBase::setModel(QAbstractItemModel* model)
{
    Super::setModel(model);

    for(const auto& connection : m_modelConnections) {
        disconnect(connection);
    }
    m_modelConnections.clear();
    if(model == nullptr) {
        return;
    }
    auto relayout = [this]{
        if(QAccessible::isActive()) {
            updateAccessibleLayout();
        }
    };
    // After the view own handlers (connected by Super::setModel)
    m_modelConnections = {
        connect(model, &QAbstractItemModel::rowsInserted, this, relayout),
        connect(model, &QAbstractItemModel::rowsRemoved, this, relayout),
        connect(model, &QAbstractItemModel::rowsMoved, this, relayout),
        connect(model, &QAbstractItemModel::columnsInserted, this, relayout),
        connect(model, &QAbstractItemModel::columnsRemoved, this, relayout),
        connect(model, &QAbstractItemModel::layoutChanged, this, relayout),
        connect(model, &QAbstractItemModel::modelReset, this, relayout),
    };
}

void WidgetsTreeViewBase::accessibilityActiveChanged(bool active)
{
    if(active && model() != nullptr) {
        updateAccessibleLayout();
    }
}

void WidgetsTreeViewBase::updateAccessibleLayout()
{
    doItemsLayout();
    // The accessible cells cached by the old layout go too
    QAccessibleTableModelChangeEvent event(this, QAccessibleTableModelChangeEvent::ModelReset);
    QAccessible::updateAccessibility(&event);
}
