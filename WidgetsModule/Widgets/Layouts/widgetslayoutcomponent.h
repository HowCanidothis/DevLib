#ifndef WIDGETSLAYOUTCOMPONENT_H
#define WIDGETSLAYOUTCOMPONENT_H

class QBoxLayout;
class QComboBox;
class QWidget;

// The field layouts derive from WidgetsFieldTileBase (widgetsfieldtile.h): it binds its editor (the states), lays the tile out and
// paints it; WidgetsFilledForm::Set marks a container whose tiles are Filled.
// A long value of a non-editable combo box is painted elided (Cloud: text-overflow ellipsis) instead of cut at the arrow; a value
// that fits keeps the paint of the combo box. Once per combo box. Defined in widgetsfieldtile.cpp (the tile binds its combo box; a
// bare combo box of a drawer gets it from WidgetsDrawer when the drawer adopts a form).
void WidgetsComboBoxElideText(QComboBox* comboBox);

template<class T>
struct WidgetsLayoutComponent {
    T* Widget;

    WidgetsLayoutComponent(const QString& name)
        : Widget(new T())
    {
        Widget->setObjectName(name);
    }
    void Detach()
    {
        delete Widget;
    }
};

#endif // WIDGETSLAYOUTCOMPONENT_H
