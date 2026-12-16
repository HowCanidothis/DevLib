pragma Singleton
import QtQuick 2.15

// Dark theme: values of the tokens in libs/DevLib/StylesModule/aispaces_dark.qss and of the rules in style/style.qss
// (token names in the comments). One place for the QML look; the light theme is not supported yet.
QtObject {
    // Text
    readonly property color text: "#ffffff"              // ctext.active
    readonly property color textLabel: "#bcbcbc"         // ctext.label: read-only fields, field captions (web secondary 70%)
    readonly property color textDisabled: "#8f8f8f"      // ctext.disabled (web: white 50%)
    readonly property color accent: "#3ea6ff"            // ctext.1: focused label, checked box, selection
    readonly property color warning: "#fb8c00"           // web warning (Vuetify theme): warnings in a form
    readonly property color error: "#ff5252"             // web error (Vuetify theme): a required empty / invalid field

    // Fills
    readonly property color background: "#202020"        // cbg.2 (web card)
    readonly property color controlBackground: "#121212" // cbg.control: input fields
    readonly property color popupBackground: "#303030"   // cbg.3: menus and popups (web v-menu)
    readonly property color hover: "#303030"             // cbg.hover: hovered / pressed button
    readonly property color listHover: "#14ffffff"       // cWeb.listHover: hovered item of a popup list (white 8%)
    readonly property color disabledBackground: "#3c3c3c" // cbg.disabled: disabled button
    readonly property color nestedCard: "#08ffffff"     // cbg.widget (web --ai-nested-card-background, white 3%): a card in a card

    // Borders
    readonly property color border: "#565656"            // cbr.normal
    readonly property color fieldLine: "#3dffffff"       // cWeb.fieldLine: underlined field line (white 24%)
    readonly property color fieldLineReadOnly: "#29ffffff" // cWeb.fieldLineReadOnly: read-only field line (white 16%)
    readonly property color borderHover: "#ffffff"       // cbr.hover
    readonly property color borderFocus: "#3ea6ff"       // cbr.inputActive

    // Icons
    readonly property color icon: "#c8c8c8"              // cIcon.f1: combo box arrow, unchecked box
    readonly property real iconDisabledOpacity: 0.5      // cIcon.disabledOpacity

    // Font (pixel sizes)
    readonly property string fontFamily: "Titillium Web"
    readonly property int fontText: 14                   // cFont.text: inputs, check boxes (web font-size-root 14px)
    readonly property int fontSmall: 14                  // cFont.small: buttons
    readonly property int fontCaption: 12                // cWeb.labelFont: field captions above the value
    readonly property int fontTitle: 20                  // cFont.title: QLabel[Title=true]

    // Geometry
    readonly property int radius: 8                      // cRadius.1
    readonly property int controlHeight: 32              // cControl.height + 1px border on each side
    readonly property int controlPadding: 8              // cControl.padding
    readonly property int controlSpacing: 4              // cControl.spacing
    readonly property int containerPadding: 8            // cContainer.padding
    readonly property int containerSpacing: 8            // cContainer.spacing
    readonly property int labelSpacing: 8                // label - input in WidgetsDoubleSpinBoxLayout / WidgetsComboBoxLayout
    readonly property int iconSize: 20                   // cControl.iconSize, cControl.imageSize
    readonly property int iconPadding: 6                 // cControl.iconPadding
    readonly property int dropDownWidth: 28              // QComboBox::drop-down: cControl.iconSize + 2 * cControl.spacing
    readonly property int fieldWidth: 120                // preferred width of a field in a form grid
    readonly property int formGutter: 24                 // web v-row / v-col gutter: space between the columns of a form
    readonly property int formPadding: 8                 // web v-form pa-2: padding of a form in its card
    readonly property int messageSpacing: 6              // web .v-input__details padding-top: the error text under a field
}
