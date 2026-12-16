#include <QPropertyAnimation>
#include <functional>
#include "widgetstoolbar.h"
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QAbstractButton>
#include <QPointer>
#include <QLabel>
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include "WidgetsModule/Widgets/widgetsdrawer.h"
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QLineEdit>

#include <WidgetsModule/internal.hpp>

WidgetsToolBar::WidgetsToolBar(QWidget* parent, Qt::Orientation orientation)
    : Super(parent)
    , Expanded(nullptr)
{
    switch(orientation){
    case Qt::Vertical: m_layout = new QVBoxLayout(this); m_buttonsOrientation = Qt::Horizontal; break;
    case Qt::Horizontal: m_layout = new QHBoxLayout(this); m_buttonsOrientation = Qt::Vertical; break;
    }

    m_layout->setSpacing(0);
    m_layout->setContentsMargins(0, 0, 0, 0);
    raise();
}

void WidgetsToolBar::SetTarget(QWidget* target, QuadTreeF::BoundingRect_Location location)
{
    WidgetWrapper(this).ConnectVisibilityFrom(CDL, target);
    WidgetWrapper(this).LocateToParent(DescWidgetsLocationAttachmentParams(location)
                                       .SetRelativeParent(target)
                                       .SetDelay(0));
}

ComponentPlacer* WidgetsToolBar::GetComponentPlacer() const
{
    return WidgetWrapper(const_cast<WidgetsToolBar*>(this)).Location()->GetComponentPlacer();
}

QPushButton* WidgetsToolBar::CreateDrawerButton(QWidget* drawer, qint32 drawerSize)
{
    QString buttonObjectName;
    if(m_buttonsOrientation == Qt::Horizontal) {
        if(GetComponentPlacer()->Location.Native() & QuadTreeF::LeftLessZero) {
            buttonObjectName = "btnDrawer";
        } else {
            buttonObjectName = "btnDrawerM";
        }
    } else {
        if(GetComponentPlacer()->Location.Native() & QuadTreeF::TopLessZero) {
            buttonObjectName = "btnDrawerVertical";
        } else {
            buttonObjectName = "btnDrawerVerticalM";
        }
    }
    auto* result = CreateButton(buttonObjectName);
    auto forceExpanded = ::make_shared<bool>(false);
    WidgetAbstractButtonWrapper(result).SetOnClicked([forceExpanded, result, this]{
        *forceExpanded = WidgetAbstractButtonWrapper(result).WidgetChecked();
        *Expanded = *forceExpanded;
    });
    Expanded = &WidgetWrapper(drawer).WidgetCollapsing(m_buttonsOrientation, drawerSize);
    Expanded->SetValidator([forceExpanded](bool expanded){
        return *forceExpanded ? true : expanded;
    });
    WidgetAbstractButtonWrapper(result).WidgetChecked().ConnectFrom(CDL, *Expanded);
    Expanded->OnChanged.ConnectAndCall(CONNECTION_DEBUG_LOCATION, [this, result]{
        result->setProperty("isOpen", Expanded->Native());
        WidgetWrapper(result).UpdateStyle();
    });
    return result;
}

QPushButton* WidgetsToolBar::CreateButton(const QString& objectName)
{
    auto* result = new QPushButton();
    result->setObjectName(objectName);
    result->setCheckable(true);
    result->setChecked(true);
    m_layout->addWidget(result);
    return result;
}

qint32 WidgetsDrawerWidth()
{
    return SharedSettings::GetInstance().MetricSettings.DrawerWidth;
}

namespace {
bool isDrawerField(QWidget* widget)
{
    if(widget == nullptr) {
        return false;
    }
    if(qobject_cast<QAbstractSpinBox*>(widget) || qobject_cast<QLineEdit*>(widget) || qobject_cast<QComboBox*>(widget)) {
        return true;
    }
    // A container of a field (a spin box with a unit selector, etc.)
    return widget->layout() != nullptr && (widget->findChild<QAbstractSpinBox*>() != nullptr || widget->findChild<QLineEdit*>() != nullptr
                                           || widget->findChild<QComboBox*>() != nullptr);
}

void stackGrid(QGridLayout* grid)
{
    struct Cell { QLayoutItem* Item; qint32 Row, Column, RowSpan, ColumnSpan; };
    QVector<Cell> cells;
    const qint32 columns = std::max(1, grid->columnCount());
    for(qint32 i = grid->count() - 1; i >= 0; --i) {
        Cell cell;
        grid->getItemPosition(i, &cell.Row, &cell.Column, &cell.RowSpan, &cell.ColumnSpan);
        cell.Item = grid->takeAt(i);
        cells.append(cell);
    }
    std::stable_sort(cells.begin(), cells.end(), [](const Cell& f, const Cell& s){
        return f.Row != s.Row ? f.Row < s.Row : f.Column < s.Column;
    });
    qint32 row = 0;
    for(qint32 i = 0; i < cells.size();) {
        qint32 end = i;
        while(end < cells.size() && cells.at(end).Row == cells.at(i).Row) {
            ++end;
        }
        QWidget* first = end - i == 2 ? cells.at(i).Item->widget() : nullptr;
        auto* label = qobject_cast<QLabel*>(first);
        if(label != nullptr && cells.at(i).Column == 0 && isDrawerField(cells.at(i + 1).Item->widget())) {
            label->setProperty("a_label", true); // web.qss: the small caption above the value
            label->style()->unpolish(label); // a polished label keeps the rules matched without the property
            label->style()->polish(label);
            grid->addItem(cells.at(i).Item, row++, 0, 1, columns);
            grid->addItem(cells.at(i + 1).Item, row++, 0, 1, columns);
        } else {
            for(qint32 j = i; j < end; ++j) {
                const Cell& cell = cells.at(j);
                grid->addItem(cell.Item, row, cell.Column, cell.RowSpan, cell.ColumnSpan);
            }
            ++row;
        }
        i = end;
    }
}
}

