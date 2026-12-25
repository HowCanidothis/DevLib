#ifndef WIDGETSTHEMEMANAGER_H
#define WIDGETSTHEMEMANAGER_H

#include <QColor>
#include <QObject>
#include <QVariantMap>

#include <PropertiesModule/internal.hpp>

// Themes and personalization (AI Driller Cloud CLOUD-15501 / CLOUD-15580): theme palettes, light / dark mode, ambient,
// Appearance settings. The derived tokens are ported from aid-web-vision-app utils/theme/resolveTheme.ts and
// assets/themeModeVariables.ts. QtQSSReader puts them into every style sheet as @cTheme.<token> and
// @cAppearance.<setting> variables (the theme tokens win over the variables of the same name in the main QSS file).

enum class WidgetsThemeMode {
    Light,
    Dark,
    First = Light,
    Last = Dark,
};

template<>
struct EnumHelper<WidgetsThemeMode>
{
    static QStringList GetNames() { return { tr("Light"), tr("Dark") }; }
    Q_DECLARE_TR_FUNCTIONS(EnumHelper)
};

// Cloud gridDensity: the chart grid step (tick scale 1.6 / 1 / 0.6); desktop tables also take the row height from it
enum class WidgetsGridDensity {
    Airy,
    Balanced,
    Dense,
    First = Airy,
    Last = Dense,
};

template<>
struct EnumHelper<WidgetsGridDensity>
{
    static QStringList GetNames() { return { tr("Airy"), tr("Balanced"), tr("Dense") }; }
    Q_DECLARE_TR_FUNCTIONS(EnumHelper)
};

enum class WidgetsControlsVisibility {
    Hover,
    Always,
    First = Hover,
    Last = Always,
};

template<>
struct EnumHelper<WidgetsControlsVisibility>
{
    static QStringList GetNames() { return { tr("On hover"), tr("Always") }; }
    Q_DECLARE_TR_FUNCTIONS(EnumHelper)
};

// Palette of one mode: what an admin sets in the theme builder. Overlay, Ambient, Horizon may be invalid:
// menus then use Widget, drawers Background, Ambient falls back to Accent, Horizon to Ambient (as in Cloud).
// An invalid Accent / Background / Widget is taken from the default (aid) palette of the mode.
struct WidgetsThemePalette
{
    QColor Accent;
    QColor Background;
    QColor Widget;
    QColor Overlay;
    QColor Ambient;
    QColor Horizon;
};

struct WidgetsThemeDefinition
{
    ::Name Id;
    QString Name;
    QString Description;
    QString Group;          // theme gallery group: "AI Driller" for built-in themes, "Your company" by default
    QColor Brand;           // avatar color; invalid - the AI Driller brand red
    bool BuiltIn = false;
    WidgetsThemePalette Light;
    WidgetsThemePalette Dark;

    const WidgetsThemePalette& Palette(WidgetsThemeMode mode) const { return mode == WidgetsThemeMode::Light ? Light : Dark; }
};

// Geometry of the field tile (Cloud .ai-filled-form, aid-web-vision-app sass/vuetify-global.scss:334-569, plugins/vuetify.ts:94-159)
// and of the drawer rows (DrawerWithSettings). ONE source for the Widgets tiles (WidgetsFieldTileBase, WidgetsDrawerForm) and the
// QML tiles (ThemeEngine.tile, DevLib Theme.qml filled*): the labelled tile height is the switch (DefaultHeight: 48 is the Cloud
// comfortable density, 40 the compact desktop variant); the caption / value lines and the row pitches are derived from it in Make.
struct WidgetsTileMetrics
{
    static constexpr qint32 DefaultHeight = 48; // the one value to change (Cloud: control height 48, --v-field-padding-top 6px)

