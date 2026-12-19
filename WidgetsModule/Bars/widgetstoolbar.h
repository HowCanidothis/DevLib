#ifndef WIDGETSTOOLBAR_H
#define WIDGETSTOOLBAR_H

#include <QFrame>
#include <PropertiesModule/internal.hpp>
#include "WidgetsModule/widgetsdeclarations.h"

class WidgetsToolBar : public QFrame
{
    using Super = QFrame;
public:
    struct ButtonInfo {
        QString ObjectName;
        std::function<void(bool)> Handler;
    };
    WidgetsToolBar(QWidget* parent, Qt::Orientation orientation = Qt::Vertical);
    void SetTarget(QWidget* target, QuadTreeF::BoundingRect_Location location);

    class ComponentPlacer* GetComponentPlacer() const;

    class QPushButton* CreateDrawerButton(QWidget* drawer, qint32 drawerSize = WidgetsDrawerWidth());
    QPushButton* CreateButton(const QString& objectName);

    enum class DrawerCloseMode { Linked, Independent };
    // The gear of a settings drawer: the width, open / close (one open drawer at a time), closed at first. The drawer gets the
    // common look: a WidgetsDrawer as is; another widget (a bare .ui form) - wrapped into a WidgetsDrawer (WidgetsDrawer::Wrap; its
    // title label: a QLabel with the property Title=true) when WrapBoundDrawers() and WidgetsDrawer::CanWrap, otherwise the plain
    // look on the form itself (a_drawer, a_filledForm). The returned property belongs to the widget that collapses (the wrapper):
    // address the panel through WidgetsDrawer::ShellOf(form) for its size / visibility in a splitter.
    static LocalPropertyBool* BindDrawerButton(class QAbstractButton* button, QWidget* drawer, qint32 drawerSize = WidgetsDrawerWidth(), DrawerCloseMode mode = DrawerCloseMode::Linked);
    // Resolves the wrapper of a wrapped form (WidgetsDrawer::ShellOf): its title row close button
    static void CreateDrawerCloseButton(QWidget* drawer, class QAbstractButton* toggleButton, LocalPropertyBool* independentExpanded = nullptr);
    // Spec A step 4: BindDrawerButton wraps bare drawers - ON by default. The explicit hide / show of a wrapped form still works
    // (the drawer mirrors it, WidgetsDrawer::Adopt); its size in a splitter goes through WidgetsDrawer::ShellOf.
    static void SetWrapBoundDrawers(bool wrap);
    static bool WrapBoundDrawers();

    LocalPropertyBool* Expanded;
private:
    class QBoxLayout* m_layout;
    Qt::Orientation m_buttonsOrientation;
};

#endif // WidgetsToolBar_H
