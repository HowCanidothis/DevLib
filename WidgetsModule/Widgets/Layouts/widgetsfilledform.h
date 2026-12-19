#ifndef WIDGETSFILLEDFORM_H
#define WIDGETSFILLEDFORM_H

#include <QEvent>

class QWidget;

// The filled form container (Cloud .ai-filled-form): the field tiles (WidgetsFieldTileBase) inside a container with the dynamic
// property a_filledForm=true are filled tiles. Declarative: the property in the .ui (Designer: Add dynamic property) or in the
// constructor of the container before its children. A container that gets the property after its tiles were built calls Set: the
// tiles get the ContainerChanged event and resolve their variant again (no repolish of the subtree: GL / QML views crashed on it).
class WidgetsFilledForm
{
public:
    // Sent to every tile of a container whose a_filledForm changed (WidgetsFieldTileBase handles it)
    static QEvent::Type ContainerChanged();
    static void Set(QWidget* container, bool filled = true);
    // An ancestor of the widget (not the widget itself) has a_filledForm=true
    static bool IsInFilledForm(const QWidget* widget);
    // The widget is a field tile or lies inside one, below the container (the tile restyles its caption and editor itself)
    static bool IsInsideFieldTile(const QWidget* widget, const QWidget* container);
    // The plain controls of a form that got a_drawer / a_filledForm after they were polished (an adopted drawer form, an unwrapped
    // bound drawer): Qt caches the matched rules per widget, so the switches, titles, separators and bare editors are repolished
    // once and the bare combo boxes elide their value (with the tooltip). Never a whole subtree (GL / QML views crash on it) and
    // never the field tiles (WidgetsFilledForm::Set / ContainerChanged). The one helper of WidgetsDrawer::Adopt and
    // WidgetsToolBar::BindDrawerButton (CR4-08).
    static void AdoptBareControls(QWidget* container);
};

#endif // WIDGETSFILLEDFORM_H