    qint32 Height;            // labelled tile: 48 (L40: 40)
    qint32 CompactHeight;     // caption-less tile (v-field--no-label): --v-input-control-height 28px + the border = 30
    qint32 Border;            // 1
    qint32 Padding;           // 8: --v-field-padding-start / end
    qint32 TextLeft;          // 9 = Border + Padding: the caption and the value of every editor type start here
    qint32 PrependTextLeft;   // 42: with a prepend icon (DatePickerMenu: --v-field-padding-start 42px)
    qint32 PrependCenterX;    // 24: the prepend icon center (left 12px + the 24px icon box / 2)
    qint32 IconSize;          // 20: append / prepend icons
    qint32 AppendSpacing;     // 4: between the append items
    qint32 CaptionTop;        // 6 (L40: 2): the caption line top (web top 5px; the Qt line box of the 11px font is taller)
    qint32 CaptionFont;       // 11 px
    double CaptionOpacity;    // 0.7
    qint32 ValueTop;          // 19 (L40: 14): the value line top, its baseline ~35 (Cloud; R5-06)
    qint32 ValueLine;         // 20: the value line (the editor height: the caret stays clear of the caption, R3-12)
    qint32 ValueBottom;       // 9 (L40: 6) = Height - ValueTop - ValueLine
    qint32 CompactValueLine;  // 20
    qint32 MultilineTextTop;  // 24: textarea padding-top with the raised label
    qint32 MessageIndent;     // 9: .v-input__details padding-inline
    qint32 MessageFont;       // 11 px
    double DisabledOpacity;   // 0.5: vuetify.ts disabled-opacity (light; dark keeps 0.5 too, the spec default)
    qint32 MinLabelledWidth;  // 88: a labelled tile is not squeezed below it (the container rearranges instead)
    qint32 MinCompactWidth;   // 64
    qint32 PreferredWidth;    // 120: Theme fieldWidth
    qint32 FieldPitch;        // Height + 16: drawer Field / Pair row step (the tile mb-2 + the item mb-2)
    qint32 SwitchControl;     // 40: v-switch density compact control; the SwitchField / SwitchRow row height
    qint32 SwitchPitch;       // 48: Switch row step
    qint32 SwitchFieldPitch;  // 46: SwitchField / SwitchRow row step (measured 37.5 / 0.8)
    qint32 SwitchTrackWidth;  // 36
    qint32 SwitchTrackHeight; // 20
    qint32 SwitchThumb;       // 16
    qint32 SwitchTextGap;     // 6: the track - the text
    double SwitchFieldSplit;  // 0.48: width: '48%' of the switch and of its field
    qint32 SectionHeight;     // 22: drawer section caption row (LabelProp v-label 14px, + 8 below: step 30)
    qint32 SubSectionHeight;  // 18: drawer sub-section caption row (fontSize .8rem = 11px, + 8 below: step 26)
    qint32 RadiusControl;     // --ai-radius-control min(radius * 1.5, 18): labelled / multiline tile (clamped to h / 2 on paint)
    qint32 RadiusCompact;     // min(radius, 18): the caption-less tile (vuetify-global.scss:438; clamped to h / 2)

    static WidgetsTileMetrics Make(qint32 height, qint32 appearanceRadius);
};

