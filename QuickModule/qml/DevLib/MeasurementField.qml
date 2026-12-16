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
ColumnLayout {
    id: root

    property string label
    property var field
    property bool editable: true

    readonly property bool bound: !!field
    readonly property string displayText: bound ? format(field.value, field.precision) : ""
    property bool dirty: false // the text was edited and is not written yet

    property bool mandatory: false // the web rules.required ("required" is a keyword of QML 5.15)
    property string errorText
    readonly property bool hasError: errorText !== "" || (mandatory && input.text.trim() === "")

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
        leftPadding: 0 // the value starts under the caption, as on the web
        rightPadding: Theme.controlPadding
        topPadding: 0
        bottomPadding: 0
        verticalAlignment: TextInput.AlignVCenter
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontText
        color: !enabled ? Theme.textDisabled : readOnly ? Theme.textLabel : Theme.text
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
        // Not focused: the start of a long value is shown (the end is clipped), as the web input; the cursor
        // position is the scroll of TextInput.
        onTextChanged: if(!activeFocus) cursorPosition = 0
        onActiveFocusChanged: if(!activeFocus) cursorPosition = 0
        Keys.onUpPressed: root.stepBy(1)
        Keys.onDownPressed: root.stepBy(-1)

        // Underlined field as on the web (Vuetify variant underlined): no fill, a line under the value,
        // white on hover, 2px accent on focus, a dimmed line when read-only
        background: Item {
            implicitHeight: Theme.controlHeight

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: input.activeFocus && !input.readOnly ? 2 : 1
                color: root.hasError && input.enabled ? Theme.error
                     : input.readOnly || !input.enabled ? Theme.fieldLineReadOnly
                     : input.activeFocus ? Theme.borderFocus
                     : input.hovered ? Theme.borderHover : Theme.fieldLine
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
        font.pixelSize: Theme.fontCaption
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
        Layout.topMargin: Theme.messageSpacing - root.spacing
    }
}
