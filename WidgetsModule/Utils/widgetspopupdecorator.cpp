#include "widgetspopupdecorator.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFocusEvent>
#include <QMenu>
#include <QPushButton>
#include <QStyle>
#include <QSurfaceFormat>
#include <QWindow>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")
#endif

const char* WidgetsPopupDecorator::RolePropertyName = "role";
const char* WidgetsPopupDecorator::RoundedPropertyName = "a_nativeRounded";
const char* WidgetsPopupDecorator::NoRoundingPropertyName = "a_noNativeRounding";

namespace {

const char* KeyFocusPropertyName = "a_keyFocus"; // the button got the focus from the keyboard: the focus ring is shown
const char* RolePreparedPropertyName = "a_rolePrepared"; // the letter spacing and the focus policy of a role are set
const qreal RoleLetterSpacing = 0.5; // Cloud .save / .cancel (Settings mockup): letter-spacing 0.5px, QSS has no letter-spacing

#ifdef Q_OS_WIN
bool isWindows11()
{
    // RtlGetVersion: GetVersionEx reports the version of the manifest, not of the system
    using RtlGetVersionFunction = LONG (WINAPI*)(PRTL_OSVERSIONINFOW);
    auto* ntdll = ::GetModuleHandleW(L"ntdll.dll");
    if(ntdll == nullptr) {
        return false;
    }
    auto rtlGetVersion = reinterpret_cast<RtlGetVersionFunction>(::GetProcAddress(ntdll, "RtlGetVersion"));
    if(rtlGetVersion == nullptr) {
        return false;
    }
    RTL_OSVERSIONINFOW info = {};
    info.dwOSVersionInfoSize = sizeof(info);
    if(rtlGetVersion(&info) != 0) {
        return false;
    }
    return info.dwMajorVersion > 10 || (info.dwMajorVersion == 10 && info.dwBuildNumber >= 22000);
}

void setRoundCorners(WId id)
{
    // DWMWA_WINDOW_CORNER_PREFERENCE and DWMWCP_ROUND of the Windows 11 SDK: own constants, older SDKs lack these enum values
    const DWORD cornerPreferenceAttribute = 33;
    DWORD preference = 2;
    ::DwmSetWindowAttribute(reinterpret_cast<HWND>(id), cornerPreferenceAttribute, &preference, sizeof(preference));
}
#endif

bool isPopupType(Qt::WindowType type)
{
    switch(type) {
    case Qt::Dialog:
    case Qt::Sheet:
    case Qt::Drawer:
    case Qt::Popup:
    case Qt::Tool:
    case Qt::ToolTip:
        return true;
    default:
        return false;
    }
}

bool needsRounding(const QWidget* window)
{
    if(!WidgetsPopupDecorator::IsNativeRoundingAvailable() || !window->isWindow()) {
        return false;
    }
    // Translucent windows paint their own rounded shape (the styled menus, tool tip arrows); overlay hints are not pop-ups
    if(window->property(WidgetsPopupDecorator::NoRoundingPropertyName).toBool() || window->testAttribute(Qt::WA_TranslucentBackground)
       || window->windowFlags().testFlag(Qt::WindowTransparentForInput)) {
        return false;
    }
    const auto type = window->windowType();
    if(type == Qt::Window) {
        // A floating dock panel is a pop-up of its own; the main window and the other plain windows keep their corners
        return window->inherits("DockFloatingWindow");
    }
    return isPopupType(type);
}

void repolish(QWidget* widget)
{
    auto* style = widget->style();
    style->unpolish(widget);
    style->polish(widget);
    widget->update();
}

void markRounded(QWidget* window, bool polished)
{
    if(window->property(WidgetsPopupDecorator::RoundedPropertyName).toBool()) {
        return;
    }
    window->setProperty(WidgetsPopupDecorator::RoundedPropertyName, true);
    if(!polished || !window->testAttribute(Qt::WA_WState_Polished)) {
        return;
    }
    repolish(window);
    // The edge of a combo box list is drawn by its view (dialogs.qss: QComboBoxPrivateContainer[a_nativeRounded=true] QAbstractItemView)
    for(auto* view : window->findChildren<QAbstractItemView*>(QString(), Qt::FindDirectChildrenOnly)) {
        repolish(view);
    }
}

bool isRole(const QAbstractButton* button)
{
    return WidgetsPopupDecorator::GetButtonRole(button) != WidgetsPopupDecorator::Role::None;
}

// The letter spacing (a font of the widget: QSS has no letter-spacing, the QSS font keeps it) and the keyboard-only focus
void prepareRoleButton(QAbstractButton* button)
{
    if(button->property(RolePreparedPropertyName).toBool()) {
        return;
    }
    button->setProperty(RolePreparedPropertyName, true);
    QFont font;
    font.setLetterSpacing(QFont::AbsoluteSpacing, RoleLetterSpacing);
    button->setFont(font);
    button->setFocusPolicy(Qt::TabFocus);
    if(button->testAttribute(Qt::WA_WState_Polished)) {
        repolish(button); // the QSS font again over the font set above
    }
}

}

