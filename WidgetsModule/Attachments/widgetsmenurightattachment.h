#ifndef WIDGETSMENURIGHTATTACHMENT_H
#define WIDGETSMENURIGHTATTACHMENT_H

class QAbstractButton;
class QMenu;

// The menu of button (QPushButton::setMenu) opens under the button with the right edges aligned (Cloud v-menu "bottom end"),
// inside the window and the screen. Once per menu.
class WidgetsMenuRightAttachment
{
public:
    static void Attach(QMenu* menu, QAbstractButton* button);
};

#endif // WIDGETSMENURIGHTATTACHMENT_H