void WidgetsToolBar::StackDrawerFields(QWidget* drawer)
{
    Q_ASSERT(drawer != nullptr);
    for(auto* grid : drawer->findChildren<QGridLayout*>()) {
        stackGrid(grid);
        // The web drawer: the rows from the drawer padding (12px, drawer.qss), switch rows (40px) side by side, a caption on
        // its field; the 8px after a field - its margin (web.qss).
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setVerticalSpacing(0);
        // A switch with its field stays one row (the web "CtC Limit [x] | 150"): the field in the right half of the drawer.
        if(grid->columnCount() >= 2) {
            grid->setColumnStretch(0, 1);
            grid->setColumnStretch(grid->columnCount() - 1, 1);
        }
    }
    // The rows touch each other: the gaps are their margins (web.qss: the title row mb-2, the switch rows, the fields).
    if(auto* top = qobject_cast<QBoxLayout*>(drawer->layout())) {
        top->setContentsMargins(0, 0, 0, 0);
        top->setSpacing(0);
    }
    for(auto* box : drawer->findChildren<QBoxLayout*>()) {
        for(qint32 i = 0; i < box->count(); ++i) {
            QWidget* widget = box->itemAt(i)->widget();
            if(widget != nullptr && widget->property("Title").toBool()) {
                box->setContentsMargins(0, 0, 0, 0);
                break;
            }
        }
    }
    // Layout components (WidgetsDoubleSpinBoxLayout, WidgetsComboBoxLayout, ...): a plain one - the title above the editor
    // ("Well Count" over its value); a checkable one stays a row - the switch with its title on the left, the editor in the
    // right half (the web "SF Limit [x] | 5").
    for(auto* component : drawer->findChildren<QFrame*>()) {
        const QString className = QString::fromLatin1(component->metaObject()->className());
        if(!className.startsWith(QStringLiteral("Widgets")) || !className.endsWith(QStringLiteral("Layout"))
           || component->metaObject()->indexOfProperty("orientation") < 0) {
            continue;
        }
        if(component->property("checkable").toBool()) {
            component->setProperty("orientation", QVariant::fromValue(Qt::Horizontal)); // the component default is a column
            if(auto* row = qobject_cast<QBoxLayout*>(component->layout())) {
                for(qint32 i = 0; i < row->count(); ++i) {
                    row->setStretch(i, 1);
                }
            }
        } else {
            component->setProperty("orientation", QVariant::fromValue(Qt::Vertical));
        }
    }
}

// The web settings drawers (WidgetTemplate.vue): closed at first, opening one closes all the others
// (CLOSE_ALL_DRAWERS_WITH_SETTINGS). The registry of the bound drawers, guarded: a drawer dies with its view.
namespace {
struct BoundDrawer
{
    QPointer<QWidget> Drawer;
    LocalPropertyBool* Expanded; // lives with the drawer (WidgetCollapsing)
    std::function<void()> Close; // unchecks the gear and closes the drawer (the "wanted open" flag too)
};
QVector<BoundDrawer>& boundDrawers()
{
    static QVector<BoundDrawer> result;
    return result;
}
// Closed at first without the closing animation (WidgetCollapsing animates the size)
void finishDrawerAnimations(QWidget* drawer)
{
    for(auto* animation : drawer->findChildren<QPropertyAnimation*>(QString(), Qt::FindDirectChildrenOnly)) {
        animation->setCurrentTime(animation->duration());
    }
}
void closeOtherDrawers(const QWidget* opened)
{
    auto& drawers = boundDrawers();
    for(auto it = drawers.begin(); it != drawers.end();) {
        if(it->Drawer.isNull()) {
            it = drawers.erase(it);
            continue;
        }
        if(it->Drawer.data() != opened && *it->Expanded) {
            it->Close();
        }
        ++it;
    }
}
}

