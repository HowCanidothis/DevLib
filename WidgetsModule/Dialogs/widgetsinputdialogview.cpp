#include "widgetsinputdialogview.h"
#include "ui_widgetsinputdialogview.h"

#include <QLineEdit>
#include <QLabel>

#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Widgets/Layouts/widgetsdoublespinboxlayout.h"
#include "WidgetsModule/Widgets/Layouts/widgetsfilledform.h"
#include "WidgetsModule/Widgets/Layouts/widgetslineeditlayout.h"
#include "WidgetsModule/Widgets/Layouts/widgetsdatetimelayout.h"
#include "WidgetsModule/Widgets/DateTime/widgetsmonthpicker.h"

namespace {

// More room between the caption and the value than in the tiles of the forms (widgetsfieldtile.cpp)
void setRoomyTile(QWidget* tile)
{
    tile->setProperty("a_roomyTile", true);
}

}

WidgetsInputDialogView::WidgetsInputDialogView(QWidget *parent)
    : Super(parent)
    , ui(new Ui::WidgetsInputDialogView)
{
    ui->setupUi(this);
    setProperty("DialogMessage", true); // WidgetsDialog::IsMessage: the title over the field, not in the title bar
    setContentsMargins(0, 8, 0, 0);
    WidgetsFilledForm::Set(this);
}

WidgetsInputDialogView::~WidgetsInputDialogView()
{
    delete ui;
}

#ifdef UNITS_MODULE_LIB
WidgetsDoubleSpinBoxLayout* WidgetsInputDialogView::AddMeasurement(const QString& text, const Measurement* measurement, LocalPropertyDouble* property)
{
    auto count = ui->Layout->rowCount();
    auto* widget = new WidgetsDoubleSpinBoxLayout();
    if(count == 1) {
        setFocusProxy(widget);
    }
    widget->label()->setText(text);
    setRoomyTile(widget);
    ui->Layout->addWidget(widget, count, 0);
    m_connectors.AddConnector(measurement, property, widget);
    saveProperty(property);
    return widget;
}
#endif

WidgetsDoubleSpinBoxLayout* WidgetsInputDialogView::AddDouble(const QString& text, LocalPropertyDouble* property)
{
    auto count = ui->Layout->rowCount();
    auto* widget = new WidgetsDoubleSpinBoxLayout();
    if(count == 1) {
        setFocusProxy(widget);
    }
    widget->label()->setText(text);
    setRoomyTile(widget);
    ui->Layout->addWidget(widget, count, 0);
    m_connectors.AddConnector<LocalPropertiesDoubleSpinBoxConnector>(property, widget);
    saveProperty(property);
    return widget;
}

WidgetsSpinBoxLayout* WidgetsInputDialogView::AddInt(const QString& label, LocalPropertyInt* property)
{
    auto count = ui->Layout->rowCount();
    auto* widget = new WidgetsSpinBoxLayout();
    if(count == 1) {
        setFocusProxy(widget);
    }
    widget->label()->setText(label);
    setRoomyTile(widget);
    ui->Layout->addWidget(widget, count, 0);
    m_connectors.AddConnector<LocalPropertiesSpinBoxConnector>(property, widget);
    saveProperty(property);
    return widget;
}

WidgetsLineEditLayout* WidgetsInputDialogView::AddLineText(const QString& text, LocalPropertyString* property, const QStringList& keys, bool encrypted)
{
    auto count = ui->Layout->rowCount();
    auto* widget = new WidgetsLineEditLayout();
    if(!keys.isEmpty()) {
        WidgetLineEditWrapper(widget->lineEdit()).AddCompleter(keys);
    }
    if(encrypted) {
        WidgetLineEditWrapper(widget->lineEdit()).AddPasswordButton();
    }
    widget->label()->setText(text);
    if(count == 1) {
        setFocusProxy(widget);
    }
    setRoomyTile(widget);
    ui->Layout->addWidget(widget, count, 0);
    m_connectors.AddConnector<LocalPropertiesLineEditConnector>(property, widget, false);
    saveProperty(property);
    return widget;
}

