import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Shapes 1.15
import DevLib 1.0

// Label over a combo box, as WidgetsComboBoxLayout with a combo box connector.
// field: object of QmlProperties::BindEnum / BindIndex (props.<name>: index, names); undefined until the name is
// bound, the combo box is empty then. The index is written when the user picks an item.
// The list opens in a top-level window (PopupWindow): it is not clipped by a low QQuickWidget form.
// picked(index): the user picked an item, after the write (a change from the model does not emit it).
// disabledIndices: items that cannot be picked (shown dimmed), as WidgetComboboxWrapper::DisableStandardItems.
// objectName of the field: the name of the former WidgetsComboBoxLayout; the combo box inside is "combobox" as in that
// layout (autotests: FindComponent(name).FindComboBox("combobox"), FindComboBox(name) finds it too).
// mandatory: no item picked (not bound or the index -1) is an error; errorText: an error from the model. An error colors
// the caption and the line (Theme.error) and shows the text under the field, as StringField.
// filled: a filled tile with the caption inside instead of the underline (Cloud .ai-filled-form), see MeasurementField; the
// arrow is the append icon of the Widgets tile (Theme.filledIconSize, right edge Theme.filledAppendInset from the tile
// edge, vertically centered). Read-only (a locked form): no arrow and no indent for it, the list does not open (spec A Q4).
ColumnLayout {
    id: root

    property string label
    property var field
    property var disabledIndices: []
    // false - read-only (a locked form, Cloud readonly): the value is shown, the list does not open; unlike enabled: false
    // (an inactive field: dimmed) a read-only tile keeps the normal contrast without the hover fill and the focus border
    property bool editable: true
    // R1-82: the hint over a field made read-only by the padlock of its form (editable: false on an enabled field; the computed fields
    // are enabled: false and get none). Set it empty for a field read-only for another reason.
    property string lockedToolTip: qsTr("Locked %1 click the padlock to edit").arg("\u2014")

    readonly property bool bound: !!field

    property bool mandatory: false // the web rules.required ("required" is a keyword of QML 5.15)
    property string errorText
    property string placeholderText // shown dimmed while no item is picked (the index -1)
    readonly property bool hasError: errorText !== "" || (mandatory && combo.currentIndex < 0)
    property bool filled: Theme.inFilledForm(root)

    signal picked(int index)

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    spacing: Theme.labelSpacing

    function isDisabled(index) {
        return disabledIndices.indexOf(index) !== -1
    }

    // A pick in the list: as a pick in the combo box
    function choose(index) {
        dropDown.close()
        pick(index)
    }

    function pick(index) {
        if(!bound || index < 0 || !editable) {
            return
        }
        if(isDisabled(index)) {
            // Write the current index back: the bridge notifies and the binding shows it again
            field.index = field.index
            return
        }
        field.index = index
        picked(index)
    }

    Text {
        visible: !root.filled // the tile shows the caption inside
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
        // The tile: the value rect of the Widgets tile, ending before the append arrow (append icon + spacing); read-only:
        // no arrow, the value runs to the padding. The underlined field: the drop-down room as the Widgets combo box.
        leftPadding: root.filled ? Theme.filledTextLeft : 0
        rightPadding: !root.filled ? Theme.dropDownWidth + Theme.controlSpacing
                    : root.editable ? Theme.filledAppendInset + Theme.filledIconSize + Theme.filledAppendSpacing
                    : Theme.filledTextLeft
        topPadding: root.filled ? Theme.filledValueTop : 0
        bottomPadding: root.filled ? Theme.filledValueBottom : 0
        implicitHeight: root.filled ? Theme.filledHeight
                                    : Math.max(implicitBackgroundHeight + topInset + bottomInset,
                                               implicitContentHeight + topPadding + bottomPadding,
                                               implicitIndicatorHeight + topPadding + bottomPadding)
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontText
        focusPolicy: root.editable ? Qt.StrongFocus : Qt.NoFocus
        // R1-82: the padlock hint while the form is locked (lockedToolTip)
        ToolTip.visible: hovered && !root.editable && enabled && root.lockedToolTip !== ""
        ToolTip.text: root.lockedToolTip
        ToolTip.delay: 500
        // Disabled tile: one dimming of the whole tile (fill, caption, value, arrow), as the Widgets tile
        opacity: root.filled && !enabled ? Theme.disabledOpacity : 1.0
        // Read-only: the keys do not change the item
        // Read-only: only the keys that open the list or change the item are taken; Tab, Return, Escape and the shortcuts pass
        // (as LocalPropertiesComboBoxConnector::BlockInputWhenLocked, CR3-06)
        Keys.onPressed: function(event) {
            if(root.editable) {
                return
            }
            switch(event.key) {
            case Qt.Key_Space:
            case Qt.Key_F4:
            case Qt.Key_Up:
            case Qt.Key_Down:
            case Qt.Key_PageUp:
            case Qt.Key_PageDown:
            case Qt.Key_Home:
            case Qt.Key_End:
                event.accepted = true
                break
            default:
                // keyboard search: a printable character picks an item
                event.accepted = event.text.length > 0 && event.text.charCodeAt(0) >= 32 && event.text.charCodeAt(0) !== 127
                        && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier))
                break
            }
        }

        // A new model (names retranslated) resets currentIndex inside ComboBox: take the bound index again
        onModelChanged: currentIndex = Qt.binding(function() { return root.bound ? root.field.index : -1 })
        onActivated: function(index) { root.pick(index) }

        contentItem: Text {
            readonly property bool showPlaceholder: combo.currentIndex < 0 && root.placeholderText !== ""
            text: showPlaceholder ? root.placeholderText : combo.displayText
            font: combo.font
            // a tile: the normal value also when disabled or read-only (the tile opacity dims a disabled one once)
            color: showPlaceholder ? Theme.textDisabled
                 : root.filled ? Theme.text
                 : !combo.enabled ? Theme.textDisabled
                 : !root.editable ? Theme.textLabel : Theme.text // read-only underlined: dimmed, as StringField
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        indicator: Item {
            // The tile: the append rect of the Widgets tile (right edge at Theme.filledAppendInset, .v-field__append-inner
            // padding-inline-end); the underlined field: the drop-down of the combo box
            x: root.filled ? combo.width - width - Theme.filledAppendInset : combo.width - width
            width: root.filled ? Theme.filledIconSize : Theme.dropDownWidth
            height: combo.height
            // Read-only (a locked form): no arrow, as a locked Widgets combo box / tile (spec A Q4); the tile drops the indent
            // for it too (rightPadding)
            visible: root.editable

            // arrow-down.svg of StylesModule (16x16 view box: the triangle 4.667..11.333 x 6.667..10). Drawn as the lower half of a
            // square turned by 45 degrees in a clipping item, not a Shape: the ShapePath fill kept the light-theme color after a
            // switch to dark (R3-01: 120 instead of 200) as the calendar Shape did. Not a Canvas either (lost its painting when the
            // page was reused, WP2-07). Theme.icon: the color of the Widgets arrow-down.svg (a live binding of ThemeEngine.dark).
            Item {
                id: arrow
                readonly property real unit: Theme.iconSize / 16
                readonly property real side: 6.667 * unit / Math.SQRT2 // the square whose diagonal is the triangle base
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: (8.333 - 8) * unit // the triangle center (y 8.333) in the 16px box
                width: 6.667 * unit
                height: 3.333 * unit
                clip: true

                Rectangle {
                    width: arrow.side
                    height: arrow.side
                    x: (arrow.width - width) / 2
                    y: -height / 2
                    rotation: 45
                    antialiasing: true
                    color: combo.enabled || root.filled ? Theme.icon : Theme.textDisabled // a disabled tile: the tile opacity
                }
            }
        }

        // Underlined field as on the web, or the filled tile: see MeasurementField
        background: Item {
            readonly property bool focused: (combo.activeFocus || dropDown.visible) && root.editable
            implicitHeight: root.filled ? Theme.filledHeight : Theme.controlHeight

            Rectangle {
                visible: !root.filled
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: parent.focused ? 2 : 1
                color: root.hasError && combo.enabled ? Theme.error
                     : !combo.enabled || !root.editable ? Theme.fieldLineReadOnly
                     : parent.focused ? Theme.borderFocus
                     : combo.hovered ? Theme.borderHover : Theme.fieldLine
            }

            Rectangle {
                visible: root.filled
                anchors.fill: parent
                radius: Math.min(Theme.radiusControl, height / 2)
                color: combo.hovered && combo.enabled && root.editable ? Theme.filledHover : Theme.filledBackground
                border.width: Theme.filledBorderWidth
                border.color: root.hasError && combo.enabled ? Theme.error
                            : parent.focused ? Theme.borderFocus : Theme.filledBorder
            }

            // The caption rect of the Widgets tile (up to the append arrow), see StringField; not accented on focus
            Text {
                readonly property bool raised: combo.currentIndex >= 0 || root.placeholderText !== "" || parent.focused
                visible: root.filled
                x: combo.leftPadding
                y: raised ? Theme.filledLabelTop : Math.round((parent.height - height) / 2)
                width: parent.width - combo.leftPadding - combo.rightPadding
                text: root.label
                color: root.hasError && combo.enabled ? Theme.error : Theme.filledLabelColor
                font.family: Theme.fontFamily
                font.pixelSize: raised ? Theme.filledLabelFont : Theme.fontText
                elide: Text.ElideRight
            }
        }

        // The list of ComboBox is a Popup drawn inside the QQuickWidget (clipped in a low form): it only opens the list window
        popup: Popup {
            width: 0
            height: 0
            padding: 0
            background: null
            onAboutToShow: if(root.editable) dropDown.toggle()
            onOpened: close()
        }
    }

    // The list: a top-level window under the field (the web v-select menu: pa-2, rounded items, the current item accent)
    PopupWindow {
        id: dropDown
        anchorItem: combo
        offset: 4 // the web v-select menu offset; the list is at least as wide as the tile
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
        font.pixelSize: root.filled ? Theme.filledMessageFont : Theme.fontCaption
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
        Layout.leftMargin: root.filled ? Theme.filledMessageIndent : 0
        Layout.topMargin: Theme.messageSpacing - root.spacing
    }
}
