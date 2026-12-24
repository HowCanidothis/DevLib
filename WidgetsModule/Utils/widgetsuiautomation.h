#ifndef WIDGETSUIAUTOMATION_H
#define WIDGETSUIAUTOMATION_H

#include <QObject>
#include <QPointer>

class QWidget;

// UI automation server for tools (screenshots for visual audits, test scripts): a local socket (on Windows the named
// pipe \\.\pipe\aispaces-ui-<pid>), one JSON object per line in both directions. Works in the background: mouse and key
// events go through QWindowSystemInterface as if they came from the platform, without the system cursor and without
// bringing the window to the front; screenshots are QWidget::grab (a covered window, no foreign toasts).
// Started only for automation runs: the environment variable AISPACES_UI_AUTOMATION is set. Built only into debug and
// profile builds (WidgetsModule.pri: release defines WIDGETS_NO_UI_AUTOMATION, StartIfEnabled returns nullptr there).
// Commands: see the comment at WidgetsUiAutomation::handle in the .cpp.
class WidgetsUiAutomation : public QObject
{
public:
    // The main window: target of commands without "window" and the base of composite screenshots.
    static WidgetsUiAutomation* StartIfEnabled(QWidget* mainWindow, QObject* parent);
    static QString ServerName();

private:
    WidgetsUiAutomation(QWidget* mainWindow, QObject* parent);

    QPointer<QWidget> m_mainWindow;
};

#endif // WIDGETSUIAUTOMATION_H
