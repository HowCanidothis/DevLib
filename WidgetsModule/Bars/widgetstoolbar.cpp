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
#include "WidgetsModule/Widgets/widgetsdrawerhost.h"
#include "WidgetsModule/Widgets/Layouts/widgetsfieldtile.h"
#include "WidgetsModule/Widgets/Layouts/widgetsfilledform.h"
#include "WidgetsModule/Widgets/Layouts/widgetslayoutcomponent.h"
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QLineEdit>
#include <QSplitter>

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
// (CLOSE_ALL_DRAWERS_WITH_SETTINGS): the registry is in the drawer host (WidgetsDrawerHost::RegisterExclusive / CloseOthers).
namespace {
// A bound common drawer (spec D 4): open in the drawer host of its window (overlay / docked) or, without a host (a dialog, a view
// outside a dock area), inline in its home slot. Lives with the drawer (the open property and the registry hold it).
struct DrawerBinding
{
    QPointer<QAbstractButton> Button;
    QPointer<WidgetsDrawer> Drawer;
    LocalPropertyBool* Open = nullptr; // lives with the drawer (injected)
    qint32 InlineWidth = 0;
    bool Force = false;                // Linked: the gear wants it open (a view cannot close it then)

    void Apply(const SharedPointer<DrawerBinding>& self, bool open)
    {
        WidgetsDrawer* drawer = Drawer.data();
        if(drawer == nullptr) {
            return;
        }
        auto* slot = WidgetsDrawerHomeSlot::Of(drawer);
        Q_ASSERT(slot != nullptr);
        if(open) {
            WidgetsDrawerHost::CloseOthers(drawer);
            if(auto* host = WidgetsDrawerHost::For(slot)) {
                slot->SetInlineOpen(false);
                host->Open(drawer, slot->Home(), [self]{ self->ClosedOutside(); }, Button.data());
            } else {
                slot->SetInlineOpen(true, InlineWidth);
            }
        } else {
            if(auto* host = WidgetsDrawerHost::HostOf(drawer)) {
                host->Close(drawer);
            }
            slot->SetInlineOpen(false);
        }
    }

