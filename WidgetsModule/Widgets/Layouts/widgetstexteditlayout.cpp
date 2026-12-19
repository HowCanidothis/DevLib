#include "widgetstexteditlayout.h"
#include "ui_widgetstexteditlayout.h"

#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Utils/widgetstyleutils.h"

WidgetsTextEditLayout::WidgetsTextEditLayout(QWidget *parent)
    : Super(parent)
    , ui(new Ui::WidgetsTextEditLayout)
{
    ui->setupUi(this);
    WidgetWrapper(ui->lineedit).ConnectFocus(ui->label);
    // The tile takes the .ui box over: Multiline (the caption at the top, the text under it, Cloud textarea)
    ui->verticalLayout = adoptUiLayout(ui->label, ui->lineedit);
    setFocusProxy(ui->lineedit);
    ui->lineedit->setTabChangesFocus(true);
}

WidgetsTextEditLayout::~WidgetsTextEditLayout()
{
    delete ui;
}

Qt::Orientation WidgetsTextEditLayout::orientation() const
{
    return tileOrientation();
}

void WidgetsTextEditLayout::setOrientation(Qt::Orientation orientation)
{
    setTileOrientation(orientation); // the underlined field only
}

QLabel* WidgetsTextEditLayout::label() const
{
    return ui->label;
}

QString WidgetsTextEditLayout::title() const
{
    return ui->label->text();
}

QString WidgetsTextEditLayout::placeHolder() const
{
    return ui->lineedit->placeholderText();
}

QTextEdit* WidgetsTextEditLayout::textEdit() const
{
    return ui->lineedit;
}

void WidgetsTextEditLayout::setTitle(const QString& title)
{
    ui->label->setText(title);
}

void WidgetsTextEditLayout::setPlaceHolder(const QString& placeHolder)
{
    ui->lineedit->setPlaceholderText(placeHolder);
}

bool WidgetsTextEditLayout::readOnly() const
{
    return ui->lineedit->isReadOnly();
}

void WidgetsTextEditLayout::setReadOnly(bool readOnly)
{
    ui->lineedit->setReadOnly(readOnly);
}
