import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// Label over a text input, as WidgetsLineEditLayout with a line edit connector; the underlined look of MeasurementField.
// text: the value to show (a binding, e.g. props.<name>). accepted(text) is emitted on Enter or focus loss if the text
// was edited: the handler writes it (props.<name> = text), then the field shows the bound text again (what the model
// accepted). A model change while typing does not replace the typed text.
// editable: false - read-only (the value dimmed, as MeasurementField; a filled tile keeps the normal contrast); enabled: false
// dims the input only.
// objectName of the field: the name of the former WidgetsLineEditLayout; the input inside is "lineedit" as in that layout
// (autotests: FindComponent(name).FindLineEdit("lineedit"), FindLineEdit(name) finds it too).
// mandatory: an empty text is an error; errorText: an error from the model (e.g. a validation message). An error colors the
// caption and the line (Theme.error) and shows the text under the field, as a web field with rules (Vuetify error state).
// filled: a filled tile with the caption inside (Cloud .ai-filled-form) instead of the underline; by default true inside
// an item with filledForm: true (Theme.inFilledForm). The tile has the geometry and the states of the Widgets tile
// (WidgetsFieldTileBase, spec A 2.2): the metrics come from the same WidgetsTileMetrics (Theme.filled*), the value line is
// the value rect of the tile (the caret never reaches the caption). disabled - the whole tile dimmed once
// (Theme.disabledOpacity), read-only - normal contrast, no hover fill, no focus border, an arrow cursor.
ColumnLayout {
    id: root

    property string label
    property string text
    property bool editable: true
    // R1-82: the hint over a field made read-only by the padlock of its form (editable: false on an enabled field; the computed fields
    // are enabled: false and get none). Set it empty for a field read-only for another reason.
    property string lockedToolTip: qsTr("Locked %1 click the padlock to edit").arg("\u2014")
    property alias placeholderText: input.placeholderText
    property alias validator: input.validator
    property alias inputItem: input
    property alias inputObjectName: input.objectName // "spinbox" where autotests read a number (former spin box layout)

    property bool dirty: false // the text was edited and is not accepted yet

    property bool mandatory: false // the web rules.required ("required" is a keyword of QML 5.15)
    property string errorText
    // The typed text counts: the error shows while typing, as the web rules (validate on input)
    readonly property bool hasError: errorText !== "" || (mandatory && input.text.trim() === "")
    property bool filled: Theme.inFilledForm(root)

    signal accepted(string text)

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    spacing: Theme.labelSpacing

    // Shows the bound text again: also when the accepted text equals the old one or was rejected
    function restore() {
        dirty = false
        input.text = Qt.binding(function() { return root.text })
    }

    function commit() {
        if(!dirty) {
            return
        }
        var typed = input.text
        restore()
        if(!input.readOnly) {
            root.accepted(typed)
        }
    }

    Text {
        visible: !root.filled // the tile shows the caption inside
        text: root.label
        color: root.hasError ? Theme.error : input.activeFocus ? Theme.accent : Theme.textLabel
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        elide: Text.ElideRight
        Layout.fillWidth: true
    }

    TextField {
        id: input
        objectName: "lineedit"
        Layout.fillWidth: true
        text: root.text
        readOnly: !root.editable
        selectByMouse: true
        // R1-82: the padlock hint while the form is locked (lockedToolTip)
        ToolTip.visible: hovered && !root.editable && enabled && root.lockedToolTip !== ""
        ToolTip.text: root.lockedToolTip
        ToolTip.delay: 500
        // The tile: the value rect of the Widgets tile (x = border + padding, y = valueTop, valueLine high), the value starts
        // under the caption; the underlined field: no padding
        leftPadding: root.filled ? Theme.filledTextLeft : 0
        rightPadding: root.filled ? Theme.filledTextLeft : Theme.controlPadding
        topPadding: root.filled ? Theme.filledValueTop : 0
        bottomPadding: root.filled ? Theme.filledValueBottom : 0
        // The tile height is the metric, not the font line (a taller line box must not make the QML tile 1px higher)
        implicitHeight: root.filled ? Theme.filledHeight
                                    : Math.max(implicitBackgroundHeight + topInset + bottomInset, contentHeight + topPadding + bottomPadding)
        verticalAlignment: TextInput.AlignVCenter
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontText
        // Disabled tile: one dimming of the whole tile (fill, caption, value), as the Widgets tile (QPainter::setOpacity)
        opacity: root.filled && !enabled ? Theme.disabledOpacity : 1.0
        // read-only: the dimmed value of the underlined field; a tile keeps the normal contrast (Cloud readonly), a disabled
        // tile too - the tile opacity dims it, the value is not dimmed twice
        color: root.filled ? Theme.text : !enabled ? Theme.textDisabled : readOnly ? Theme.textLabel : Theme.text
        placeholderTextColor: Theme.textDisabled
        selectionColor: Theme.accent
        selectedTextColor: Theme.text

        onTextEdited: {
            if(!root.dirty) {
                // Break the binding: a model change while typing must not replace the text (restore() binds again)
                text = text
                root.dirty = true
            }
        }
        onEditingFinished: root.commit()
        // Read-only: an arrow instead of the text cursor (Vuetify readonly)
        HoverHandler {
            enabled: input.readOnly
            cursorShape: Qt.ArrowCursor
        }
        // Not focused: the start of a long value is shown (the end is clipped), as the web input; the cursor
        // position is the scroll of TextInput.
        onTextChanged: if(!activeFocus) cursorPosition = 0
        onActiveFocusChanged: if(!activeFocus) cursorPosition = 0
        // Esc takes back the typed text; with nothing to take back (or read-only) it passes to the form / dialog
        Keys.onEscapePressed: function(event) {
            if(input.readOnly || !root.dirty) {
                event.accepted = false
                return
            }
            root.restore()
        }

        // Underlined field as on the web, or the filled tile: see MeasurementField
        background: Item {
            // Cloud: disabled (computed / inactive) - a dimmed tile (the control opacity); read-only (a locked form) - normal
            // contrast, no hover
            readonly property bool dimmed: !input.enabled
            implicitHeight: root.filled ? Theme.filledHeight : Theme.controlHeight

            Rectangle {
                visible: !root.filled
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: input.activeFocus && !input.readOnly ? 2 : 1
                color: root.hasError && input.enabled ? Theme.error
                     : input.readOnly || !input.enabled ? Theme.fieldLineReadOnly
                     : input.activeFocus ? Theme.borderFocus
                     : input.hovered ? Theme.borderHover : Theme.fieldLine
            }

            Rectangle {
                visible: root.filled
                anchors.fill: parent
                radius: Math.min(Theme.radiusControl, height / 2)
                color: input.hovered && !parent.dimmed && !input.readOnly ? Theme.filledHover : Theme.filledBackground
                border.width: Theme.filledBorderWidth
                border.color: root.hasError && input.enabled ? Theme.error
                            : input.activeFocus && !input.readOnly ? Theme.borderFocus : Theme.filledBorder
            }

            // The caption rect of the Widgets tile: x = the value x, y = captionTop (raised); an empty field without focus
            // shows it in the value font, vertically centered. Focus does not accent it (as v-text-field, spec A 2.5.3).
            Text {
                readonly property bool raised: input.text !== "" || input.activeFocus || input.placeholderText !== ""
                visible: root.filled
                x: input.leftPadding
                y: raised ? Theme.filledLabelTop : Math.round((parent.height - height) / 2)
                width: parent.width - input.leftPadding - input.rightPadding
                text: root.label
                color: root.hasError && input.enabled ? Theme.error : Theme.filledLabelColor
                font.family: Theme.fontFamily
                font.pixelSize: raised ? Theme.filledLabelFont : Theme.fontText
                elide: Text.ElideRight
            }
        }
    }

    // The error under the field (web .v-messages: 12px, error color, 6px under the line)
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
