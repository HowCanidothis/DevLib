import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// Label over a combo box, as WidgetsComboBoxLayout with a combo box connector.
// field: object of QmlProperties::BindEnum / BindIndex (props.<name>: index, names); undefined until the name is
// bound, the combo box is empty then. The index is written when the user picks an item.
// disabledIndices: items that cannot be picked (shown dimmed), as WidgetComboboxWrapper::DisableStandardItems.
// objectName of the field: the name of the former WidgetsComboBoxLayout; the combo box inside is "combobox" as in that
// layout (autotests: FindComponent(name).FindComboBox("combobox"), FindComboBox(name) finds it too).
ColumnLayout {
    id: root

    property string label
    property var field
    property var disabledIndices: []

    readonly property bool bound: !!field

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    spacing: Theme.labelSpacing

    function isDisabled(index) {
        return disabledIndices.indexOf(index) !== -1
    }

    Text {
        text: root.label
        color: combo.activeFocus || combo.popup.visible ? Theme.accent : Theme.textLabel
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        elide: Text.ElideRight
        Layout.fillWidth: true
    }

    ComboBox {
        id: combo
        objectName: "combobox"
        Layout.fillWidth: true
        model: root.bound ? root.field.names : []
        currentIndex: root.bound ? root.field.index : -1
        leftPadding: 0 // the value starts under the caption, as on the web
        rightPadding: Theme.dropDownWidth + Theme.controlSpacing
        topPadding: 0
        bottomPadding: 0
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontText

        // A new model (names retranslated) resets currentIndex inside ComboBox: take the bound index again
        onModelChanged: currentIndex = Qt.binding(function() { return root.bound ? root.field.index : -1 })
        onActivated: function(index) {
            if(!root.bound) {
                return
            }
            // A disabled item: write the current index back, the bridge notifies and the binding shows it again
            root.field.index = root.isDisabled(index) ? root.field.index : index
        }

        contentItem: Text {
            text: combo.displayText
            font: combo.font
            color: combo.enabled ? Theme.text : Theme.textDisabled
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        indicator: Item {
            x: combo.width - width
            width: Theme.dropDownWidth
            height: combo.height

            // arrow-down.svg of StylesModule (16x16 view box)
            Canvas {
                property color color: combo.enabled ? Theme.icon : Theme.textDisabled
                anchors.centerIn: parent
                width: Theme.iconSize
                height: Theme.iconSize
                onColorChanged: requestPaint()
                onPaint: {
                    var ctx = getContext("2d")
                    var scale = width / 16
                    ctx.reset()
                    ctx.fillStyle = color
                    ctx.beginPath()
                    ctx.moveTo(4.667 * scale, 6.667 * scale)
                    ctx.lineTo(8 * scale, 10 * scale)
                    ctx.lineTo(11.333 * scale, 6.667 * scale)
                    ctx.closePath()
                    ctx.fill()
                }
            }
        }

        // Underlined field as on the web: see MeasurementField
        background: Item {
            implicitHeight: Theme.controlHeight

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: combo.activeFocus || combo.popup.visible ? 2 : 1
                color: !combo.enabled ? Theme.fieldLineReadOnly
                     : combo.activeFocus || combo.popup.visible ? Theme.borderFocus
                     : combo.hovered ? Theme.borderHover : Theme.fieldLine
            }
        }

        delegate: ItemDelegate {
            id: item
            width: combo.popup.availableWidth
            enabled: !root.isDisabled(index)
            highlighted: combo.highlightedIndex === index
            leftPadding: Theme.controlPadding
            rightPadding: Theme.controlPadding
            font: combo.font

            contentItem: Text {
                text: modelData
                font: combo.font
                color: !item.enabled ? Theme.textDisabled : index === combo.currentIndex ? Theme.accent : Theme.text
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }

            background: Rectangle {
                implicitHeight: Theme.controlHeight
                radius: Theme.radius
                color: item.highlighted && item.enabled ? Theme.listHover : "transparent"
            }
        }

        popup.y: combo.height // below the field, as the widget combo box (Fusion opens it over the field)
        popup.background: Rectangle {
            radius: Theme.radius
            color: Theme.popupBackground
            border.width: 0
        }
    }
}
