#include "widgetstoolbar.h"
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QAbstractButton>
#include <QPointer>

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

LocalPropertyBool* WidgetsToolBar::BindDrawerButton(QAbstractButton* button, QWidget* drawer, qint32 drawerSize, DrawerCloseMode mode)
{
    Q_ASSERT(button != nullptr);
    Q_ASSERT(drawer != nullptr);
    WidgetAbstractButtonWrapper buttonWrapper(button);
    button->setCheckable(true);
    drawer->setProperty("a_drawer", true); // drawer.qss: the shared look of side drawers
    drawer->setAttribute(Qt::WA_StyledBackground); // a QWidget subclass paints the QSS background and border only with it
    if(mode == DrawerCloseMode::Independent) {
        // Gear is the "wanted open" flag; the close button only hides the panel and does not touch the gear.
        auto* independentExpanded = &WidgetWrapper(drawer).WidgetCollapsing(Qt::Horizontal, drawerSize);
        buttonWrapper.SetOnClicked([button, independentExpanded]{
            *independentExpanded = button->isChecked();
        });
        button->setChecked(true);
        *independentExpanded = true;
        return independentExpanded;
    }
    auto forceExpanded = ::make_shared<bool>(false);
    auto* expanded = &WidgetWrapper(drawer).WidgetCollapsing(Qt::Horizontal, drawerSize);
    buttonWrapper.SetOnClicked([forceExpanded, buttonWrapper, expanded]{
        *forceExpanded = buttonWrapper.WidgetChecked();
        *expanded = *forceExpanded;
    });
    expanded->SetValidator([forceExpanded](bool value){
        return *forceExpanded ? true : value;
    });
    buttonWrapper.WidgetChecked().ConnectFrom(CDL, *expanded);
    return expanded;
}

void WidgetsToolBar::CreateDrawerCloseButton(QWidget* drawer, QAbstractButton* toggleButton, LocalPropertyBool* independentExpanded)
{
    Q_ASSERT(drawer != nullptr);
    Q_ASSERT(toggleButton != nullptr);
    QPointer<QAbstractButton> toggle(toggleButton);
    WidgetPushButtonWrapper closeButton(new QPushButton(drawer));
    closeButton->setObjectName("BtnCloseMinor"); // close image: widgets.qss
    closeButton.SetControl(ButtonRole::Icon);
    closeButton.LocateToParent(DescWidgetsLocationAttachmentParams(QuadTreeF::Location_TopRight).SetOffset(QPoint(9,9)));
    closeButton.SetOnClicked([toggle, independentExpanded]{
        if(independentExpanded != nullptr) {
            *independentExpanded = false;
            return;
        }
        if(toggle != nullptr && toggle->isChecked()) {
            toggle->click();
        }
    });
    WidgetWrapper(drawer).AddEventFilter([closeButton](QObject*, QEvent* e){
        if(e->type() == QEvent::ChildAdded) {
            closeButton->raise();
        }
        return false;
    });
    closeButton->raise();
}