// QML side of WidgetsTileMetrics: ThemeEngine.tile (Theme.qml filled* are aliases of these properties)
class WidgetsThemeQmlTile : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int filledHeight READ filledHeight NOTIFY changed)
    Q_PROPERTY(int filledPadding READ filledPadding NOTIFY changed)
    Q_PROPERTY(int filledLabelTop READ filledLabelTop NOTIFY changed)
    Q_PROPERTY(int filledLabelFont READ filledLabelFont NOTIFY changed)
    Q_PROPERTY(qreal filledLabelOpacity READ filledLabelOpacity NOTIFY changed)
    Q_PROPERTY(int filledValueTop READ filledValueTop NOTIFY changed)
    Q_PROPERTY(int filledValueBottom READ filledValueBottom NOTIFY changed)
    Q_PROPERTY(int filledMessageIndent READ filledMessageIndent NOTIFY changed)
    Q_PROPERTY(qreal disabledOpacity READ disabledOpacity NOTIFY changed)
    Q_PROPERTY(int radiusControl READ radiusControl NOTIFY changed)
    Q_PROPERTY(int filledCompactHeight READ filledCompactHeight NOTIFY changed)
    Q_PROPERTY(int filledValueLine READ filledValueLine NOTIFY changed)
    Q_PROPERTY(int filledCompactValueLine READ filledCompactValueLine NOTIFY changed)
    Q_PROPERTY(int filledTextLeft READ filledTextLeft NOTIFY changed)
    Q_PROPERTY(int filledPrependTextLeft READ filledPrependTextLeft NOTIFY changed)
    Q_PROPERTY(int filledPrependCenterX READ filledPrependCenterX NOTIFY changed)
    Q_PROPERTY(int filledIconSize READ filledIconSize NOTIFY changed)
    Q_PROPERTY(int filledAppendSpacing READ filledAppendSpacing NOTIFY changed)
    Q_PROPERTY(int filledBorder READ filledBorder NOTIFY changed)
    Q_PROPERTY(int filledMultilineTextTop READ filledMultilineTextTop NOTIFY changed)
    Q_PROPERTY(int filledMessageFont READ filledMessageFont NOTIFY changed)
    Q_PROPERTY(int radiusCompact READ radiusCompact NOTIFY changed)
    Q_PROPERTY(int minLabelledWidth READ minLabelledWidth NOTIFY changed)
    Q_PROPERTY(int minCompactWidth READ minCompactWidth NOTIFY changed)
    Q_PROPERTY(int preferredWidth READ preferredWidth NOTIFY changed)
    Q_PROPERTY(int fieldPitch READ fieldPitch NOTIFY changed)
    Q_PROPERTY(int switchControl READ switchControl NOTIFY changed)
    Q_PROPERTY(int switchPitch READ switchPitch NOTIFY changed)
    Q_PROPERTY(int switchFieldPitch READ switchFieldPitch NOTIFY changed)
    Q_PROPERTY(int switchTrackWidth READ switchTrackWidth NOTIFY changed)
    Q_PROPERTY(int switchTrackHeight READ switchTrackHeight NOTIFY changed)
    Q_PROPERTY(int switchThumb READ switchThumb NOTIFY changed)
    Q_PROPERTY(int switchTextGap READ switchTextGap NOTIFY changed)
    Q_PROPERTY(qreal switchFieldSplit READ switchFieldSplit NOTIFY changed)
    // The tile caption color of both stacks (textSecondaryOpaque: web.qss QLabel#label[a_tileCaption], Theme.qml filledLabelColor);
    // notifies after every applied style (theme, mode)
    Q_PROPERTY(QColor captionColor READ captionColor NOTIFY changed)
public:
    using QObject::QObject;

    int filledHeight() const { return m().Height; }
    int filledPadding() const { return m().Padding; }
    int filledLabelTop() const { return m().CaptionTop; }
    int filledLabelFont() const { return m().CaptionFont; }
    qreal filledLabelOpacity() const { return m().CaptionOpacity; }
    int filledValueTop() const { return m().ValueTop; }
    int filledValueBottom() const { return m().ValueBottom; }
    int filledMessageIndent() const { return m().MessageIndent; }
    qreal disabledOpacity() const { return m().DisabledOpacity; }
    int radiusControl() const { return m().RadiusControl; }
    int filledCompactHeight() const { return m().CompactHeight; }
    int filledValueLine() const { return m().ValueLine; }
    int filledCompactValueLine() const { return m().CompactValueLine; }
    int filledTextLeft() const { return m().TextLeft; }
    int filledPrependTextLeft() const { return m().PrependTextLeft; }
    int filledPrependCenterX() const { return m().PrependCenterX; }
    int filledIconSize() const { return m().IconSize; }
    int filledAppendSpacing() const { return m().AppendSpacing; }
    int filledBorder() const { return m().Border; }
    int filledMultilineTextTop() const { return m().MultilineTextTop; }
    int filledMessageFont() const { return m().MessageFont; }
    int radiusCompact() const { return m().RadiusCompact; }
    int minLabelledWidth() const { return m().MinLabelledWidth; }
    int minCompactWidth() const { return m().MinCompactWidth; }
    int preferredWidth() const { return m().PreferredWidth; }
    int fieldPitch() const { return m().FieldPitch; }
    int switchControl() const { return m().SwitchControl; }
    int switchPitch() const { return m().SwitchPitch; }
    int switchFieldPitch() const { return m().SwitchFieldPitch; }
    int switchTrackWidth() const { return m().SwitchTrackWidth; }
    int switchTrackHeight() const { return m().SwitchTrackHeight; }
    int switchThumb() const { return m().SwitchThumb; }
    int switchTextGap() const { return m().SwitchTextGap; }
    qreal switchFieldSplit() const { return m().SwitchFieldSplit; }
    QColor captionColor() const;

