#ifndef WIDGETSSEGMENTEDBUTTONS_H
#define WIDGETSSEGMENTEDBUTTONS_H

#include <QStringList>

class QBoxLayout;
class QButtonGroup;

// The segmented switch of the web (ButtonsGroup: v-btn-toggle ai-group-accent, mandatory): High / Low, Left / Right,
// Curve-Hold / Hold-Curve. The look of the page tabs of the Data Browser header (web.qss, QFrame#SegmentedGroup): a primary 12%
// plate (2px padding, radius 8), items 24px high sharing the width, the checked item bg-secondary, 1px dividers between the
// items, hidden next to the checked one.
class WidgetsSegmentedButtons
{
public:
    // Adds the group to the layout. The buttons are checkable QPushButtons of an exclusive QButtonGroup (its parent is the
    // plate): the id of a button is the index of its text, buttons() go in the order of texts; objectName of a button - its
    // text without spaces. The first button is checked (a mandatory group); the caller binds the state (setChecked /
    // idToggled, or a push button connector by the buttons).
    static QButtonGroup* Create(QBoxLayout* layout, const QStringList& texts);
};

#endif // WIDGETSSEGMENTEDBUTTONS_H
