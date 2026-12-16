import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// Label over a combo box, as WidgetsComboBoxLayout with a combo box connector.
// field: object of QmlProperties::BindEnum / BindIndex (props.<name>: index, names); undefined until the name is
// bound, the combo box is empty then. The index is written when the user picks an item.
// The list opens in a top-level window (PopupWindow): it is not clipped by a low QQuickWidget form.
// disabledIndices: items that cannot be picked (shown dimmed), as WidgetComboboxWrapper::DisableStandardItems.
// objectName of the field: the name of the former WidgetsComboBoxLayout; the combo box inside is "combobox" as in that
// layout (autotests: FindComponent(name).FindComboBox("combobox"), FindComboBox(name) finds it too).
// mandatory: no item picked (not bound or the index -1) is an error; errorText: an error from the model. An error colors
// the caption and the line (Theme.error) and shows the text under the field, as StringField.
ColumnLayout {
    id: root

    property string label
    property var field
    property var disabledIndices: []

    readonly property bool bound: !!field

    property bool mandatory: false // the web rules.required ("required" is a keyword of QML 5.15)
    property string errorText
    property string placeholderText // shown dimmed while no item is picked (the index -1)
    readonly property bool hasError: errorText !== "" || (mandatory && combo.currentIndex < 0)

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    spacing: Theme.labelSpacing

    function isDisabled(index) {
        return disabledIndices.indexOf(index) !== -1
    }

    // A pick in the list: as a pick in the combo box (a disabled item keeps the index)
    function choose(index) {
        dropDown.close()
        if(!bound || index < 0) {
            return
        }
        field.index = isDisabled(index) ? field.index : index
    }

    Text {
        text: root.label
        color: root.hasError ? Theme.error : combo.activeFocus || dropDown.visible ? Theme.accent : Theme.textLabel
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
            readonly property bool showPlaceholder: combo.currentIndex < 0 && root.placeholderText !== ""
            text: showPlaceholder ? root.placeholderText : combo.displayText
            font: combo.font
            color: !combo.enabled || showPlaceholder ? Theme.textDisabled : Theme.text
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
                height: combo.activeFocus || dropDown.visible ? 2 : 1
                color: root.hasError && combo.enabled ? Theme.error
                     : !combo.enabled ? Theme.fieldLineReadOnly
                     : combo.activeFocus || dropDown.visible ? Theme.borderFocus
                     : combo.hovered ? Theme.borderHover : Theme.fieldLine
            }
        }

        // The list of ComboBox is a Popup drawn inside the QQuickWidget (clipped in a low form): it only opens the list window
        popup: Popup {
            width: 0
            height: 0
            padding: 0
            background: null
            onAboutToShow: dropDown.toggle()
            onOpened: close()
        }
    }

    // The list: a top-level window under the field (the web v-select menu: pa-2, rounded items, the current item accent)
    PopupWindow {
        id: dropDown
        anchorItem: combo
        minimumContentWidth: combo.width - 2 * padding

        onAboutToShow: {
            list.currentIndex = combo.currentIndex
            list.positionViewAtIndex(Math.max(0, combo.currentIndex), ListView.Center)
        }

        ListView {
            id: list
            anchors.fill: parent
            implicitHeight: Math.min(count * Theme.controlHeight, 300)
            clip: true
            focus: true
            boundsBehavior: Flickable.StopAtBounds
            model: combo.model
            ScrollBar.vertical: ScrollBar {}
            Keys.onReturnPressed: root.choose(currentIndex)
            Keys.onEnterPressed: root.choose(currentIndex)

            delegate: ItemDelegate {
                id: item
                width: list.width
                enabled: !root.isDisabled(index)
                highlighted: hovered || ListView.isCurrentItem
                hoverEnabled: true
                leftPadding: Theme.controlPadding
                rightPadding: Theme.controlPadding
                font: combo.font
                onClicked: root.choose(index)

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
        }
    }

    // The error under the field: see StringField
    Text {
        text: root.errorText !== "" ? root.errorText : qsTr("Required field")
        visible: root.hasError
        color: Theme.error
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
        Layout.topMargin: Theme.messageSpacing - root.spacing
    }
}
