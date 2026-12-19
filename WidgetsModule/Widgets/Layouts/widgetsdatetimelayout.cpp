#include "widgetsdatetimelayout.h"
#include "ui_widgetsdatetimelayout.h"

#include <QBoxLayout>
#include <QPushButton>

#include "WidgetsModule/Utils/widgethelpers.h"
#include "widgetslayoutcomponent.h"
#include "WidgetsModule/Widgets/DateTime/widgetsdatetimeedit.h"
#include "WidgetsModule/Widgets/DateTime/widgetsdatetimewidget.h"

WidgetsDateTimeLayout::WidgetsDateTimeLayout(QWidget *parent)
    : Super(parent)
    , ui(new Ui::WidgetsDateTimeLayout)
{
    ui->setupUi(this);
    WidgetWrapper(ui->DateTimePicker->GetLineEdit()).ConnectFocus(ui->label);
    // The tile takes the .ui box over (the caption above the picker); the states come from the date edit (locked: ForceDisabled
    // of the picker reaches the editor, read-only: setReadOnly)
    ui->verticalLayout = adoptUiLayout(ui->label, ui->DateTimePicker, ui->DateTimePicker->GetLineEdit());
    setFocusProxy(ui->DateTimePicker);
    // Cloud DatePickerMenu (the prepend mdi-calendar, vuetify-global.scss:549-569) and the QML DateField: in a filled tile the
    // calendar icon lies inside the tile on the left (center x 24, vertically centered), the caption and the value start at 42; the
    // underlined field keeps the button at the right end of the picker. Hidden while locked / read-only: no icon, no indent.
    setPrependWidget(ui->DateTimePicker->GetCalendarButton());
}

WidgetsDateTimeLayout::~WidgetsDateTimeLayout()
{
    delete ui;
}

QLabel* WidgetsDateTimeLayout::label() const
{
    return ui->label;
}

WidgetsDatetimePopupPicker* WidgetsDateTimeLayout::dateTime() const
{
    return ui->DateTimePicker;
}

QString WidgetsDateTimeLayout::title() const
{
    return ui->label->text();
}

bool WidgetsDateTimeLayout::isDateTime() const
{
    return ui->DateTimePicker->Mode.Native() == DateTimeDisplayFormatEnum::DateTime;
}

void WidgetsDateTimeLayout::setTitle(const QString& title)
{
    ui->label->setText(title);
}

void WidgetsDateTimeLayout::setIsDateTime(const bool& dateTime)
{
    ui->DateTimePicker->Mode = dateTime ? DateTimeDisplayFormatEnum::DateTime : DateTimeDisplayFormatEnum::Date;
}

bool WidgetsDateTimeLayout::readOnly() const
{
    return ui->DateTimePicker->GetLineEdit()->isReadOnly();
}

void WidgetsDateTimeLayout::setReadOnly(bool readOnly)
{
    ui->DateTimePicker->GetCalendarButton()->setVisible(!readOnly);
    // Read-only, not disabled: a read-only date keeps the normal contrast (the tile reads the readOnly property of the editor:
    // Locked); a disabled editor dims the tile.
    ui->DateTimePicker->GetLineEdit()->setReadOnly(readOnly);
    // QSS: the read-only line (dashed, as a read-only QLineEdit) is drawn by the picker frame, which itself stays enabled
    WidgetWrapper(ui->DateTimePicker).ApplyStyleProperty("a_readOnly", readOnly);
}