LocalPropertyBool* WidgetsToolBar::BindDrawerButton(QAbstractButton* button, QWidget* drawer, qint32 drawerSize, DrawerCloseMode mode)
{
    Q_ASSERT(button != nullptr);
    Q_ASSERT(drawer != nullptr);
    WidgetAbstractButtonWrapper buttonWrapper(button);
    button->setCheckable(true);
    drawer->setProperty("a_drawer", true); // drawer.qss: the shared look of side drawers
    drawer->setAttribute(Qt::WA_StyledBackground); // a QWidget subclass paints the QSS background and border only with it
    // The drawer is built already: its polished children keep the rules matched without a_drawer (Qt caches them per widget).
    // Only plain controls are repolished (switches, titles, separators): the whole subtree (GL / QML views) crashes on it.
    for(auto* child : drawer->findChildren<QWidget*>()) {
        if(qobject_cast<QAbstractButton*>(child) || qobject_cast<QLabel*>(child) || (qobject_cast<QFrame*>(child) && !qobject_cast<QAbstractScrollArea*>(child))) {
            child->style()->unpolish(child);
            child->style()->polish(child);
            child->updateGeometry();
            child->update();
        }
    }
    if(mode == DrawerCloseMode::Independent) {
        // Gear is the "wanted open" flag; the close button only hides the panel and does not touch the gear.
        auto* independentExpanded = &WidgetWrapper(drawer).WidgetCollapsing(Qt::Horizontal, drawerSize);
        buttonWrapper.SetOnClicked([button, independentExpanded, drawer]{
            if(button->isChecked()) {
                closeOtherDrawers(drawer);
            }
            *independentExpanded = button->isChecked();
        });
        button->setChecked(false);
        *independentExpanded = false;
        finishDrawerAnimations(drawer);
        QPointer<QAbstractButton> guardedButton(button);
        boundDrawers().append({ drawer, independentExpanded, [guardedButton, independentExpanded]{
            if(!guardedButton.isNull()) {
                guardedButton->setChecked(false);
            }
            *independentExpanded = false;
        } });
        return independentExpanded;
    }
    auto forceExpanded = ::make_shared<bool>(false);
    auto* expanded = &WidgetWrapper(drawer).WidgetCollapsing(Qt::Horizontal, drawerSize);
    buttonWrapper.SetOnClicked([forceExpanded, buttonWrapper, expanded, drawer]{
        *forceExpanded = buttonWrapper.WidgetChecked();
        if(*forceExpanded) {
            closeOtherDrawers(drawer);
        }
        *expanded = *forceExpanded;
    });
    expanded->SetValidator([forceExpanded](bool value){
        return *forceExpanded ? true : value;
    });
    *expanded = false; // closed at first, as on the web
    finishDrawerAnimations(drawer);
    buttonWrapper.WidgetChecked().ConnectFrom(CDL, *expanded);
    QPointer<QAbstractButton> guardedButton(button);
    boundDrawers().append({ drawer, expanded, [guardedButton, forceExpanded, expanded]{
        *forceExpanded = false;
        if(!guardedButton.isNull()) {
            guardedButton->setChecked(false);
        }
        *expanded = false;
    } });
    return expanded;
}

void WidgetsToolBar::CreateDrawerCloseButton(QWidget* drawer, QAbstractButton* toggleButton, LocalPropertyBool* independentExpanded)
{
    Q_ASSERT(drawer != nullptr);
    Q_ASSERT(toggleButton != nullptr);
    QPointer<QAbstractButton> toggle(toggleButton);
    auto closeHandler = [toggle, independentExpanded]{
        if(independentExpanded != nullptr) {
            *independentExpanded = false;
            return;
        }
        if(toggle != nullptr && toggle->isChecked()) {
            toggle->click();
        }
    };
    // The common drawer has its close button in the title row.
    if(auto* commonDrawer = qobject_cast<WidgetsDrawer*>(drawer)) {
        commonDrawer->SetCloseHandler(closeHandler);
        return;
    }
    WidgetPushButtonWrapper closeButton(new QPushButton(drawer));
    closeButton->setObjectName("BtnCloseMinor"); // close image: widgets.qss
    closeButton.SetControl(ButtonRole::Icon);
    closeButton.LocateToParent(DescWidgetsLocationAttachmentParams(QuadTreeF::Location_TopRight).SetOffset(QPoint(9,9)));
    closeButton.SetOnClicked(closeHandler);
    WidgetWrapper(drawer).AddEventFilter([closeButton](QObject*, QEvent* e){
        if(e->type() == QEvent::ChildAdded) {
            closeButton->raise();
        }
        return false;
    });
    closeButton->raise();
}
