import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// Switch with a text, the Cloud toggle (vuetify-global.scss .v-switch, CLOUD-15501) as the drawer switches of the widgets
// (web.qss QWidget[a_drawer=true] QCheckBox, spec A 1.3 / 2.5.6): a 36x20 pill track in the middle of a 40x40 control, a white
// 16px knob inside it (2px inset, the travel +-8 from the center, shadow 0 1px 3px); on - the accent track, off - the theme
// switch-track-off; the text 6px after the track (the label 4px after the 40px control). Disabled: the whole switch dimmed
// once (Theme.disabledOpacity, Vuetify disabled-opacity); a disabled switch that is on keeps the accent track, as
// .v-selection-control--disabled.v-selection-control--dirty of the web.
// Two-way binding by the user: checked: props.<name>; onToggled: props.<name> = checked (toggled() is emitted for user
// changes only, a change from the model does not write back).
// editable: false - read-only (a locked form): a click, a drag or a key changes nothing, the switch keeps its normal colors;
// enabled: false stays for inactive or computed options only (dimmed).
// objectName: the name of the former QCheckBox (autotests: FindButton(name), Click(), checked).
Switch {
    id: root

    // The metrics of the drawer switch rows (WidgetsTileMetrics through Theme, the same as the Widgets drawer switches)
    readonly property int controlSize: Theme.switchControl     // 40: --v-selection-control-size of .v-switch
    readonly property int trackWidth: Theme.switchTrackWidth   // 36: .v-switch__track min-width
    readonly property int trackHeight: Theme.switchTrackHeight // 20: .v-switch__track height
    readonly property int thumbSize: Theme.switchThumb         // 16: .v-switch__thumb
    readonly property int thumbInset: (trackHeight - thumbSize) / 2 // 2px: the knob inside the track
    property bool editable: true

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    padding: 0
    // .v-switch .v-label padding-inline-start 4px: the text switchTextGap (6) after the track, the track is centered in the control
    spacing: Theme.switchTextGap - (controlSize - trackWidth) / 2
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontText
    hoverEnabled: editable
    focusPolicy: editable ? Qt.StrongFocus : Qt.NoFocus
    // Disabled: one dimming of the whole switch, the colors stay (Vuetify .v-selection-control--disabled)
    opacity: enabled ? 1.0 : Theme.disabledOpacity

    indicator: Item {
        x: root.leftPadding
        y: root.topPadding + (root.availableHeight - height) / 2
        implicitWidth: root.controlSize
        implicitHeight: root.controlSize

        // Track: 36x20 in the middle of the 40x40 control
        Rectangle {
            id: track
            x: (parent.width - width) / 2
            y: (parent.height - height) / 2
            width: root.trackWidth
            height: root.trackHeight
            radius: height / 2
            color: root.checked ? Theme.accent : Theme.switchTrackOff
        }

        // The knob shadow (box-shadow 0 1px 3px rgba(0,0,0,.25)): a soft disc 1px lower and wider, no layer / effect
        Rectangle {
            x: thumb.x - 1
            y: thumb.y
            width: thumb.width + 2
            height: width
            radius: width / 2
            color: Qt.rgba(0, 0, 0, 0.18)
        }

        // Knob: 16px, white (switch-thumb), 2px inside the track; off at the start, on at the end of the track
        Rectangle {
            id: thumb
            x: track.x + (root.checked ? track.width - width - root.thumbInset : root.thumbInset)
            y: track.y + root.thumbInset
            width: root.thumbSize
            height: width
            radius: width / 2
            color: Theme.switchThumbColor

            Behavior on x {
                NumberAnimation { duration: 150 }
            }
        }
    }

    contentItem: Text {
        text: root.text
        font: root.font
        leftPadding: root.indicator.width + root.spacing
        // the drawer switch of the widgets is a QCheckBox: its text takes the accent with the focus (style.qss QCheckBox:focus)
        color: root.activeFocus ? Theme.accent : Theme.text
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    // Read-only: swallows the clicks and drags before the switch toggles itself (the binding of checked stays intact)
    MouseArea {
        anchors.fill: parent
        z: 1
        enabled: !root.editable
        acceptedButtons: Qt.AllButtons
        cursorShape: Qt.ArrowCursor
    }
}
