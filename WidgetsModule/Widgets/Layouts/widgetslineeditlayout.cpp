#include "widgetslineeditlayout.h"
#include "ui_widgetslineeditlayout.h"

#include <QBoxLayout>

#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Utils/widgetstyleutils.h"


WidgetsLineEditLayout::WidgetsLineEditLayout(QWidget* parent)
    : Super(parent)
    , ui(new Ui::WidgetsLineEditLayout)
{
    ui->setupUi(this);
    WidgetWrapper(ui->lineedit).ConnectFocus(ui->label);
    // The tile takes the .ui box over (the caption above the line edit): Filled in a filled form, Underlined elsewhere
    ui->verticalLayout = adoptUiLayout(ui->label, ui->lineedit);
    setFocusProxy(ui->lineedit);
}

WidgetsLineEditLayout::~WidgetsLineEditLayout()
{
    delete ui;
}

Qt::Orientation WidgetsLineEditLayout::orientation() const
{
    return tileOrientation();
}

void WidgetsLineEditLayout::setOrientation(Qt::Orientation orientation)
{
    setTileOrientation(orientation); // the underlined field only: a filled tile always has its caption inside
}

QLabel* WidgetsLineEditLayout::label() const
{
    return ui->label;
}

QString WidgetsLineEditLayout::title() const
{
    return ui->label->text();
}

QString WidgetsLineEditLayout::placeHolder() const
{
    return ui->lineedit->placeholderText();
}

QLineEdit* WidgetsLineEditLayout::lineEdit() const
{
    return ui->lineedit;
}

void WidgetsLineEditLayout::setTitle(const QString& title)
{
    ui->label->setText(title);
}

void WidgetsLineEditLayout::setPlaceHolder(const QString& placeHolder)
{
    ui->lineedit->setPlaceholderText(placeHolder);
}

bool WidgetsLineEditLayout::enableClearButton() const
{
    return ui->lineedit->isClearButtonEnabled();
}

void WidgetsLineEditLayout::setEnableClearButton(bool enabled)
{
    ui->lineedit->setClearButtonEnabled(enabled);
}

bool WidgetsLineEditLayout::readOnly() const
{
    return ui->lineedit->isReadOnly();
}

void WidgetsLineEditLayout::setReadOnly(bool readOnly)
{
    ui->lineedit->setReadOnly(readOnly);
}

WidgetsLineEditLayout::EchoMode WidgetsLineEditLayout::echoMode() const
{
    return ui->lineedit->echoMode();
}

void WidgetsLineEditLayout::setEchoMode(EchoMode mode){
    ui->lineedit->setEchoMode(mode);
}
