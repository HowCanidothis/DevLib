pragma Singleton
import QtQuick 2.15
import DevLib.ThemeEngine 1.0

// The QML look: the colors come from WidgetsThemeManager (ThemeEngine singleton, the same tokens as @cTheme.* of the
// style sheets) and follow the theme, the light / dark mode and Appearance at once (ThemeEngine.changed after every
// applied style). The comments name the QSS variable of aispaces_dark.qss / aispaces_light.qss with the same value.
QtObject {
    readonly property var tokens: ThemeEngine.colors
    readonly property bool dark: ThemeEngine.dark

    // Text
    readonly property color text: tokens.textDefault                // ctext.active
    readonly property color textLabel: tokens.textSecondaryOpaque   // ctext.label: read-only fields, field captions (web secondary 70%)
    readonly property color textDisabled: tokens.textDisabledOpaque // ctext.disabled
    readonly property color accent: tokens.accent                   // ctext.1: focused label, checked box, selection
    readonly property color onAccent: tokens.onAccent               // text on an accent fill
    readonly property color warning: tokens.warning                 // web warning (Vuetify theme): warnings in a form
    readonly property color error: tokens.error                     // web error (Vuetify theme): a required empty / invalid field

    // Fills
    readonly property color background: tokens.surface              // cbg.2 (web card)
    readonly property color pageBackground: tokens.background       // cbg.1 (web app background)
    readonly property color controlBackground: tokens.surfaceLowest // cbg.control: input fields
    readonly property color popupBackground: tokens.surfaceOverlay  // cbg.3: menus and popups (web v-menu)
    readonly property color hover: tokens.surfaceHover              // cbg.hover: hovered / pressed button
    readonly property color listHover: dark ? tokens.transparentBg8 : tokens.hoverBg // cWeb.listHover: hovered item of a popup list
    readonly property color selection: tokens.selectionBg           // web --ai-selection-bg: selected list item
    readonly property color selectionText: tokens.selectionText     // web --ai-selection-text
    readonly property color disabledBackground: tokens.fillDisabled // cbg.disabled: disabled button
    readonly property color nestedCard: tokens.transparentBg3       // cbg.widget (web nested card, ink 3%): a card in a card

    // Borders
    readonly property color border: tokens.borderStrong             // cbr.normal
    readonly property color fieldLine: tokens.textFieldEnabled      // cWeb.fieldLine: underlined field line
    readonly property color fieldLineReadOnly: tokens.transparentBg16 // cWeb.fieldLineReadOnly: read-only field line
    readonly property color borderHover: tokens.textDefault         // cbr.hover
    readonly property color borderFocus: tokens.accent              // cbr.inputActive

    // Icons
    readonly property color icon: dark ? "#c8c8c8" : "#787878"      // cIcon.f1: combo box arrow, unchecked box
    readonly property real iconDisabledOpacity: dark ? 0.5 : 0.38   // cIcon.disabledOpacity

    // Font (pixel sizes)
    readonly property string fontFamily: "Titillium Web"
    readonly property int fontText: 14                   // cFont.text: inputs, check boxes (web font-size-root 14px)
    readonly property int fontSmall: 14                  // cFont.small: buttons
    readonly property int fontCaption: 12                // cWeb.labelFont: field captions above the value
    readonly property int fontTitle: 20                  // cFont.title: QLabel[Title=true]

    // Geometry
    readonly property int radius: 8                      // cRadius.1
    readonly property int widgetRadius: ThemeEngine.radius // cAppearance.radius: Corner rounding of the Appearance panel
    readonly property int widgetGap: ThemeEngine.widgetGap // cAppearance.widgetGap
    readonly property int rowHeight: ThemeEngine.rowHeight // cAppearance.rowHeight: table row of the grid density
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
    readonly property int formGutter: 16                 // web v-col ai-col-pad (8px each side): space between the columns and rows of a form
    readonly property int formPadding: 8                 // web v-form pa-2: padding of a form in its card
    readonly property int messageSpacing: 6              // web .v-input__details padding-top: the error text under a field

    // Filled field tile (Cloud .ai-filled-form, vuetify-global.scss): settings forms and drawers. A field is a filled tile
    // when an item above it declares "property bool filledForm: true" (the container class of the web); elsewhere it
    // stays underlined.
    readonly property color filledBackground: tokens.transparentBg4 // rgba(on-surface, 0.04)
    readonly property color filledHover: tokens.transparentBg6      // rgba(on-surface, 0.06) on hover
    readonly property color filledBorder: tokens.cardBorder         // 1px var(--ai-card-border)
    // The caption: ONE color for both stacks - ThemeEngine.tile.captionColor (textSecondaryOpaque), the color of the Widgets tile
    // caption (web.qss QLabel#label[a_tileCaption]); textLabel (the same token) without tile metrics
    readonly property color filledLabelColor: tile !== undefined && tile !== null && tile.captionColor !== undefined ? tile.captionColor : textLabel

    // The tile geometry has ONE source (user decision 19.12, spec A 2.1 / 2.5): WidgetsTileMetrics of WidgetsThemeManager,
    // read through ThemeEngine.tile - the numbers the Widgets tiles (WidgetsFieldTileBase) lay out with, so the QML and the
    // Widgets tiles match by construction and one value there (WidgetsTileMetrics::DefaultHeight / SetTileHeight, e.g.
    // 48 -> 40) switches both. ThemeEngine.tile is a constant object whose properties notify (tile height, Corner rounding).
    // The numbers after the metric name are only a fallback (Cloud L48) for a ThemeEngine without tile metrics.
    readonly property var tile: ThemeEngine.tile
    function tileMetric(name, fallback) {
        return tile !== undefined && tile !== null && typeof tile[name] === "number" ? tile[name] : fallback
    }
    readonly property int filledHeight: tileMetric("filledHeight", 48)            // a one-line tile with the caption inside (Cloud comfortable 48)
    readonly property int filledCompactHeight: tileMetric("filledCompactHeight", 30) // a tile without a caption (.v-field--no-label)
    readonly property int filledBorderWidth: tileMetric("filledBorder", 1)        // the tile border
    readonly property int filledPadding: tileMetric("filledPadding", 8)           // --v-field-padding-start / end
    readonly property int filledTextLeft: tileMetric("filledTextLeft", 9)         // caption and value x: border + padding
    readonly property int filledPrependTextLeft: tileMetric("filledPrependTextLeft", 42) // caption and value x after a prepend icon (calendar)
    readonly property int filledPrependCenterX: tileMetric("filledPrependCenterX", 24)   // the prepend icon center x
    readonly property int filledIconSize: tileMetric("filledIconSize", 20)        // the prepend / append icons (calendar, arrow, clear)
    readonly property int filledAppendSpacing: tileMetric("filledAppendSpacing", 4) // between the value and an append icon
    readonly property int filledAppendInset: filledTextLeft                       // the append icons end at w - 9 (the padding of the value)
    readonly property real filledIconOpacity: 0.7                                 // .v-input__prepend opacity .7
    readonly property int filledLabelTop: tileMetric("filledLabelTop", 6)         // the raised caption line top: baseline ~18 (L40: 2 / ~14)
    readonly property int filledLabelFont: tileMetric("filledLabelFont", 11)      // the raised caption: 11px
    readonly property real filledLabelOpacity: tileMetric("filledLabelOpacity", 0.7) // the web caption opacity (filledLabelColor is it, opaque)
    readonly property int filledValueTop: tileMetric("filledValueTop", 19)        // the value line top: baseline ~35 (L40: 14 / ~30)
    readonly property int filledValueLine: tileMetric("filledValueLine", 22)      // the value line height
    readonly property int filledValueBottom: tileMetric("filledValueBottom", filledHeight - filledValueTop - filledValueLine) // 7 (L40: 4)
    readonly property int filledCompactValueLine: tileMetric("filledCompactValueLine", 20)
    readonly property int filledMessageIndent: tileMetric("filledMessageIndent", 9) // .v-input__details padding-inline: 9px
    readonly property int filledMessageFont: tileMetric("filledMessageFont", 11)  // the hint / error text under the tile
    readonly property real disabledOpacity: tileMetric("disabledOpacity", 0.5)    // vuetify.ts disabled-opacity: one dimming of a disabled tile
    readonly property int radiusControl: tileMetric("radiusControl", Math.min(Math.round(widgetRadius * 1.5), 18)) // --ai-radius-control
    readonly property int radiusCompact: tileMetric("radiusCompact", Math.min(widgetRadius, 18)) // the compact tile: min(widget radius, 18)

    // The Cloud toggle (vuetify-global.scss .v-switch): the metrics of the drawer switch rows, the theme colors
    readonly property int switchControl: tileMetric("switchControl", 40)          // --v-selection-control-size
    readonly property int switchTrackWidth: tileMetric("switchTrackWidth", 36)
    readonly property int switchTrackHeight: tileMetric("switchTrackHeight", 20)
    readonly property int switchThumb: tileMetric("switchThumb", 16)
    readonly property int switchTextGap: tileMetric("switchTextGap", 6)           // track -> text
    readonly property color switchTrackOff: tokens.switchTrackOff !== undefined ? tokens.switchTrackOff
                                          : dark ? Qt.rgba(1, 1, 1, 0.24) : Qt.rgba(120 / 255, 120 / 255, 128 / 255, 0.32) // --ai-switch-track-off
    readonly property color switchThumbColor: tokens.switchThumb !== undefined ? tokens.switchThumb : "#ffffff" // --ai-switch-thumb

    // True when an ancestor of the item declares filledForm: true (Cloud: the field is inside .ai-filled-form).
    // A binding over it follows reparenting: every parent read is a dependency.
    function inFilledForm(item) {
        for(var p = item ? item.parent : null; p; p = p.parent) {
            if(p.filledForm === true) {
                return true
            }
        }
        return false
    }
}