    // Closed by the host (scrim, owner hidden, another drawer) or by the registry: the gear and the property follow
    void ClosedOutside()
    {
        if(Open == nullptr || !Open->Native()) {
            return;
        }
        Force = false;
        if(!Button.isNull()) {
            Button->setChecked(false);
        }
        *Open = false;
    }
};

// The inline collapsing of a drawer that cannot have a home slot (a bare form, a drawer without a parent): as the former
// WidgetCollapsing binding (the maximum width 0 <-> drawerSize; a splitter part hidden when collapsed), without the animation
// (spec D 3.9: no animations).
LocalPropertyBool& legacyDrawerExpanded(QWidget* drawer, qint32 drawerSize)
{
    return *WidgetWrapper(drawer).GetOrCreateProperty<LocalPropertyBool>("w_drawerExpanded", [drawerSize](QObject* object, const LocalPropertyBool& expanded){
        auto* widget = static_cast<QWidget*>(object);
        static const char* CollapsedHiddenProperty = "w_drawerCollapsedHidden";
        if(expanded) {
            if(widget->property(CollapsedHiddenProperty).toBool()) {
                widget->setProperty(CollapsedHiddenProperty, false);
                widget->setVisible(true);
            }
            widget->setMaximumWidth(drawerSize);
            return;
        }
        widget->setMaximumWidth(0);
        // A collapsed splitter part is hidden: no splitter handle line along the card edge
        if(qobject_cast<QSplitter*>(widget->parentWidget()) != nullptr && widget->isVisibleTo(widget->parentWidget())) {
            widget->setProperty(CollapsedHiddenProperty, true);
            widget->setVisible(false);
        }
    }, true);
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
    WidgetAbstractButtonWrapper buttonWrapper(button);
    button->setCheckable(true);
    button->setChecked(false);

    if(common != nullptr && common->parentWidget() != nullptr) {
        // Spec D: the drawer moves to its home slot (the place it had in the view); open, it goes to the drawer host of the window
        WidgetsDrawerHomeSlot::Ensure(common);
        auto binding = ::make_shared<DrawerBinding>();
        binding->Button = button;
        binding->Drawer = common;
        binding->InlineWidth = drawerSize;
        SharedPointer<DrawerBinding> self = binding;
        binding->Open = WidgetWrapper(common).GetOrCreateProperty<LocalPropertyBool>("w_drawerOpen", [self](QObject*, const LocalPropertyBool& open){
            self->Apply(self, open);
        }, false).get();
        LocalPropertyBool* open = binding->Open;
        if(mode == DrawerCloseMode::Independent) {
            // Gear is the "wanted open" flag; the close button only closes the panel and does not touch the gear.
            buttonWrapper.SetOnClicked([button, open]{
                *open = button->isChecked(); // opening closes the other drawers (DrawerBinding::Apply)
            });
        } else {
            buttonWrapper.SetOnClicked([binding, buttonWrapper, open]{
                binding->Force = buttonWrapper.WidgetChecked();
                *open = binding->Force;
            });
            open->SetValidator([binding](bool value){
                return binding->Force ? true : value;
            });
            buttonWrapper.WidgetChecked().ConnectFrom(CDL, *open);
        }
        WidgetsDrawerHost::RegisterExclusive(common, [open]{ return open->Native(); }, [binding]{ binding->ClosedOutside(); });
        return open;
    }

    // No home slot possible: inline in place, as before the drawer host
    if(common != nullptr) {
        drawer = common; // the wrapper collapses and closes
    } else {
        restyleBareDrawer(drawer); // the plain look on the form itself
    }
    auto* expanded = &legacyDrawerExpanded(drawer, drawerSize);
    if(mode == DrawerCloseMode::Independent) {
        buttonWrapper.SetOnClicked([button, expanded, drawer]{
            if(button->isChecked()) {
                WidgetsDrawerHost::CloseOthers(drawer);
            }
            *expanded = button->isChecked();
        });
        *expanded = false;
        QPointer<QAbstractButton> guardedButton(button);
        WidgetsDrawerHost::RegisterExclusive(drawer, [expanded]{ return expanded->Native(); }, [guardedButton, expanded]{
            if(!guardedButton.isNull()) {
                guardedButton->setChecked(false);
            }
            *expanded = false;
        });
        return expanded;
    }
    auto forceExpanded = ::make_shared<bool>(false);
    buttonWrapper.SetOnClicked([forceExpanded, buttonWrapper, expanded, drawer]{
        *forceExpanded = buttonWrapper.WidgetChecked();
        if(*forceExpanded) {
            WidgetsDrawerHost::CloseOthers(drawer);
        }
        *expanded = *forceExpanded;
    });
    expanded->SetValidator([forceExpanded](bool value){
        return *forceExpanded ? true : value;
    });
    *expanded = false; // closed at first, as on the web
    buttonWrapper.WidgetChecked().ConnectFrom(CDL, *expanded);
    QPointer<QAbstractButton> guardedButton(button);
    WidgetsDrawerHost::RegisterExclusive(drawer, [expanded]{ return expanded->Native(); }, [guardedButton, forceExpanded, expanded]{
        *forceExpanded = false;
        if(!guardedButton.isNull()) {
            guardedButton->setChecked(false);
        }
        *expanded = false;
    });
    return expanded;
}

void WidgetsToolBar::CreateDrawerCloseButton(QWidget* drawer, QAbstractButton* toggleButton, LocalPropertyBool* independentExpanded)
{
    Q_ASSERT(drawer != nullptr);
    Q_ASSERT(toggleButton != nullptr);
    QPointer<QAbstractButton> toggle(toggleButton);
    // The common drawer has its close button in the title row (also the wrapper of a bound bare form).
    auto* commonDrawer = qobject_cast<WidgetsDrawer*>(drawer);
    if(commonDrawer == nullptr) {
        commonDrawer = WidgetsDrawer::ShellOf(drawer);
    }
    // The registry key of the binding (BindDrawerButton): the shell, or the bare form itself
    QPointer<QWidget> bound(commonDrawer != nullptr ? static_cast<QWidget*>(commonDrawer) : drawer);
    auto closeHandler = [toggle, independentExpanded, bound]{
        if(independentExpanded != nullptr) {
            *independentExpanded = false;
            return;
        }
        if(toggle != nullptr && toggle->isChecked()) {
            toggle->click();
        }
        // A disabled gear (a read-only view) ignores click(): the binding closes the drawer itself
        if(bound != nullptr) {
            WidgetsDrawerHost::CloseRegistered(bound);
        }
    };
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
