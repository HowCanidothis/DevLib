#include "widgetsdatetimepopuppicker.h"
#include "ui_widgetsdatetimepopuppicker.h"

#include <QMenu>
#include <QPushButton>
#include <QWidgetAction>
#include <QKeyEvent>

#include <PropertiesModule/Ui/internal.hpp>

#include "WidgetsModule/Utils/widgethelpers.h"
#include "widgetsdatetimewidget.h"

WidgetsDatetimePopupPicker::WidgetsDatetimePopupPicker(QWidget *parent)
    : Super(parent)
    , ui(new Ui::WidgetsDatetimePopupPicker)
{
    ui->setupUi(this);
    setFocusProxy(ui->dateTimeEdit);

    WidgetWrapper(ui->dateTimeEdit).ConnectFocus(this);

    WidgetPushButtonWrapper(ui->CalendarButton).WidgetVisibility().ConnectFrom(CDL, FInverseBool, ForceDisabled);
    m_connectors.ForceDisabled.ConnectFrom(CDL, ForceDisabled);

    ForceDisabled.Connect(CDL, [this](bool forceDisabled) {
        WidgetWrapper(this).ApplyStyleProperty(WidgetProperties::ForceDisabled, forceDisabled);
    });

    auto* menu = MenuWrapper(ui->CalendarButton).AddPreventedFromClosingMenu(tr("DateTime"));
    auto* ac = new QWidgetAction(parent);
    m_editor = new WidgetsDateTimeWidget(parent);
    m_editor->TimeShift.ConnectFrom(CONNECTION_DEBUG_LOCATION, TimeShift);
    
    ac->setDefaultWidget(m_editor);
    
    menu->addAction(ac);
    connect(ui->CalendarButton, &QPushButton::clicked, [menu, this](bool){
        menu->setProperty("a_accept", false);
//        m_editor->Store();
        // Under the calendar button, right edges aligned (the calendar opens to the left of the button). The real size
        // (QSS frame and the editor) is known after polish and adjustSize; exec moves the menu inside the screen itself.
        menu->ensurePolished();
        menu->adjustSize();
        auto* button = ui->CalendarButton;
        menu->exec(button->mapToGlobal(QPoint(button->width() - menu->width(), button->height())));
        if(menu->property("a_accept").toBool()) {
            OnDataCommit();
        } else {
//            m_editor->Reset();
        }
        OnCloseEditor();
    });
    ui->dateTimeEdit->Mode.ConnectFrom(CDL, Mode);
    m_editor->Mode.ConnectFrom(CDL, Mode);
    m_editor->OnNowActivate.Connect(CONNECTION_DEBUG_LOCATION, [menu]{ menu->setProperty("a_accept", true); menu->close(); });
    m_editor->OnApplyActivate.Connect(CONNECTION_DEBUG_LOCATION, [menu]{ menu->setProperty("a_accept", true); menu->close(); });
    
    m_connectors.AddConnector<LocalPropertiesDateTimeConnector>(&m_editor->CurrentDateTime, ui->dateTimeEdit, &TimeShift);
#ifndef QT_PLUGIN
    WidgetAbstractButtonWrapper(ui->CalendarButton).SetControl(ButtonRole::Icon).SetIcon("Calendar");
#endif
}

WidgetsDatetimePopupPicker::~WidgetsDatetimePopupPicker()
{
    delete ui;
}

WidgetsDateTimeEdit* WidgetsDatetimePopupPicker::GetLineEdit() const
{
    return ui->dateTimeEdit;
}

QPushButton* WidgetsDatetimePopupPicker::GetCalendarButton() const {
    return ui->CalendarButton;
}
