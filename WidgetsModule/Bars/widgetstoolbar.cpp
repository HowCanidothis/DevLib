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
#include "WidgetsModule/Widgets/Layouts/widgetsfieldtile.h"
#include "WidgetsModule/Widgets/Layouts/widgetsfilledform.h"
#include "WidgetsModule/Widgets/Layouts/widgetslayoutcomponent.h"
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
// Spec A step 4: a bound bare form gets the common drawer (WidgetsDrawer::Wrap). On since phase 3; SetWrapBoundDrawers(false) is
// the switch back to the plain look (a_drawer on the form itself) if a view turns out to need its bare form.
bool wrapBoundDrawers = true;

// The title label of a bare drawer form: the first QLabel with the property Title=true (drawer.qss)
QLabel* drawerFormTitle(QWidget* form)
{
    for(auto* label : form->findChildren<QLabel*>()) {
        if(label->property("Title").toBool()) {
            return label;
        }
    }
    return nullptr;
}

// A bare form that stays unwrapped (not in a splitter / layout, or the wrap switched off) gets a_drawer after its children were
// polished: Qt caches the matched rules per widget, so its plain controls (switches, titles, separators, bare editors) are
// repolished once. Never a whole subtree (GL / QML views crash on it) and never the field tiles (they restyle themselves on
// WidgetsFilledForm::ContainerChanged).
void restyleBareDrawer(QWidget* drawer)
{
    drawer->setProperty("a_drawer", true); // drawer.qss: the shared look of side drawers
    drawer->setAttribute(Qt::WA_StyledBackground); // a QWidget subclass paints the QSS background and border only with it
    WidgetsFilledForm::Set(drawer, true); // the field tiles are Filled (Cloud DrawerWithSettings in .ai-filled-form)
    WidgetsFilledForm::AdoptBareControls(drawer);
}
}

void WidgetsToolBar::SetWrapBoundDrawers(bool wrap)
{
    wrapBoundDrawers = wrap;
}

bool WidgetsToolBar::WrapBoundDrawers()
{
    return wrapBoundDrawers;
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
    // One shell for every settings drawer (spec A 2.3): a WidgetsDrawer as is, a bare form wrapped (when enabled), otherwise the
    // legacy look
    WidgetsDrawer* common = qobject_cast<WidgetsDrawer*>(drawer);
    if(common == nullptr) {
        common = WidgetsDrawer::ShellOf(drawer);
    }
    if(common == nullptr && wrapBoundDrawers && WidgetsDrawer::CanWrap(drawer)) {
        common = WidgetsDrawer::Wrap(drawer, drawerFormTitle(drawer));
    }
    if(common != nullptr) {
        drawer = common; // the wrapper collapses and closes
    } else {
        restyleBareDrawer(drawer); // the plain look on the form itself
    }
    WidgetAbstractButtonWrapper buttonWrapper(button);
    button->setCheckable(true);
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
    // The common drawer has its close button in the title row (also the wrapper of a bound bare form).
    auto* commonDrawer = qobject_cast<WidgetsDrawer*>(drawer);
    if(commonDrawer == nullptr) {
        commonDrawer = WidgetsDrawer::ShellOf(drawer);
    }
    if(commonDrawer != nullptr) {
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
