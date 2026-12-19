import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// Radio button with a text, the look of the web radio (Vuetify v-radio: a ring, a dot when checked, accent color).
// The state comes from the model: selected (a binding, e.g. props.mode.index === 1); a click emits activated() - the
// handler writes the model (props.mode.index = 1), the button then shows the bound state again (also when the model
// rejected the change). Buttons of one group are not auto-exclusive: each follows its own binding.
// editable: false - read-only (a locked form): a click or a key changes nothing, the button keeps its normal colors;
// enabled: false stays for inactive or computed options only (dimmed).
// objectName: the name of the former QRadioButton (autotests: FindButton(name), Click(), checked).
RadioButton {
    id: root

    property bool selected: false
    property bool editable: true

    signal activated()

    checked: selected
    autoExclusive: false
    padding: Theme.controlSpacing
    spacing: Theme.controlPadding
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontText
    focusPolicy: editable ? Qt.StrongFocus : Qt.NoFocus

    onToggled: {
        if(root.editable) {
            root.activated()
        }
        checked = Qt.binding(function() { return root.selected })
    }

    readonly property color indicatorColor: !enabled ? Theme.textDisabled : checked ? Theme.accent : Theme.icon

    // mdi-radiobox-blank / mdi-radiobox-marked of the web (24x24 view box: ring 2px, dot 10px)
    indicator: Item {
        x: root.leftPadding
        y: root.topPadding + (root.availableHeight - height) / 2
        implicitWidth: Theme.iconSize
        implicitHeight: Theme.iconSize

        Rectangle {
            anchors.centerIn: parent
            width: parent.width * 0.84
            height: width
            radius: width / 2
            color: "transparent"
            border.width: 2
            border.color: root.indicatorColor

            Rectangle {
                anchors.centerIn: parent
                width: parent.width * 0.5
                height: width
                radius: width / 2
                color: root.indicatorColor
                visible: root.checked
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

    // Read-only: swallows the clicks before the button toggles itself
    MouseArea {
        anchors.fill: parent
        z: 1
        enabled: !root.editable
        acceptedButtons: Qt.AllButtons
        cursorShape: Qt.ArrowCursor
    }
}