WidgetsDateTimeLayout* WidgetsInputDialogView::AddDate(const QString& text, LocalPropertyDate* property)
{
    auto count = ui->Layout->rowCount();
    auto* widget = new WidgetsDateTimeLayout();
    if(count == 1) {
        setFocusProxy(widget);
    }
    widget->setIsDateTime(false);
    widget->label()->setText(text);
    setRoomyTile(widget);
    ui->Layout->addWidget(widget, count, 0);
    m_connectors.AddConnector<LocalPropertiesDateTimeConnector>(property, widget);
    saveProperty(property);
    return widget;
}

WidgetsMonthPicker* WidgetsInputDialogView::AddMonth(const QString& label, LocalPropertyDate* property)
{
    auto count = ui->Layout->rowCount();
    auto* widget = new WidgetsMonthPicker();
    widget->layout()->setContentsMargins(0,0,0,0);
    widget->EnableButtons = false;
    if(count == 1) {
        setFocusProxy(widget);
    }
//    widget->label()->setText(label);
    ui->Layout->addWidget(widget, count, 0);
    property->ConnectBoth(CDL, widget->Date).MakeSafe(m_connections);
    saveProperty(property);
    return widget;
}

WidgetsDateTimeLayout* WidgetsInputDialogView::AddDateTime(const QString& label, LocalPropertyDateTime* property)
{
    auto count = ui->Layout->rowCount();
    auto* widget = new WidgetsDateTimeLayout();
    if(count == 1) {
        setFocusProxy(widget);
    }
    widget->label()->setText(label);
    setRoomyTile(widget);
    ui->Layout->addWidget(widget, count, 0);
    m_connectors.AddConnector<LocalPropertiesDateTimeConnector>(property, widget);
    saveProperty(property);
    return widget;
}

void WidgetsInputDialogView::AddDateRange(const QString& label, LocalPropertyDate* from, LocalPropertyDate* to)
{
    auto count = ui->Layout->rowCount();
    auto* horizontal = new QHBoxLayout();
    auto* fromDtWidget = new WidgetsDateTimeLayout();
    auto* toDtWidget = new WidgetsDateTimeLayout();
    if(count == 1) {
        setFocusProxy(fromDtWidget);
    }
    fromDtWidget->setIsDateTime(false);
    toDtWidget->setIsDateTime(false);
    fromDtWidget->label()->setText(tr("From"));
    toDtWidget->label()->setText(tr("To"));
    horizontal->addWidget(fromDtWidget);
    horizontal->addWidget(toDtWidget);
    setRoomyTile(fromDtWidget);
    setRoomyTile(toDtWidget);
    ui->Layout->addLayout(horizontal, count, 0);
    m_connectors.AddConnector<LocalPropertiesDateTimeConnector>(from, fromDtWidget);
    m_connectors.AddConnector<LocalPropertiesDateTimeConnector>(to, toDtWidget);
    saveProperty(from);
    saveProperty(to);
}

void WidgetsInputDialogView::AddDateTimeRange(const QString& label, LocalPropertyDateTime* from, LocalPropertyDateTime* to)
{
    auto count = ui->Layout->rowCount();
    auto* horizontal = new QHBoxLayout();
    auto* fromDtWidget = new WidgetsDateTimeLayout();
    auto* toDtWidget = new WidgetsDateTimeLayout();
    if(count == 1) {
        setFocusProxy(fromDtWidget);
    }
    fromDtWidget->setIsDateTime(true);
    fromDtWidget->label()->setText(tr("From"));
    toDtWidget->label()->setText(tr("To"));
    horizontal->addWidget(fromDtWidget);
    horizontal->addWidget(toDtWidget);
    setRoomyTile(fromDtWidget);
    setRoomyTile(toDtWidget);
    ui->Layout->addLayout(horizontal, count, 0);
    m_connectors.AddConnector<LocalPropertiesDateTimeConnector>(from, fromDtWidget);
    m_connectors.AddConnector<LocalPropertiesDateTimeConnector>(to, toDtWidget);
    saveProperty(from);
    saveProperty(to);
}

void WidgetsInputDialogView::Reset()
{
    for(const auto& reset : m_resets) {
        reset();
    }
}
