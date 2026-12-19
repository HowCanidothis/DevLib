#include "widgetscomboboxlayout.h"
#include "ui_widgetscomboboxlayout.h"

#include <QAbstractItemView>
#include <QEvent>
#include <QPushButton>

#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Utils/widgetstyleutils.h"

WidgetsComboBoxLayout::WidgetsComboBoxLayout(QWidget *parent)
    : Super(parent)
    , ui(new Ui::WidgetsComboBoxLayout)
{
    ui->setupUi(this);
    WidgetWrapper(ui->combobox).ConnectFocus(ui->label);
    WidgetWrapper(ui->combobox->view()).ConnectFocus(ui->label);
    // The tile takes the .ui box over (the caption row, the value row with the combo box and the optional button): it mirrors the
    // states of the combo box, paints the arrow, elides a long value, keeps a locked combo box closed and opens the list under itself
    ui->verticalLayout = adoptUiLayout(ui->label, ui->combobox);
    setFocusProxy(ui->combobox);
}

WidgetsComboBoxLayout::~WidgetsComboBoxLayout()
{
    delete ui;
}

Qt::Orientation WidgetsComboBoxLayout::orientation() const
{
    return tileOrientation();
}

void WidgetsComboBoxLayout::setOrientation(Qt::Orientation orientation)
{
    setTileOrientation(orientation); // the underlined field only: a filled tile always has its caption inside
}

QLabel* WidgetsComboBoxLayout::label() const
{
    return ui->label;
}

QLineEdit* WidgetsComboBoxLayout::lineEdit() const
{
    return ui->combobox->lineEdit();
}

QComboBox* WidgetsComboBoxLayout::comboBox() const
{
    return ui->combobox;
}

QHBoxLayout* WidgetsComboBoxLayout::valueLayout() const
{
    return ui->horizontalLayout;
}

QHBoxLayout* WidgetsComboBoxLayout::headerLayout() const
{
    return ui->horizontalLayout_2;
}

void WidgetsComboBoxLayout::setHasButton(bool has)
{
    if(has) {
        if(m_button == nullptr) {
            m_button = new WidgetsLayoutComponent<QPushButton>("button");
            WidgetAbstractButtonWrapper(m_button->Widget).SetControl(ButtonRole::Icon);
            // A trailing icon of the field (Cloud: append-inner-icon), right after the combo box in the value row: inside the
            // tile in a filled form, at the end of the underlined field elsewhere. Not in front of the caption: the caption stays
            // aligned with the value and with the captions of the other fields (dd2-25).
            ui->horizontalLayout->insertWidget(ui->horizontalLayout->indexOf(ui->combobox) + 1, m_button->Widget);
        }
    } else if(m_button != nullptr){
        m_button->Detach();
        m_button = nullptr;
    }
}

QString WidgetsComboBoxLayout::title() const
{
    return ui->label->text();
}

void WidgetsComboBoxLayout::setTitle(const QString& title)
{
    ui->label->setText(title);
}

bool WidgetsComboBoxLayout::editable() const
{
    return comboBox()->isEditable();
}

void WidgetsComboBoxLayout::setEditable(const bool& editable)
{
    comboBox()->setEditable(editable);
}
