import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// A caption over radio buttons in a row (the web v-radio-group inline: "Number by", Geographic / Map / None), one choice of
// model (a list of texts). The state comes from the model: currentIndex (a binding, e.g. props.mode.index); a click emits
// activated(index) - the handler writes the model (props.mode.index = index), the buttons then show the bound index again
// (also when the model rejected the change), as RadioField.
// editable: false - read-only: a click changes nothing (the buttons keep their colors, as a web read-only group).
// plate: the web radioGroupWrapper of the location cards - the nested card background (white 3%) with pa-2 around the row.
// itemObjectNames: objectName of each button by index (autotests: FindButton(name)); "radio<index>" when not given.
ColumnLayout {
    id: root

    property string label
    property var model: []
    property int currentIndex: -1
    property bool editable: true
    property bool plate: false
    property int itemSpacing: 32 // mr-8 of the web radios in a row
    property var itemObjectNames: []

    signal activated(int index)

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    spacing: Theme.labelSpacing

    Text {
        text: root.label
        visible: root.label !== ""
        color: Theme.textLabel
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        elide: Text.ElideRight
        Layout.fillWidth: true
    }

    Rectangle {
        Layout.fillWidth: true
        implicitWidth: buttons.implicitWidth + 2 * padding
        implicitHeight: buttons.implicitHeight + 2 * padding
        color: root.plate ? Theme.nestedCard : "transparent"

        readonly property int padding: root.plate ? Theme.formPadding : 0

        Row {
            id: buttons
            x: parent.padding
            y: parent.padding
            spacing: root.itemSpacing

            Repeater {
                model: root.model

                RadioField {
                    objectName: index < root.itemObjectNames.length ? root.itemObjectNames[index] : "radio" + index
                    text: modelData
                    selected: index === root.currentIndex
                    leftPadding: 0
                    topPadding: 8 // a 36px row, the web v-radio of density comfortable
                    bottomPadding: 8
                    focusPolicy: root.editable ? Qt.StrongFocus : Qt.NoFocus
                    onActivated: {
                        if(root.editable) {
                            root.activated(index)
                        }
                    }
                }
            }
        }
    }
}
