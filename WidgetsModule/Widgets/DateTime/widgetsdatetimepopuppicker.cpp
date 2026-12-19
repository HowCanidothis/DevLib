#include "widgetsdatetimepopuppicker.h"
#include "ui_widgetsdatetimepopuppicker.h"

#include <QEvent>
#include <QMenu>
#include <QPushButton>
#include <QWidgetAction>
#include <QKeyEvent>
#include <QScreen>

#include <PropertiesModule/Ui/internal.hpp>

#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Widgets/Layouts/widgetsfieldtile.h"
#include "widgetsdatetimewidget.h"

namespace {

// The global position of the calendar menu: under the field, its left edges aligned (Cloud DatePickerMenu: v-menu under the
// text field, 4px lower); above the field when the window has no room below; kept inside the window (and its screen). The
// field is the tile of WidgetsDateTimeLayout when the picker is in one (its painted box), otherwise the picker. Before: the
// right edges of the menu and of the calendar button were aligned - with the button on the left of a tile (prepend) the menu
// went past the left window edge over the navigation, and exec kept it only on the screen, so its bottom (Save) was cut by the
// window edge although there was room above the field (UT4-02).
QPoint calendarMenuPosition(QWidget* picker, const QSize& menuSize)
{
    static constexpr qint32 offset = 4;
    QWidget* anchor = picker;
    QRect box = picker->rect();
    for(QWidget* parent = picker; parent != nullptr && !parent->isWindow(); parent = parent->parentWidget()) {
        if(auto* tile = qobject_cast<WidgetsFieldTileBase*>(parent)) {
            anchor = tile;
            box = tile->boxRect().isEmpty() ? tile->rect() : tile->boxRect();
            break;
        }
    }
    const QPoint topLeft = anchor->mapToGlobal(box.topLeft());
    const QRect field(topLeft, box.size());

    QWidget* window = picker->window();
    QRect bounds(window->mapToGlobal(QPoint(0, 0)), window->size());
    if(QScreen* screen = window->screen()) {
        bounds = bounds.intersected(screen->availableGeometry());
    }

    const qint32 width = menuSize.width();
    const qint32 height = menuSize.height();
    const qint32 x = qMax(bounds.left(), qMin(field.left(), bounds.right() + 1 - width));
    const qint32 below = field.bottom() + 1 + offset;
    const qint32 above = field.top() - offset - height;
    qint32 y = below;
    if(below + height > bounds.bottom() + 1) {
        if(above >= bounds.top()) {
            y = above;
        } else {
            // No side holds it: the side with more room, inside the window
            y = (field.top() - bounds.top()) > (bounds.bottom() - field.bottom()) ? bounds.top() : qMax(bounds.top(), bounds.bottom() + 1 - height);
        }
    }
    return QPoint(x, y);
}

}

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
        // The editor too: the tile of WidgetsDateTimeLayout (WidgetsFieldTileBase) reads the lock from the editor
        WidgetWrapper(ui->dateTimeEdit).ApplyStyleProperty(WidgetProperties::ForceDisabled, forceDisabled);
    });
    // The line under the value (an underlined field) is drawn by the picker frame, so the frame mirrors the error state of the
    // editor (Highlighted = Critical, WidgetWrapper::WidgetHighlighted) as a_error for QSS (style/legacy.qss), as the tiles do
    // (WidgetsFieldTileBase). Only a change repolishes.
    WidgetWrapper(ui->dateTimeEdit).AddEventFilter([this](QObject*, QEvent* e) {
        if(e->type() == QEvent::DynamicPropertyChange
           && static_cast<QDynamicPropertyChangeEvent*>(e)->propertyName() == WidgetProperties::Highlighted) {
            const bool error = ui->dateTimeEdit->property(WidgetProperties::Highlighted).toInt() == static_cast<qint32>(HighLightEnum::Critical);
            if(property("a_error").toBool() != error) {
                WidgetWrapper(this).ApplyStyleProperty("a_error", error);
            }
        }
        return false;
    });

    auto* menu = MenuWrapper(ui->CalendarButton).AddPreventedFromClosingMenu(tr("DateTime"));
    menu->setObjectName(QStringLiteral("DateTimeMenu")); // the automation (ui_tree); its look: style.qss WidgetsDateTimeWidget
    auto* ac = new QWidgetAction(parent);
    m_editor = new WidgetsDateTimeWidget(parent);
    m_editor->TimeShift.ConnectFrom(CONNECTION_DEBUG_LOCATION, TimeShift);
    
    ac->setDefaultWidget(m_editor);
    
    menu->addAction(ac);
    connect(ui->CalendarButton, &QPushButton::clicked, [menu, this](bool){
        menu->setProperty("a_accept", false);
//        m_editor->Store();
        // Under the field, left edges aligned, flipped above / kept inside the window (calendarMenuPosition). The real size
        // (QSS frame and the editor) is known after polish and adjustSize.
        menu->ensurePolished();
        menu->adjustSize();
        menu->exec(calendarMenuPosition(this, menu->size()));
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
