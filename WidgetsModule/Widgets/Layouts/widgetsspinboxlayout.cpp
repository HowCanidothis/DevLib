#include "widgetsspinboxlayout.h"
#include "ui_widgetsspinboxlayout.h"

#include <QCheckBox>
#include <QLineEdit>

#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Utils/widgetstyleutils.h"

WidgetsSpinBoxLayout::WidgetsSpinBoxLayout(QWidget *parent)
    : Super(parent)
    , ui(new Ui::WidgetsSpinBoxLayout)
    , m_checkbox(nullptr)
{
    ui->setupUi(this);
    WidgetWrapper(ui->spinbox).ConnectFocus(ui->label);
    // The tile takes the .ui box over (the caption row, the value row); checkable: the switch row of a drawer (SwitchRow)
    ui->verticalLayout = adoptUiLayout(ui->label, ui->spinbox);
    setFocusProxy(ui->spinbox);
}

QHBoxLayout* WidgetsSpinBoxLayout::layout() const
{
    return ui->horizontalLayout_2;
}

bool WidgetsSpinBoxLayout::hasBox() const
{
    return m_lineEdit != nullptr;
}

void WidgetsSpinBoxLayout::setHasBox(bool hasBox)
{
    if(hasBox) {
        ensureHasBox();
    } else if(m_lineEdit != nullptr){
        m_lineEdit->Detach();
        m_lineEdit = nullptr;
    }
}

void WidgetsSpinBoxLayout::ensureHasBox()
{
    if(m_lineEdit == nullptr) {
        m_lineEdit = new WidgetsLayoutComponent<QLineEdit>("lineedit");
        m_lineEdit->Widget->setReadOnly(true);
        ui->horizontalLayout_2->insertWidget(1, m_lineEdit->Widget);
    }
}

WidgetsSpinBoxLayout::~WidgetsSpinBoxLayout()
{
    delete ui;
}

Qt::Orientation WidgetsSpinBoxLayout::orientation() const
{
    return tileOrientation();
}

void WidgetsSpinBoxLayout::setOrientation(Qt::Orientation orientation)
{
    // The underlined field only (a filled tile has its caption inside; a checkable one in a drawer is the SwitchRow of the tile)
    setTileOrientation(orientation);
    // A row: the caption takes the free width and wraps only when it does not fit; the caption right after the switch as the text
    // of a plain switch (the empty switch keeps its 10px text spacing).
    const bool row = orientation == Qt::Horizontal;
    ui->label->setWordWrap(row);
    ui->horizontalLayout->setStretchFactor(ui->label, row ? 1 : 0);
    ui->horizontalLayout->setSpacing(row ? 0 : -1); // -1: the .ui default
}


QLabel* WidgetsSpinBoxLayout::label() const
{
    return ui->label;
}

WidgetsSpinBoxWithCustomDisplay* WidgetsSpinBoxLayout::spinBox() const
{
    return ui->spinbox;
}

QString WidgetsSpinBoxLayout::title() const
{
    return ui->label->text();
}

void WidgetsSpinBoxLayout::setTitle(const QString& title)
{
    ui->label->setText(title);
}

bool WidgetsSpinBoxLayout::readOnly() const
{
    return ui->spinbox->isReadOnly();
}

void WidgetsSpinBoxLayout::setReadOnly(bool readOnly)
{
    ui->spinbox->setReadOnly(readOnly);
}

void WidgetsSpinBoxLayout::ensureCheckable()
{
    if(m_checkbox == nullptr) {
        m_checkbox = new WidgetsLayoutComponent<QCheckBox>("checkbox");
        ui->horizontalLayout->insertWidget(0, m_checkbox->Widget);
        // The value is inactive while its switch is off: disabled (the dimmed field), not read-only - WidgetEnablity of a spin box
        // is its read-only state, the value kept the normal contrast (SD3-03)
        auto* spinBox = ui->spinbox;
        auto& checked = WidgetCheckBoxWrapper(m_checkbox->Widget).WidgetChecked();
        checked.OnChanged.ConnectAndCall(CDL, [spinBox, &checked]{
            spinBox->setEnabled(checked.Native());
        }).MakeSafe(WidgetWrapper(m_checkbox->Widget).WidgetConnections());
        setSwitchButton(m_checkbox->Widget); // the tile: SwitchRow in a drawer
    }
}

bool WidgetsSpinBoxLayout::checked() const
{
    if(m_checkbox == nullptr) {
        return false;
    }
    return m_checkbox->Widget->isChecked();
}

void WidgetsSpinBoxLayout::setChecked(bool checked)
{
    ensureCheckable();
    m_checkbox->Widget->setChecked(checked);
}

bool WidgetsSpinBoxLayout::checkable() const
{
    return m_checkbox != nullptr;
}

void WidgetsSpinBoxLayout::setCheckable(bool checkable)
{
    if(checkable) {
        ensureCheckable();
    } else if(m_checkbox != nullptr){
        setSwitchButton(nullptr);
        m_checkbox->Detach();
        m_checkbox = nullptr;
    }
}
