import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// Switch with a text, the look of the web v-switch (Vuetify density compact, vuetify-global.scss) and of the drawer
// switches of the widgets (web.qss, switch-on.svg / switch-off.svg): a 36x14 pill track and a 20px thumb that overhangs it
// in a 40px control; on - primary (the track 60%), off - the track white 30% and a #bdbdbd thumb; disabled - 38%, a disabled
// switch that is on stays primary (dimmed), as .v-selection-control--disabled.v-selection-control--dirty of the web.
// Two-way binding by the user: checked: props.<name>; onToggled: props.<name> = checked (toggled() is emitted for user
// changes only, a change from the model does not write back).
// objectName: the name of the former QCheckBox (autotests: FindButton(name), Click(), checked).
Switch {
    id: root

    readonly property int controlSize: 40 // web: --v-selection-control-size of .v-switch
    readonly property color thumbOff: "#bdbdbd"

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    padding: 0
    topPadding: (controlSize - Theme.iconSize) / 2
    bottomPadding: topPadding
    spacing: 10 // the text 10px after the track, as the drawer switches (web.qss)
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontText
    hoverEnabled: true

    indicator: Item {
        x: root.leftPadding
        y: root.topPadding + (root.availableHeight - height) / 2
        implicitWidth: 40
        implicitHeight: Theme.iconSize
        opacity: root.enabled ? 1.0 : 0.38

        // Track: 36x14 in the middle of the 40x20 box
        Rectangle {
            x: 2
            y: 3
            width: 36
            height: 14
            radius: height / 2
            color: !root.checked ? Qt.rgba(1, 1, 1, 0.3)
                 : root.enabled ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.6) : Theme.accent
        }

        // Thumb: 20px, overhangs the track
        Rectangle {
            x: root.checked ? parent.width - width : 0
            width: Theme.iconSize
            height: width
            radius: width / 2
            color: root.checked ? Theme.accent : root.thumbOff

            Behavior on x {
                NumberAnimation { duration: 150 }
            }
        }
    }

    contentItem: Text {
        text: root.text
        font: root.font
        leftPadding: root.indicator.width + root.spacing
        color: !root.enabled ? Theme.textDisabled : Theme.text
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