Q_SIGNALS:
    void changed();

private:
    static const WidgetsTileMetrics& m();
};

// QML side of the manager: "import DevLib.ThemeEngine 1.0", singleton ThemeEngine (DevLib Theme.qml reads it).
// colors: token name (without @cTheme.) -> color; changed after every applied style.
class WidgetsThemeQmlTokens : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap colors READ GetColors NOTIFY changed)
    Q_PROPERTY(bool dark READ IsDark NOTIFY changed)
    Q_PROPERTY(bool ambient READ IsAmbient NOTIFY changed)
    Q_PROPERTY(int radius READ GetRadius NOTIFY changed)
    Q_PROPERTY(int widgetGap READ GetWidgetGap NOTIFY changed)
    Q_PROPERTY(int rowHeight READ GetRowHeight NOTIFY changed)
    Q_PROPERTY(QObject* tile READ GetTileObject CONSTANT) // WidgetsThemeQmlTile: ThemeEngine.tile.filledHeight, ...
public:
    explicit WidgetsThemeQmlTokens(QObject* parent = nullptr);

    QObject* GetTileObject() const { return m_tile; }
    WidgetsThemeQmlTile* GetTile() const { return m_tile; }

    QVariantMap GetColors() const { return m_colors; }
    bool IsDark() const { return m_dark; }
    bool IsAmbient() const;
    int GetRadius() const;
    int GetWidgetGap() const;
    int GetRowHeight() const;

    void Update(const QVariantMap& colors, bool dark);

Q_SIGNALS:
    void changed();

private:
    QVariantMap m_colors;
    bool m_dark = true;
    WidgetsThemeQmlTile* m_tile;
};

class _Export WidgetsThemeManager
{
    WidgetsThemeManager();
public:
    static WidgetsThemeManager& GetInstance();

    static const Name AidThemeId;          // "aid": the cloud default, the fallback palettes
    static const Name AidBlackThemeId;     // "aid-black": high contrast, the desktop default (its former dark look)

    // Built-in style sheet of the mode (":/aispaces_dark.qss" / ":/aispaces_light.qss")
    static QString QSSFile(WidgetsThemeMode mode);
    // appearance.ini in the user documents folder (AISPACES_DATA_DIR aware): the look and the theme lists of the application
    static QString SettingsFile();

    // Loads the state (appearance.ini in the user documents folder: AISPACES_DATA_DIR aware, Appearance/... keys),
    // binds Mode to SharedSettings StyleSettings.StylesQSSFile. Once, after PathSettings are initialized.
    void Initialize();

    // The application style: the platform style under a QProxyStyle that gives the Qt controls the theme icons a Qt 5 style
    // sheet cannot set. Now the clear button of the line edits (QLineEdit::setClearButtonEnabled, SP_LineEditClearButton):
    // the Cloud clearable field icon, mdi-close-circle in the secondary icon color at 60% (the svg fill-opacity), the size of
    // the other field icons (QLineEdit icon-size, style.qss); its palette follows the theme. Once, after the IconsManager is
    // created and before the widgets with a clear button (an icon is taken when the button is enabled).
    void InstallStyle();

    LocalPropertyName ThemeId;
    LocalPropertySequentialEnum<WidgetsThemeMode> Mode;
    LocalPropertyBool Ambient;
    LocalPropertyInt Radius;               // px, 0..28, 18
    LocalPropertyInt WidgetGap;            // px, 0..24, 9
    LocalPropertyInt GridBrightness;       // %, 0..40 (Cloud slider), 8
    LocalPropertySequentialEnum<WidgetsGridDensity> GridDensity;
    LocalPropertyBool TableColumnLines;
    LocalPropertySequentialEnum<WidgetsControlsVisibility> WidgetTools;
    LocalPropertySequentialEnum<WidgetsControlsVisibility> TableActions;