WidgetsPopupDecorator::WidgetsPopupDecorator()
    : m_installed(false)
{
}

WidgetsPopupDecorator& WidgetsPopupDecorator::GetInstance()
{
    static WidgetsPopupDecorator result;
    return result;
}

void WidgetsPopupDecorator::Install()
{
    if(m_installed) {
        return;
    }
    m_installed = true;
    qApp->installEventFilter(this);
}

bool WidgetsPopupDecorator::IsNativeRoundingAvailable()
{
#ifdef Q_OS_WIN
    static const bool result = isWindows11() && !qEnvironmentVariableIsSet("AISPACES_NO_ROUNDED_POPUPS");
    return result;
#else
    return false;
#endif
}

void WidgetsPopupDecorator::SetButtonRole(QAbstractButton* button, Role role)
{
    Q_ASSERT(button != nullptr);
    QVariant value;
    switch(role) {
    case Role::Primary: value = QStringLiteral("primary"); break;
    case Role::Danger: value = QStringLiteral("danger"); break;
    case Role::Secondary: value = QStringLiteral("secondary"); break;
    case Role::Cancel: value = QStringLiteral("cancel"); break;
    case Role::None: break;
    }
    if(button->property(RolePropertyName) == value) {
        return;
    }
    button->setProperty(RolePropertyName, value);
    if(role != Role::None && !button->property(RolePreparedPropertyName).toBool()) {
        prepareRoleButton(button); // repolishes a polished button
    } else if(button->testAttribute(Qt::WA_WState_Polished)) {
        repolish(button);
    }
}

WidgetsPopupDecorator::Role WidgetsPopupDecorator::GetButtonRole(const QAbstractButton* button)
{
    const auto value = button->property(RolePropertyName).toString();
    if(value == QStringLiteral("primary")) {
        return Role::Primary;
    }
    if(value == QStringLiteral("danger")) {
        return Role::Danger;
    }
    if(value == QStringLiteral("secondary")) {
        return Role::Secondary;
    }
    if(value == QStringLiteral("cancel")) {
        return Role::Cancel;
    }
    return Role::None;
}

WidgetsPopupDecorator::Role WidgetsPopupDecorator::RoleFromDialogButtonRole(int dialogButtonBoxRole)
{
    switch(dialogButtonBoxRole) {
    case QDialogButtonBox::AcceptRole:
    case QDialogButtonBox::YesRole:
    case QDialogButtonBox::ApplyRole:
        return Role::Primary;
    case QDialogButtonBox::DestructiveRole:
        return Role::Danger;
    case QDialogButtonBox::RejectRole:
    case QDialogButtonBox::NoRole:
    case QDialogButtonBox::HelpRole:
    case QDialogButtonBox::ResetRole:
        return Role::Cancel;
    default:
        return Role::None; // ActionRole: not a button of the confirm row
    }
}

void WidgetsPopupDecorator::ApplyButtonBoxRoles(QDialogButtonBox* box)
{
    Q_ASSERT(box != nullptr);
    const auto buttons = box->buttons();
    // One blue action: Apply next to OK / Yes takes the Cancel style
    bool hasAccept = false;
    for(auto* button : buttons) {
        const auto role = box->buttonRole(button);
        hasAccept = hasAccept || role == QDialogButtonBox::AcceptRole || role == QDialogButtonBox::YesRole;
    }
    bool hasPrimary = false;
    bool hasDanger = false;
    QPushButton* cancel = nullptr;
    for(auto* button : buttons) {
        const auto boxRole = box->buttonRole(button);
        auto role = RoleFromDialogButtonRole(boxRole);
        if(boxRole == QDialogButtonBox::ApplyRole && hasAccept) {
            role = Role::Cancel;
        }
        // A role set by the dialog itself wins
        if(button->property(RolePropertyName).isValid()) {
            role = GetButtonRole(button);
        } else {
            SetButtonRole(button, role);
        }
        hasPrimary = hasPrimary || role == Role::Primary;
        hasDanger = hasDanger || role == Role::Danger;
        if(cancel == nullptr && (boxRole == QDialogButtonBox::RejectRole || boxRole == QDialogButtonBox::NoRole)) {
            cancel = qobject_cast<QPushButton*>(button);
        }
    }
    // A delete confirmation: Enter is the safe Cancel, not the red action
    if(hasDanger && !hasPrimary && cancel != nullptr) {
        cancel->setDefault(true);
    }
}

