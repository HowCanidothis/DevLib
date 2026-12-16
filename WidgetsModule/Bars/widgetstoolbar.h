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
    static LocalPropertyBool* BindDrawerButton(class QAbstractButton* button, QWidget* drawer, qint32 drawerSize = WidgetsDrawerWidth(), DrawerCloseMode mode = DrawerCloseMode::Linked);
    static void CreateDrawerCloseButton(QWidget* drawer, class QAbstractButton* toggleButton, LocalPropertyBool* independentExpanded = nullptr);
    // Web look of a settings drawer (Vuetify fields): in every grid of the drawer a row "label | field" becomes two rows -
    // the caption (a_label) above the field, both over the whole width. Other rows keep their columns.
    static void StackDrawerFields(QWidget* drawer);

    LocalPropertyBool* Expanded;
private:
    class QBoxLayout* m_layout;
    Qt::Orientation m_buttonsOrientation;
};

#endif // WidgetsToolBar_H
