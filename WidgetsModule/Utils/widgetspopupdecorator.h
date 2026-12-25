#ifndef WIDGETSPOPUPDECORATOR_H
#define WIDGETSPOPUPDECORATOR_H

#include <QObject>

class QAbstractButton;
class QDialogButtonBox;
class QWidget;
class QWindow;

// The look of the application pop-ups, set once for every window (an application event filter, WPSClient main.cpp):
// - Windows 11 rounded corners: dialogs, menus, combo box lists, tool tips, tool windows and other pop-ups get
//   the DWM corner preference DWMWCP_ROUND (the native rounding with the native shadow) when their native window is created
//   or shown. Windows 10 and older keep square corners. A rounded widget window gets the style property a_nativeRounded=true:
//   the pop-up QSS (aispaces/dialogs.qss) drops its own square edge there. Not rounded: the main window and other plain
//   windows, windows with WA_TranslucentBackground (they paint their own rounded shape: the styled menus, QML popups),
//   overlay hints (WindowTransparentForInput) and windows with the property a_noNativeRounding=true.
// - Dialog button roles: the style property role = "primary" (the blue action), "danger" (the same button in red:
//   delete, remove, discard), "secondary" (one more action next to the blue one: a light fill) or "cancel" (text only). QDialogButtonBox / QMessageBox buttons get it from their button role
//   when the box is shown; WidgetsDialog and the custom dialogs set it with SetButtonRole. A button with a role gets the
//   Cloud letter spacing (QSS has none) and takes the focus from the keyboard only (Tab): the QSS focus ring shows for the
//   keyboard focus, not after a click.
// Switched off (square corners everywhere) with the environment variable AISPACES_NO_ROUNDED_POPUPS.
class WidgetsPopupDecorator : public QObject
{
    using Super = QObject;
public:
    enum class Role
    {
        None,
        Primary,
        Danger,
        Secondary,
        Cancel
    };

    static WidgetsPopupDecorator& GetInstance();

    // Installs the application event filter; repeated calls do nothing
    void Install();

    // Windows 11 (build 22000+) and not switched off
    static bool IsNativeRoundingAvailable();

    static const char* RolePropertyName; // "role"
    static const char* RoundedPropertyName; // "a_nativeRounded"
    static const char* NoRoundingPropertyName; // "a_noNativeRounding"

    static void SetButtonRole(QAbstractButton* button, Role role);
    static Role GetButtonRole(const QAbstractButton* button);
    static Role RoleFromDialogButtonRole(int dialogButtonBoxRole); // QDialogButtonBox::ButtonRole
    // Roles of the box buttons; with a red action and no blue one the safe default (Enter) is Cancel
    static void ApplyButtonBoxRoles(QDialogButtonBox* box);

private:
    WidgetsPopupDecorator();

    bool eventFilter(QObject* watched, QEvent* event) override;

    void decorateWidgetWindow(QWidget* window, bool shown) const;
    void decorateQuickWindow(QWindow* window) const;

    bool m_installed;
};

#endif // WIDGETSPOPUPDECORATOR_H
