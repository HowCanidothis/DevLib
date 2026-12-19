import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// Check box with a text, the look of QCheckBox in style/style.qss.
// Two-way binding by the user: checked: props.<name>; onToggled: props.<name> = checked
// (onToggled is emitted for user changes only, a change from the model does not write back).
// editable: false - read-only (a locked form): a click or a key changes nothing, the box keeps its normal colors (as EnumField
// and RadioGroupField); enabled: false stays for inactive or computed options only (dimmed).
CheckBox {
    id: root

    property bool editable: true

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    padding: Theme.controlSpacing
    spacing: Theme.controlSpacing
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontText
    focusPolicy: editable ? Qt.StrongFocus : Qt.NoFocus
    // Read-only: the state does not move (no toggled(), so the view does not write the model); otherwise the default order
    nextCheckState: function() {
        if(!editable) {
            return checkState
        }
        if(tristate) {
            return (checkState + 1) % 3
        }
        return checkState === Qt.Checked ? Qt.Unchecked : Qt.Checked
    }

    readonly property color indicatorColor: !enabled ? Theme.textDisabled : checked ? Theme.accent : Theme.icon

    // checkbox-blank-outline.svg / checkbox-checked.svg of StylesModule (20x20 view box)
    indicator: Item {
        x: root.leftPadding
        y: root.topPadding + (root.availableHeight - height) / 2
        implicitWidth: Theme.iconSize
        implicitHeight: Theme.iconSize

        Rectangle {
            anchors.centerIn: parent
            width: parent.width * 0.75
            height: width
            radius: 2
            color: "transparent"
            border.width: 2
            border.color: root.indicatorColor

            Rectangle {
                anchors.centerIn: parent
                width: parent.width * 0.55
                height: width
                color: root.indicatorColor
                visible: root.checked
            }
        }
    }

    contentItem: Text {
        text: root.text
        font: root.font
        leftPadding: root.indicator.width + root.spacing
        color: !root.enabled ? Theme.textDisabled : root.activeFocus ? Theme.accent : Theme.text
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    // Read-only: swallows the clicks before the box toggles itself (the binding of checked stays intact)
    MouseArea {
        anchors.fill: parent
        z: 1
        enabled: !root.editable
        acceptedButtons: Qt.AllButtons
        cursorShape: Qt.ArrowCursor
    }
}
