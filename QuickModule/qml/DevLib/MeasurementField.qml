import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// Label over a number input, as WidgetsDoubleSpinBoxLayout with a measurement connector.
// field: object of QmlProperties::BindMeasurement (props.<name>: value, unit, precision, step, min, max); undefined
// until the name is bound, the field is empty then. "%un" in label is replaced by the unit, as MEASUREMENT_UN.
// The number is shown with the decimal point of the application locale (QLocale::setDefault in LanguageSettings);
// both '.' and ',' are accepted. The value is written on Enter or focus loss if the text was edited, and by the
// Up / Down keys and the wheel (while focused) by field.step; min / max are applied by the bridge.
// enabled: false dims the input only, the label stays (as a disabled spin box of WidgetsDoubleSpinBoxLayout).
// objectName of the field: the name of the former WidgetsDoubleSpinBoxLayout; the input inside is "spinbox" as the
// spin box of that layout (autotests: FindComponent(name).FindSpinBox("spinbox"), FindSpinBox(name) finds it too).
// mandatory: an empty input (not bound or the text cleared) is an error; errorText: an error from the model (e.g. "0..100").
// An error colors the caption and the line (Theme.error) and shows the text under the field, as StringField.
// filled: a filled tile with the caption inside instead of the underline (Cloud .ai-filled-form): the geometry and the
// states of the Widgets tile, as StringField. Esc takes back the typed text (R3-39), Enter writes it.
ColumnLayout {
    id: root

    property string label
    property var field
    property bool editable: true
    // R1-82: the hint over a field made read-only by the padlock of its form (editable: false on an enabled field; the computed fields
    // are enabled: false and get none). Set it empty for a field read-only for another reason.
    property string lockedToolTip: qsTr("Locked %1 click the padlock to edit").arg("\u2014")

    readonly property bool bound: !!field
    readonly property string displayText: bound ? format(field.value, field.precision) : ""
    property bool dirty: false // the text was edited and is not written yet

    property bool mandatory: false // the web rules.required ("required" is a keyword of QML 5.15)
    property string errorText
    readonly property bool hasError: errorText !== "" || (mandatory && input.text.trim() === "")
    property bool filled: Theme.inFilledForm(root)
    // The unit inside the field after the value (UT4-10; the Widgets tile suffix: the value font, the text color at .7, 4px after
    // the value, ending at the right padding). Follows the unit of the bound field; a label that still carries "%un" keeps the unit
    // in its caption instead (no suffix then). Set it to override.
    property string suffix: bound && label.indexOf("%un") < 0 && field.unit !== undefined && field.unit !== null ? String(field.unit) : ""

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.fieldWidth
    spacing: Theme.labelSpacing

    function format(value, precision) {
        return Number(value).toFixed(Math.max(0, Math.min(20, precision))).replace(".", Qt.locale().decimalPoint)
    }

    function parse(text) {
        var normalized = text.trim().replace(",", ".")
        return /^[-+]?(\d+\.?\d*|\.\d+)$/.test(normalized) ? Number(normalized) : NaN
    }

    // Shows the bound value again: also when the written value equals the old one or the text was invalid
    function restore() {
        dirty = false
        input.text = Qt.binding(function() { return root.displayText })
    }

    function commit() {
        if(!dirty) {
            return
        }
        var value = parse(input.text)
        if(bound && !input.readOnly && !isNaN(value)) {
            field.value = value
        }
        restore()
    }

    function stepBy(steps) {
        if(!bound || input.readOnly) {
            return
        }
        var base = dirty ? parse(input.text) : field.value
        field.value = (isNaN(base) ? field.value : base) + steps * field.step
        restore()
    }

    Text {
        visible: !root.filled // the tile shows the caption inside
        text: root.label.replace("%un", root.bound ? root.field.unit : "")
        color: root.hasError ? Theme.error : input.activeFocus ? Theme.accent : Theme.textLabel
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        elide: Text.ElideRight
        Layout.fillWidth: true
    }

    TextField {
        id: input
        objectName: "spinbox"
        Layout.fillWidth: true
        text: root.displayText
        readOnly: !root.editable
        selectByMouse: true
        // R1-82: the padlock hint while the form is locked (lockedToolTip)
        ToolTip.visible: hovered && !root.editable && enabled && root.lockedToolTip !== ""
        ToolTip.text: root.lockedToolTip
        ToolTip.delay: 500
        // The tile: the value rect of the Widgets tile, see StringField
        leftPadding: root.filled ? Theme.filledTextLeft : 0
        // the value ends before the suffix (the append rect of the Widgets tile), otherwise at the padding
        rightPadding: (root.filled ? Theme.filledTextLeft : Theme.controlPadding)
                      + (suffixText.visible ? suffixText.implicitWidth + Theme.filledAppendSpacing : 0)
        topPadding: root.filled ? Theme.filledValueTop : 0
        bottomPadding: root.filled ? Theme.filledValueBottom : 0
        implicitHeight: root.filled ? Theme.filledHeight
                                    : Math.max(implicitBackgroundHeight + topInset + bottomInset, contentHeight + topPadding + bottomPadding)
        verticalAlignment: TextInput.AlignVCenter
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontText
        // Disabled tile: one dimming of the whole tile, see StringField
        opacity: root.filled && !enabled ? Theme.disabledOpacity : 1.0
        color: root.filled ? Theme.text : !enabled ? Theme.textDisabled : readOnly ? Theme.textLabel : Theme.text
        selectionColor: Theme.accent
        selectedTextColor: Theme.text
        validator: RegularExpressionValidator { regularExpression: /\s*[-+]?\d*[.,]?\d*\s*/ }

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
        // Read-only: the keys pass (no step), as the read-only Widgets spin box
        Keys.onUpPressed: function(event) {
            if(input.readOnly) {
                event.accepted = false
                return
            }
            root.stepBy(1)
        }
        Keys.onDownPressed: function(event) {
            if(input.readOnly) {
                event.accepted = false
                return
            }
            root.stepBy(-1)
        }
        // Esc takes back the typed text; with nothing to take back (or read-only) it passes to the form / dialog
        Keys.onEscapePressed: function(event) {
            if(input.readOnly || !root.dirty) {
                event.accepted = false
                return
            }
            root.restore()
        }

        // Underlined field as on the web (Vuetify variant underlined): no fill, a line under the value,
        // white on hover, 2px accent on focus, a dimmed line when read-only.
        // Filled tile (Cloud .ai-filled-form, vuetify-global.scss; the Widgets tile, spec A 2.2): on-surface 4% (6% on hover),
        // 1px card border, rounded radius-control, no underline; the border primary on focus, error on an error; the caption
        // inside at the top (11px, textSecondaryOpaque, not accented on focus), centered while the field is empty; a disabled
        // tile is dimmed once (the control opacity), a read-only one keeps the normal contrast without the hover fill and the
        // focus border (Cloud readonly).
        background: Item {
            // Cloud: disabled (computed / inactive) - a dimmed tile; read-only (a locked form) - normal contrast, no hover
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

            // The unit suffix: on the value line, right-aligned at the padding (WidgetsFieldTileBase suffix rect)
            Text {
                id: suffixText
                // Cloud: not while the empty tile shows its caption as the centered placeholder (no value, no focus)
                visible: root.suffix !== "" && (!root.filled || input.text !== "" || input.activeFocus)
                text: root.suffix
                anchors.right: parent.right
                anchors.rightMargin: root.filled ? Theme.filledTextLeft : Theme.controlPadding
                y: input.topPadding
                height: Math.max(0, parent.height - input.topPadding - input.bottomPadding)
                verticalAlignment: Text.AlignVCenter
                color: Theme.text
                opacity: Theme.filledLabelOpacity
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontText
            }

            // The caption rect of the Widgets tile, see StringField
            Text {
                readonly property bool raised: input.text !== "" || input.activeFocus
                visible: root.filled
                x: input.leftPadding
                y: raised ? Theme.filledLabelTop : Math.round((parent.height - height) / 2)
                width: parent.width - input.leftPadding - input.rightPadding
                text: root.label.replace("%un", root.bound ? root.field.unit : "")
                color: root.hasError && input.enabled ? Theme.error : Theme.filledLabelColor
                font.family: Theme.fontFamily
                font.pixelSize: raised ? Theme.filledLabelFont : Theme.fontText
                elide: Text.ElideRight
            }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.NoButton
            onWheel: function(wheel) {
                if(!input.activeFocus || wheel.angleDelta.y === 0) {
                    wheel.accepted = false // the parent scrolls
                    return
                }
                root.stepBy(wheel.angleDelta.y > 0 ? 1 : -1)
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
