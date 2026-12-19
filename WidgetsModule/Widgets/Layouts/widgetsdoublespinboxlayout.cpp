#include "widgetsdoublespinboxlayout.h"
#include "ui_widgetsdoublespinboxlayout.h"

#include <QCheckBox>
#include <QRadioButton>

#include <PropertiesModule/Ui/internal.hpp>

#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Utils/widgetstyleutils.h"

WidgetsDoubleSpinBoxLayout::WidgetsDoubleSpinBoxLayout(QWidget *parent)
    : Super(parent)
    , Disable(false)
    , ui(new Ui::WidgetsDoubleSpinBoxLayout)
    , m_checkbox(nullptr)
    , m_lineEdit(nullptr)
    , m_radiobutton(nullptr)
{
    ui->setupUi(this);
    WidgetWrapper(ui->spinbox).ConnectFocus(ui->label);
    // The tile takes the .ui box over (the caption row, the value row); checkable: the switch row of a drawer (SwitchRow)
    ui->verticalLayout = adoptUiLayout(ui->label, ui->spinbox);
    setFocusProxy(ui->spinbox);
}

WidgetsDoubleSpinBoxLayout::~WidgetsDoubleSpinBoxLayout()
{
    delete ui;
}

bool WidgetsDoubleSpinBoxLayout::readOnly() const
{
    return ui->spinbox->isReadOnly();
}

QLabel* WidgetsDoubleSpinBoxLayout::label() const
{
    return ui->label;
}

QHBoxLayout* WidgetsDoubleSpinBoxLayout::layout() const
{
    return ui->horizontalLayout;
}

QHBoxLayout* WidgetsDoubleSpinBoxLayout::headerLayout() const
{
    return ui->horizontalLayout_2;
}

WidgetsDoubleSpinBoxWithCustomDisplay* WidgetsDoubleSpinBoxLayout::spinBox() const
{
    return ui->spinbox;
}

Qt::Orientation WidgetsDoubleSpinBoxLayout::orientation() const
{
    return tileOrientation();
}

void WidgetsDoubleSpinBoxLayout::setOrientation(Qt::Orientation orientation)
{
    // The underlined field only (a filled tile has its caption inside; a checkable one in a drawer is the SwitchRow of the tile)
    setTileOrientation(orientation);
    // A row: the caption takes the free width and wraps only when it does not fit (the Expanding spacer took the width, a long
    // caption was cut); the caption right after the switch as the text of a plain switch (the empty switch keeps its 10px spacing).
    const bool row = orientation == Qt::Horizontal;
    ui->label->setWordWrap(row);
    ui->horizontalLayout_2->setStretchFactor(ui->label, row ? 1 : 0);
    ui->horizontalLayout_2->setSpacing(row ? 0 : 8);
}

QString WidgetsDoubleSpinBoxLayout::title() const
{
    return ui->label->text();
}

void WidgetsDoubleSpinBoxLayout::setTitle(const QString& title)
{
    ui->label->setText(title);
}

void WidgetsDoubleSpinBoxLayout::ensureCheckable()
{
    if(m_checkbox == nullptr) {
        m_checkbox = new WidgetsLayoutComponent<QCheckBox>("checkbox");
        auto& connections = WidgetWrapper(m_checkbox->Widget).WidgetConnections();
        ui->horizontalLayout_2->insertWidget(0, m_checkbox->Widget);
        // Disable (the layout property): read-only as before (WidgetEnablity of a spin box is its read-only state). The switch off:
        // the value is inactive - disabled, the dimmed field (as read-only it kept the normal contrast, SD3-03)
        WidgetWrapper(ui->spinbox).WidgetEnablity().ConnectFrom(CDL, FInverseBool, Disable).MakeSafe(connections);
        auto* spinBox = ui->spinbox;
        auto& checked = WidgetCheckBoxWrapper(m_checkbox->Widget).WidgetChecked();
        checked.OnChanged.ConnectAndCall(CDL, [spinBox, &checked]{
            spinBox->setEnabled(checked.Native());
        }).MakeSafe(connections);

        setFocusProxy(m_checkbox->Widget);
        QWidget::setTabOrder(m_checkbox->Widget, ui->spinbox);
        setSwitchButton(m_checkbox->Widget); // the tile: SwitchRow in a drawer
    }
}

void WidgetsDoubleSpinBoxLayout::ensureHasBox()
{
    if(m_lineEdit == nullptr) {
        m_lineEdit = new WidgetsLayoutComponent<QLineEdit>("lineedit");
        m_lineEdit->Widget->setReadOnly(true);
        ui->horizontalLayout->insertWidget(1, m_lineEdit->Widget);
    }
}

void WidgetsDoubleSpinBoxLayout::ensureRadioButton()
{
    if(m_radiobutton == nullptr) {
        m_radiobutton = new WidgetsLayoutComponent<QRadioButton>("checkbox");
        m_radiobutton->Widget->setAutoExclusive(false);
        ui->horizontalLayout_2->insertWidget(0, m_radiobutton->Widget);

        setFocusProxy(m_radiobutton->Widget);
        QWidget::setTabOrder(m_radiobutton->Widget, ui->spinbox);
    }
}

void WidgetsDoubleSpinBoxLayout::setReadOnly(bool readOnly)
{
    ui->spinbox->setReadOnly(readOnly);
}

bool WidgetsDoubleSpinBoxLayout::checked() const
{
    if(m_checkbox == nullptr) {
        return false;
    }
    return m_checkbox->Widget->isChecked();
}

void WidgetsDoubleSpinBoxLayout::setChecked(bool checked)
{
    ensureCheckable();
    m_checkbox->Widget->setChecked(checked);
}

bool WidgetsDoubleSpinBoxLayout::checkable() const
{
    return m_checkbox != nullptr;
}

void WidgetsDoubleSpinBoxLayout::setCheckable(bool checkable)
{
    if(checkable) {
        ensureCheckable();
    } else if(m_checkbox != nullptr){
        setSwitchButton(nullptr);
        m_checkbox->Detach();
        m_checkbox = nullptr;
    }
}

bool WidgetsDoubleSpinBoxLayout::hasBox() const
{
    return m_lineEdit != nullptr;
}

void WidgetsDoubleSpinBoxLayout::setHasBox(bool hasBox)
{
    if(hasBox) {
        ensureHasBox();
    } else if(m_lineEdit != nullptr){
        m_lineEdit->Detach();
        m_lineEdit = nullptr;
    }
}

bool WidgetsDoubleSpinBoxLayout::hasRadioButton() const
{
    return m_radiobutton != nullptr;
}

void WidgetsDoubleSpinBoxLayout::setHasRadioButton(bool hasRadioButton)
{
    if(hasRadioButton) {
        ensureRadioButton();
    } else if(m_radiobutton != nullptr) {
        m_radiobutton->Detach();
        m_radiobutton = nullptr;
    }
}

bool WidgetsDoubleSpinBoxLayout::disable() const
{
    return Disable;
}

void WidgetsDoubleSpinBoxLayout::setDisable(bool disable){
    Disable = disable;
}