    // After the tokens are recomputed and the style sheet is applied: charts and QML read the new colors
    Dispatcher OnApplied;
    // The theme list changed (company themes)
    Dispatcher OnThemesChanged;

    const QVector<WidgetsThemeDefinition>& GetThemes() const { return m_themes; }
    // Active theme; an unknown id (a deleted company theme) - aid
    const WidgetsThemeDefinition& GetCurrentTheme() const;
    // Company themes (from the backend); built-in ids are skipped
    void SetCompanyThemes(const QVector<WidgetsThemeDefinition>& themes);
    // Cloud "Reset to default": theme aid, ambient off, default Appearance; the mode is kept
    void ResetAppearance();

    // Token name without '@' (cTheme.accent, cAppearance.radius, ...) -> QSS value, for the current mode
    QHash<QString, QString> ResolveTokens() const;
    QHash<QString, QString> ResolveTokens(WidgetsThemeMode mode) const;
    // Color of a theme token of the current mode: Token("accent") or Token("cTheme.accent"); invalid if unknown
    QColor Token(const QString& name) const;
    QHash<QString, QColor> ResolveColors(WidgetsThemeMode mode) const;

    bool IsDark() const { return Mode == WidgetsThemeMode::Dark; }
    qint32 RowHeight() const;              // table row height of the grid density, px
    double GridTickScale() const;          // chart tick step multiplier of the grid density (Cloud: 1.6 / 1 / 0.6)
    QColor GridLineColor() const;          // chart grid line of GridBrightness (Cloud chartGridLineColor)

    // The field tile and drawer row geometry (WidgetsTileMetrics): the Widgets tiles and QML (ThemeEngine.tile) read it here.
    // The radii follow Radius (Corner rounding).
    const WidgetsTileMetrics& TileMetrics() const { return m_tileMetrics; }
    qint32 TileHeight() const { return m_tileMetrics.Height; }
    // Switches the labelled tile height at run time (WidgetsTileMetrics::DefaultHeight is the default): the derived values follow,
    // the style is applied again (the tiles lay out on the style change) and QML gets ThemeEngine.tile.changed.
    void SetTileHeight(qint32 height);

    WidgetsThemeQmlTokens* GetQmlTokens() const { return m_qmlTokens; }
    // Folder of the resource files (switch-on.svg...) of the applied colors (QtQSSReader style_<hash>); empty before
    // the first style sheet is read
    const QString& GetResourcesDir() const { return m_resourcesDir; }

private:
    friend class QtQSSReader;
    // QtQSSReader: theme variables over the variables of the main QSS file; '@cTheme.mode: light|dark' there picks the mode
    void fillQSSVariables(QHash<Name, QString>& variables) const;
    void styleApplied();
    void requestApply();
    void save() const;
    void invalidateColors(); // the Token() cache: on every palette input change (theme, mode, appearance, company themes, apply)
    void updateTileMetrics(qint32 height); // m_tileMetrics of the height and the current Radius; QML notified on a change
    QVariantMap qmlColors(WidgetsThemeMode mode) const;

private:
    QVector<WidgetsThemeDefinition> m_themes;
    WidgetsThemeQmlTokens* m_qmlTokens; // lives with the application: QML engines may still read it on exit
    DelayedCallObject m_applyDelayed;
    QString m_resourcesDir;
    mutable QHash<QString, QColor> m_colorsCache[2]; // Token(): the resolved colors of light [0] / dark [1]
    mutable bool m_colorsCacheValid[2] = { false, false };
    mutable WidgetsThemeMode m_styleMode; // mode of the last read style sheet
    bool m_initialized;
    bool m_loading;
    WidgetsTileMetrics m_tileMetrics;
};

#endif // WIDGETSTHEMEMANAGER_H