bool WidgetsPopupDecorator::eventFilter(QObject* watched, QEvent* event)
{
    switch(event->type()) {
    case QEvent::Polish:
        // Before the style polishes the window: the QSS of a_nativeRounded applies at once. Menus are decided when shown: the
        // styled menus become translucent in their own Polish filter (WidgetsObserver::EnableStyledMenus).
        if(watched->isWidgetType()) {
            auto* widget = static_cast<QWidget*>(watched);
            if(widget->isWindow() && qobject_cast<QMenu*>(widget) == nullptr && needsRounding(widget)) {
                markRounded(widget, false);
            }
        }
        break;
    case QEvent::Show:
    case QEvent::WinIdChange:
        if(watched->isWidgetType()) {
            auto* widget = static_cast<QWidget*>(watched);
            if(widget->isWindow()) {
                decorateWidgetWindow(widget, event->type() == QEvent::Show);
            } else if(event->type() == QEvent::Show) {
                // Children are shown before their window: the roles are set before the dialog appears
                auto* box = qobject_cast<QDialogButtonBox*>(widget);
                if(box != nullptr) {
                    ApplyButtonBoxRoles(box);
                }
            }
        } else if(event->type() == QEvent::Show && watched->isWindowType()) {
            decorateQuickWindow(static_cast<QWindow*>(watched));
        }
        break;
    case QEvent::FocusIn:
    case QEvent::FocusOut: {
        // The focus ring of a role button is for the keyboard only (QSS [a_keyFocus=true]): a dialog gives the initial focus
        // to its default / first button (ActiveWindowFocusReason, OtherFocusReason) - no ring until Tab / Shift+Tab.
        auto* button = qobject_cast<QPushButton*>(watched);
        if(button != nullptr && isRole(button)) {
            const auto reason = static_cast<QFocusEvent*>(event)->reason();
            const bool keyFocus = event->type() == QEvent::FocusIn
                                  && (reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason || reason == Qt::ShortcutFocusReason);
            if(button->property(KeyFocusPropertyName).toBool() != keyFocus) {
                button->setProperty(KeyFocusPropertyName, keyFocus);
                repolish(button);
            }
        }
        break;
    }
    default:
        break;
    }
    return false;
}

void WidgetsPopupDecorator::decorateWidgetWindow(QWidget* window, bool shown) const
{
    if(shown && (qobject_cast<QDialog*>(window) != nullptr || window->windowType() == Qt::Dialog)) {
        // Roles set without SetButtonRole (.ui property, ApplyStyleProperty) get the letter spacing and the focus policy here
        for(auto* button : window->findChildren<QAbstractButton*>()) {
            if(isRole(button)) {
                prepareRoleButton(button);
            }
        }
    }
    if(!needsRounding(window)) {
        return;
    }
    if(shown) {
        markRounded(window, true);
    }
#ifdef Q_OS_WIN
    if(window->testAttribute(Qt::WA_WState_Created) && window->internalWinId() != 0) {
        setRoundCorners(window->internalWinId());
    }
#endif
}

void WidgetsPopupDecorator::decorateQuickWindow(QWindow* window) const
{
    // QML windows of their own (Qt.Popup, Qt.ToolTip ...); the windows of the QWidget windows are handled above
    if(!IsNativeRoundingAvailable() || window->inherits("QWidgetWindow") || window->property(NoRoundingPropertyName).toBool()) {
        return;
    }
    // A transparent window (DevLib PopupWindow.qml) paints its own rounded plate
    if(window->format().hasAlpha() || window->flags().testFlag(Qt::WindowTransparentForInput) || !isPopupType(window->type())) {
        return;
    }
#ifdef Q_OS_WIN
    if(window->handle() != nullptr) {
        setRoundCorners(window->winId());
    }
#endif
}
