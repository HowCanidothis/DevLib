import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import DevLib 1.0

// Label over a text input, as WidgetsLineEditLayout with a line edit connector; the underlined look of MeasurementField.
// text: the value to show (a binding, e.g. props.<name>). accepted(text) is emitted on Enter or focus loss if the text
// was edited: the handler writes it (props.<name> = text), then the field shows the bound text again (what the model
// accepted). A model change while typing does not replace the typed text.
// editable: false - read-only (the value dimmed, as MeasurementField); enabled: false dims the input only.
// objectName of the field: the name of the former WidgetsLineEditLayout; the input inside is "lineedit" as in that layout
// (autotests: FindComponent(name).FindLineEdit("lineedit"), FindLineEdit(name) finds it too).
// mandatory: an empty text is an error; errorText: an error from the model (e.g. a validation message). An error colors the
// caption and the line (Theme.error) and shows the text under the field, as a web field with rules (Vuetify error state).
ColumnLayout {
    id: root

    property string label
    property string text
    property bool editable: true
    property alias placeholderText: input.placeholderText
    property alias validator: input.validator
    property alias inputItem: input
    property alias inputObjectName: input.objectName // "spinbox" where autotests read a number (former spin box layout)

    property bool dirty: false // the text was edited and is not accepted yet

    property bool mandatory: false // the web rules.required ("required" is a keyword of QML 5.15)
    property string errorText
    // The typed text counts: the error shows while typing, as the web rules (validate on input)
    readonly property bool hasError: errorText !== "" || (mandatory && input.text.trim() === "")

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
        leftPadding: 0 // the value starts under the caption, as on the web
        rightPadding: Theme.controlPadding
        topPadding: 0
        bottomPadding: 0
        verticalAlignment: TextInput.AlignVCenter
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontText
        color: !enabled ? Theme.textDisabled : readOnly ? Theme.textLabel : Theme.text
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
        // Not focused: the start of a long value is shown (the end is clipped), as the web input; the cursor
        // position is the scroll of TextInput.
        onTextChanged: if(!activeFocus) cursorPosition = 0
        onActiveFocusChanged: if(!activeFocus) cursorPosition = 0
        Keys.onEscapePressed: root.restore()

        // Underlined field as on the web: see MeasurementField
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
    }

    // The error under the field (web .v-messages: 12px, error color, 6px under the line)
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
