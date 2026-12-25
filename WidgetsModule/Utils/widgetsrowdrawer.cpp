#include "widgetsrowdrawer.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QTimer>

namespace
{
// An open overlay drawer lies over the table with its scrim, the second press of a double click would not reach the cell: an
// editable cell waits for it
constexpr int EditDelayMs = 250;

bool hasEditor(const QAbstractItemView* view)
{
    const auto* focused = QApplication::focusWidget();
    return focused != nullptr && focused != view->viewport() && view->viewport()->isAncestorOf(focused);
}
}

void WidgetsRowDrawer::OpenOnRowClick(QAbstractItemView* view, LocalPropertyBool* expanded, const std::function<bool ()>& hasRecord)
{
    Q_ASSERT(view != nullptr && expanded != nullptr && hasRecord != nullptr);
    auto* delay = new QTimer(view);
    delay->setSingleShot(true);
    QObject::connect(delay, &QTimer::timeout, view, [view, expanded, hasRecord]{
        if(view->isVisible() && !hasEditor(view) && hasRecord()) {
            *expanded = true;
        }
    });
    QObject::connect(view, &QAbstractItemView::clicked, view, [view, delay](const QModelIndex& index) {
        if(QApplication::keyboardModifiers() & (Qt::ControlModifier | Qt::ShiftModifier)) {
            delay->stop(); // several rows are being selected
            return;
        }
        const bool editable = view->editTriggers().testFlag(QAbstractItemView::DoubleClicked) && index.flags().testFlag(Qt::ItemIsEditable);
        delay->start(editable ? EditDelayMs : 0);
    });
    QObject::connect(view, &QAbstractItemView::doubleClicked, delay, &QTimer::stop);
}
