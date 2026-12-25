#include "widgetsthememanager.h"

#include <QApplication>
#include <QProxyStyle>
#include <QSettings>

#include <cmath>

#include "WidgetsModule/Utils/iconsmanager.h"

#ifdef QUICK_MODULE_LIB
#include <QQmlEngine>
#endif

namespace {

// WidgetsThemeManager::InstallStyle: the theme icons of the Qt controls over the platform style (QProxyStyle without a base
// style takes the desktop one, or the -style override). The style sheet style asks it for what QSS does not set.
class WidgetsThemeProxyStyle : public QProxyStyle
{
    using Super = QProxyStyle;
public:
    explicit WidgetsThemeProxyStyle(const QIcon& lineEditClearIcon)
        : m_lineEditClearIcon(lineEditClearIcon)
    {}

    QIcon standardIcon(StandardPixmap standardIcon, const QStyleOption* option, const QWidget* widget) const override
    {
        // Qt 5 QSS has no lineedit-clear-button-icon (Qt 6 has): QLineEdit takes the clear button icon here
        if(standardIcon == SP_LineEditClearButton && !m_lineEditClearIcon.isNull()) {
            return m_lineEditClearIcon;
        }
        return Super::standardIcon(standardIcon, option, widget);
    }

private:
    QIcon m_lineEditClearIcon; // shares the svg engine of the IconsManager icon: recolored with its palette
};

// Port of aid-web-vision-app utils/color/helper.ts: channels stay real until the output (Math.round there)
struct ThemeRgb
{
    double R;
    double G;
    double B;
};

const ThemeRgb ThemeWhite { 255.0, 255.0, 255.0 };
const ThemeRgb ThemeBlack { 0.0, 0.0, 0.0 };

ThemeRgb themeRgb(const QColor& color)
{
    return { double(color.red()), double(color.green()), double(color.blue()) };
}

qint32 themeRound(double value)
{
    return qBound(0, qint32(std::floor(value + 0.5)), 255);
}

QColor themeColor(const ThemeRgb& color, double alpha = 1.0)
{
    QColor result(themeRound(color.R), themeRound(color.G), themeRound(color.B));
    result.setAlphaF(alpha);
    return result;
}

ThemeRgb themeMix(const ThemeRgb& from, const ThemeRgb& to, double amount)
{
    return { from.R + (to.R - from.R) * amount, from.G + (to.G - from.G) * amount, from.B + (to.B - from.B) * amount };
}

// Shift "deeper" into the mode: darker in light, lighter in dark; a negative amount goes the other way
ThemeRgb themeShade(const ThemeRgb& color, double amount, WidgetsThemeMode mode)
{
    const auto& ink = mode == WidgetsThemeMode::Light ? ThemeBlack : ThemeWhite;
    const auto& paper = mode == WidgetsThemeMode::Light ? ThemeWhite : ThemeBlack;
    return amount >= 0.0 ? themeMix(color, ink, amount) : themeMix(color, paper, -amount);
}

double themeLuminance(const ThemeRgb& color)
{
    auto channel = [](double value) {
        value /= 255.0;
        return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(color.R) + 0.7152 * channel(color.G) + 0.0722 * channel(color.B);
}

// WCAG contrast
double themeContrast(const ThemeRgb& first, const ThemeRgb& second)
{
    const auto a = themeLuminance(first);
    const auto b = themeLuminance(second);
    return (std::max(a, b) + 0.05) / (std::min(a, b) + 0.05);
}

// White text on the accent while it is at all readable; on very light accents (yellow, mint) - dark
QColor themeOnAccent(const QColor& accent)
{
    static const double minWhiteOnAccentContrast = 2.2;
    return themeContrast(ThemeWhite, themeRgb(accent)) >= minWhiteOnAccentContrast ? QColor(0xff, 0xff, 0xff) : QColor(0x1c, 0x1c, 0x1e);
}

QColor themeAlpha(qint32 r, qint32 g, qint32 b, double alpha)
{
    QColor result(r, g, b);
    result.setAlphaF(alpha);
    return result;
}

QColor themeAlpha(const QColor& color, double alpha)
{
    QColor result(color);
    result.setAlphaF(alpha);
    return result;
}

QString themeQss(const QColor& color)
{
    if(color.alpha() == 255) {
        return QStringLiteral("rgb(%1, %2, %3)").arg(color.red()).arg(color.green()).arg(color.blue());
    }
    return QStringLiteral("rgba(%1, %2, %3, %4)").arg(color.red()).arg(color.green()).arg(color.blue()).arg(QString::number(color.alphaF(), 'g', 3));
}

// assets/defaultThemes.ts
const QColor AidBrand("#e11936");

WidgetsThemePalette aidLightPalette()
{
    return { QColor("#1976d2"), QColor("#f5f5f7"), QColor("#ffffff"), QColor(), QColor("#af52de"), QColor("#ff2d55") };
}

WidgetsThemePalette aidDarkPalette()
{
    return { QColor("#3ea6ff"), QColor("#303030"), QColor("#424242"), QColor(), QColor("#bf5af2"), QColor("#ff3b4e") };
}

WidgetsThemePalette aidBlackDarkPalette()
{
    return { QColor("#3ea6ff"), QColor("#181818"), QColor("#202020"), QColor("#303030"), QColor("#bf5af2"), QColor("#ff3b4e") };
}

// Fallback colors for company themes where a color is missing or invalid
const WidgetsThemePalette& defaultPalette(WidgetsThemeMode mode)
{
    static const WidgetsThemePalette light = aidLightPalette();
    static const WidgetsThemePalette dark = aidDarkPalette();
    return mode == WidgetsThemeMode::Light ? light : dark;
}

const QString AppearanceSettingsFile = QStringLiteral("appearance.ini");
const QString ThemeTokenPrefix = QStringLiteral("cTheme.");
const QString AppearanceTokenPrefix = QStringLiteral("cAppearance.");

}

const Name WidgetsThemeManager::AidThemeId("aid");
const Name WidgetsThemeManager::AidBlackThemeId("aid-black");

WidgetsTileMetrics WidgetsTileMetrics::Make(qint32 height, qint32 appearanceRadius)
{
    WidgetsTileMetrics result;
    result.Height = height;
    result.CompactHeight = 30;
    result.Border = 1;
    result.Padding = 8;
    result.TextLeft = result.Border + result.Padding;
    result.PrependTextLeft = 42;
    result.PrependCenterX = 24;
    result.IconSize = 20;
    result.AppendSpacing = 4;
    // Derived from the height: L48 - caption 6, value 19..41 (Cloud baselines ~18 / ~35); L40 - caption 2, value 14..36 (the
    // former desktop tile: baselines ~14 / ~30). Linear in between.
    result.CaptionTop = std::max(1, 2 + (height - 40) / 2);
    result.CaptionFont = 11;
    result.CaptionOpacity = 0.7;
    // The value line from y 19 (Cloud, L48; L40: 14), 20px high instead of the Cloud 24px line: the caret of a Qt editor is the
    // whole editor high, a 22px editor reached the caption baseline (R3-12); y 21 put the value baseline at ~37 (R5-06). 19 + 20:
    // the baseline ~35 as Cloud and the caret clear of the caption ink.
    result.ValueLine = 20;
    result.ValueTop = std::max(1, 14 + (height - 40) * 5 / 8);
    result.ValueBottom = std::max(1, height - result.ValueTop - result.ValueLine);
    result.CompactValueLine = 20;
    result.MultilineTextTop = 24;
    result.MessageIndent = 9;
    result.MessageFont = 11;
    result.DisabledOpacity = 0.5;
    result.MinLabelledWidth = 88;
    result.MinCompactWidth = 64;
    result.PreferredWidth = 120;
    result.FieldPitch = height + 16;
    result.SwitchControl = 40;
    result.SwitchPitch = 48;
    result.SwitchFieldPitch = 46;
    result.SwitchTrackWidth = 36;
    result.SwitchTrackHeight = 20;
    result.SwitchThumb = 16;
    result.SwitchTextGap = 6;
    result.SwitchFieldSplit = 0.48;
    result.SectionHeight = 22;
    result.SubSectionHeight = 18;
    result.RadiusControl = std::min(qint32(std::lround(appearanceRadius * 1.5)), 18);
    result.RadiusCompact = std::min(appearanceRadius, 18);
    return result;
}

const WidgetsTileMetrics& WidgetsThemeQmlTile::m()
{
    return WidgetsThemeManager::GetInstance().TileMetrics();
}

QColor WidgetsThemeQmlTile::captionColor() const
{
    return WidgetsThemeManager::GetInstance().Token(QStringLiteral("textSecondaryOpaque"));
}

WidgetsThemeQmlTokens::WidgetsThemeQmlTokens(QObject* parent)
    : QObject(parent)
    , m_tile(new WidgetsThemeQmlTile(this))
{
}

bool WidgetsThemeQmlTokens::IsAmbient() const { return WidgetsThemeManager::GetInstance().Ambient.Native(); }
int WidgetsThemeQmlTokens::GetRadius() const { return WidgetsThemeManager::GetInstance().Radius.Native(); }
int WidgetsThemeQmlTokens::GetWidgetGap() const { return WidgetsThemeManager::GetInstance().WidgetGap.Native(); }
int WidgetsThemeQmlTokens::GetRowHeight() const { return WidgetsThemeManager::GetInstance().RowHeight(); }

void WidgetsThemeQmlTokens::Update(const QVariantMap& colors, bool dark)
{
    m_colors = colors;
    m_dark = dark;
    emit changed();
}

WidgetsThemeManager::WidgetsThemeManager()
    : Mode(WidgetsThemeMode::Dark)
    , Radius(18, 0, 28)
    , WidgetGap(9, 0, 24)
    , GridBrightness(8, 0, 100)
    , GridDensity(WidgetsGridDensity::Balanced)
    , WidgetTools(WidgetsControlsVisibility::Hover)
    , TableActions(WidgetsControlsVisibility::Hover)
    , m_qmlTokens(new WidgetsThemeQmlTokens())
    , m_applyDelayed(DelayedCallObjectParams(50))
    , m_styleMode(WidgetsThemeMode::Dark)
    , m_initialized(false)
    , m_loading(false)
    , m_tileMetrics(WidgetsTileMetrics::Make(WidgetsTileMetrics::DefaultHeight, 18))
{
    ThemeId = AidBlackThemeId; // the desktop default: the black look users know

    WidgetsThemeDefinition aid;
    aid.Id = AidThemeId;
    aid.Name = QStringLiteral("AI Driller");
    aid.Description = QStringLiteral("Default theme");
    aid.Group = QStringLiteral("AI Driller");
    aid.BuiltIn = true;
    aid.Light = aidLightPalette();
    aid.Dark = aidDarkPalette();

    WidgetsThemeDefinition aidBlack = aid;
    aidBlack.Id = AidBlackThemeId;
    aidBlack.Name = QStringLiteral("AI Driller Black");
    aidBlack.Description = QStringLiteral("High contrast");
    aidBlack.Dark = aidBlackDarkPalette();

    m_themes = { aid, aidBlack };

    ThemeId.SetValidator([this](const Name& id) { return id.IsNull() ? AidBlackThemeId : id; });

    Mode.OnChanged.Connect(CDL, [this]{
        invalidateColors();
        save();
        if(!m_initialized || m_loading) {
            return;
        }
#ifdef SHARED_LIB_ADD_UI
        auto& styleFile = SharedSettings::GetInstance().StyleSettings.StylesQSSFile;
        const QString path = styleFile.Native();
        if(path.isEmpty() || path == QSSFile(WidgetsThemeMode::Light) || path == QSSFile(WidgetsThemeMode::Dark)) {
            const auto target = QSSFile(Mode.Native());
            if(path != target) {
                styleFile = target; // SharedSettings installs the style of the mode
            }
            return;
        }
#endif
        // A custom style sheet: the same file with the tokens of the new mode
        requestApply();
    });

    ThemeId.OnChanged.ConnectCombined(CDL, [this]{
        invalidateColors();
        save();
        requestApply();
    }, Ambient.OnChanged, Radius.OnChanged, WidgetGap.OnChanged, GridBrightness.OnChanged, GridDensity.OnChanged,
       TableColumnLines.OnChanged, WidgetTools.OnChanged, TableActions.OnChanged);
    // The tile radii follow Corner rounding (the tiles repaint on the style change of the apply above)
    Radius.OnChanged.Connect(CDL, [this]{ updateTileMetrics(m_tileMetrics.Height); });

#ifdef QUICK_MODULE_LIB
    qmlRegisterSingletonType<WidgetsThemeQmlTokens>("DevLib.ThemeEngine", 1, 0, "ThemeEngine", [](QQmlEngine*, QJSEngine*) -> QObject* {
        auto* tokens = WidgetsThemeManager::GetInstance().GetQmlTokens();
        QQmlEngine::setObjectOwnership(tokens, QQmlEngine::CppOwnership);
        return tokens;
    });
#endif
    m_qmlTokens->Update(qmlColors(Mode.Native()), IsDark());
}

WidgetsThemeManager& WidgetsThemeManager::GetInstance()
{
    static WidgetsThemeManager result;
    return result;
}

QString WidgetsThemeManager::QSSFile(WidgetsThemeMode mode)
{
    return mode == WidgetsThemeMode::Light ? QStringLiteral(":/aispaces_light.qss") : QStringLiteral(":/aispaces_dark.qss");
}

QString WidgetsThemeManager::SettingsFile()
{
    return SharedSettings::GetInstance().PathSettings.UserDocumentsDir.filePath(AppearanceSettingsFile);
}

void WidgetsThemeManager::Initialize()
{
    if(m_initialized) {
        return;
    }

    {
        guards::LambdaGuard guard([this]{ m_loading = false; }, [this]{ m_loading = true; });
        QSettings settings(SettingsFile(), QSettings::IniFormat);
        settings.beginGroup(QStringLiteral("Appearance"));
        ThemeId = Name(settings.value(QStringLiteral("ThemeId"), AidBlackThemeId.AsString()).toString());
        Mode = settings.value(QStringLiteral("Mode"), qint32(WidgetsThemeMode::Dark)).toInt();
        Ambient = settings.value(QStringLiteral("Ambient"), false).toBool();
        Radius = settings.value(QStringLiteral("Radius"), 18).toInt();
        WidgetGap = settings.value(QStringLiteral("WidgetGap"), 9).toInt();
        GridBrightness = settings.value(QStringLiteral("GridBrightness"), 8).toInt();
        GridDensity = settings.value(QStringLiteral("GridDensity"), qint32(WidgetsGridDensity::Balanced)).toInt();
        TableColumnLines = settings.value(QStringLiteral("TableColumnLines"), false).toBool();
        WidgetTools = settings.value(QStringLiteral("WidgetTools"), qint32(WidgetsControlsVisibility::Hover)).toInt();
        TableActions = settings.value(QStringLiteral("TableActions"), qint32(WidgetsControlsVisibility::Hover)).toInt();
    }
    m_initialized = true;

#ifdef SHARED_LIB_ADD_UI
    // The style file stays the source of the mode (Settings view, settings.ini): a built-in one sets Mode
    auto& styleFile = SharedSettings::GetInstance().StyleSettings.StylesQSSFile;
    auto syncMode = [this, &styleFile]{
        const QString path = styleFile.Native();
        if(path == QSSFile(WidgetsThemeMode::Light)) {
            Mode = WidgetsThemeMode::Light;
        } else if(path == QSSFile(WidgetsThemeMode::Dark)) {
            Mode = WidgetsThemeMode::Dark;
        }
    };
    styleFile.OnChanged.Connect(CDL, syncMode);
    syncMode();
#endif
}

void WidgetsThemeManager::InstallStyle()
{
    static bool installed = false;
    if(installed) {
        return;
    }
    installed = true;

    // Cloud v-text-field clearable: mdi-close-circle, the field icon color at the medium emphasis (fill-opacity 0.6 in the
    // svg: the palette colors are written without alpha). No accent while pressed: the secondary color in every state.
    auto clearIcon = IconsManager::GetInstance().RegisterIcon(Name("LineEditClear"), QStringLiteral(":/style/res/close-circle.svg"));
#ifdef SHARED_LIB_ADD_UI
    auto& styleSettings = SharedSettings::GetInstance().StyleSettings;
    auto& palette = clearIcon.EditPalette();
    palette.NormalColor.ConnectFrom(CDL, styleSettings.IconSecondaryColor);
    palette.ActiveColor.ConnectFrom(CDL, styleSettings.IconSecondaryColor);
    palette.SelectedColor.ConnectFrom(CDL, styleSettings.IconSecondaryColor);
    palette.DisabledColor.ConnectFrom(CDL, styleSettings.IconSecondaryDisabledColor);
#endif
    QApplication::setStyle(new WidgetsThemeProxyStyle(clearIcon));
}

const WidgetsThemeDefinition& WidgetsThemeManager::GetCurrentTheme() const
{
    // An unknown theme (a company theme that is not loaded yet or was removed): the desktop default
    const WidgetsThemeDefinition* fallback = &m_themes.first();
    for(const auto& theme : m_themes) {
        if(theme.Id == ThemeId.Native()) {
            return theme;
        }
        if(theme.Id == AidBlackThemeId) {
            fallback = &theme;
        }
    }
    return *fallback;
}

void WidgetsThemeManager::SetCompanyThemes(const QVector<WidgetsThemeDefinition>& themes)
{
    auto samePalette = [](const WidgetsThemePalette& first, const WidgetsThemePalette& second) {
        return first.Accent == second.Accent && first.Background == second.Background && first.Widget == second.Widget &&
               first.Overlay == second.Overlay && first.Ambient == second.Ambient && first.Horizon == second.Horizon;
    };
    const auto previous = GetCurrentTheme();
    QVector<WidgetsThemeDefinition> result;
    for(const auto& theme : m_themes) {
        if(theme.BuiltIn) {
            result.append(theme);
        }
    }
    for(auto theme : themes) {
        if(theme.Id.IsNull() || theme.Id == AidThemeId || theme.Id == AidBlackThemeId || !theme.Light.Accent.isValid() || !theme.Dark.Accent.isValid()) {
            continue;
        }
        theme.BuiltIn = false;
        if(theme.Group.isEmpty()) {
            theme.Group = QStringLiteral("Your company");
        }
        result.append(theme);
    }
    m_themes = result;
    invalidateColors();
    OnThemesChanged();
    // The whole application is restyled only when the colors of the active theme changed (every sign-in sets the
    // company themes again)
    const auto& current = GetCurrentTheme();
    if(current.Id != previous.Id || current.BuiltIn != previous.BuiltIn || current.Brand != previous.Brand ||
       !samePalette(current.Light, previous.Light) || !samePalette(current.Dark, previous.Dark)) {
        requestApply();
    }
}

void WidgetsThemeManager::ResetAppearance()
{
    ThemeId = AidBlackThemeId;
    Ambient = false;
    Radius = 18;
    WidgetGap = 9;
    GridBrightness = 8;
    GridDensity = WidgetsGridDensity::Balanced;
    TableColumnLines = false;
    WidgetTools = WidgetsControlsVisibility::Hover;
    TableActions = WidgetsControlsVisibility::Hover;
}

QHash<QString, QColor> WidgetsThemeManager::ResolveColors(WidgetsThemeMode mode) const
{
    const bool light = mode == WidgetsThemeMode::Light;
    const auto& theme = GetCurrentTheme();
    const auto& palette = theme.Palette(mode);
    const auto& fallback = defaultPalette(mode);

    // resolveThemePalette: unset and invalid colors are taken from the default palette of the mode
    const QColor accent = palette.Accent.isValid() ? palette.Accent : fallback.Accent;
    const QColor backgroundColor = palette.Background.isValid() ? palette.Background : fallback.Background;
    const QColor widgetColor = palette.Widget.isValid() ? palette.Widget : fallback.Widget;
    const QColor overlayColor = palette.Overlay.isValid() ? palette.Overlay : widgetColor;
    const QColor ambient = palette.Ambient.isValid() ? palette.Ambient : accent;
    const QColor horizon = palette.Horizon.isValid() ? palette.Horizon : ambient;
    // The company theme set its own Menus & drawers color; built-in themes keep drawers in the background color
    const bool hasOverlay = palette.Overlay.isValid() && !theme.BuiltIn;

    const auto background = themeRgb(backgroundColor);
    const auto widget = themeRgb(widgetColor);
    const auto overlay = themeRgb(overlayColor);

    QHash<QString, QColor> result;
    auto set = [&result](const char* name, const QColor& color) { result.insert(QString::fromLatin1(name), color); };

    set("accent", accent);
    set("onAccent", themeOnAccent(accent));
    set("background", backgroundColor);
    set("widget", widgetColor);
    set("overlay", overlayColor);
    set("brand", theme.Brand.isValid() ? theme.Brand : AidBrand);

    // lightVariables / darkVariables
    if(light) {
        set("surfaceLowest", themeColor(widget));
        set("surfaceInset", themeColor(background));
        set("surface", themeColor(widget));
        set("surfaceOverlay", themeColor(overlay));
        set("surfaceRaised", themeColor(themeShade(widget, 0.03, mode)));
        set("surfaceSection", themeColor(background));
        set("fieldBackground", themeColor(themeShade(background, 0.085, mode)));
        set("widgetBackground", themeColor(themeShade(background, 0.03, mode)));
        set("border", themeColor(themeShade(widget, 0.1, mode)));
        set("footerBackground", themeColor(themeMix(background, widget, 0.5)));
        set("tooltipBackground", themeColor(widget, 0.9));
        set("dialogSurface", themeColor(background));
    } else {
        const auto lowest = themeShade(background, -0.31, mode);
        set("surfaceLowest", themeColor(lowest));
        set("surfaceInset", themeColor(background));
        set("surface", themeColor(widget));
        set("surfaceOverlay", themeColor(overlay));
        set("surfaceRaised", themeColor(themeShade(widget, 0.03, mode)));
        set("surfaceSection", themeColor(lowest));
        set("fieldBackground", themeColor(themeShade(background, -0.02, mode)));
        set("widgetBackground", themeColor(themeMix(background, lowest, 0.6)));
        set("border", themeColor(themeShade(widget, 0.12, mode)));
        set("footerBackground", themeColor(lowest));
        set("tooltipBackground", themeColor(lowest, 0.9));
        // One step lighter than the page: against the page color the dialog sinks in
        set("dialogSurface", themeColor(themeShade(background, 0.016, mode)));
    }
    set("drawerBackground", themeColor(hasOverlay ? overlay : background));
    set("drawerDockedBackground", themeColor(hasOverlay ? overlay : light ? widget : background));
    // Floating (overlay, not pinned) drawer of the drawer host (spec D 3.4), Cloud drawer-float-background: dark - the dialog
    // surface; light - the drawer background, solid (Cloud mixes it 86% with a backdrop blur, Qt has no blur)
    set("drawerFloatBackground", result.value(light ? QStringLiteral("drawerBackground") : QStringLiteral("dialogSurface")));
    set("ambient", ambient);
    set("ambientHorizon", horizon);

    // THEME_MODE_VARIABLES: the same for all themes
    if(light) {
        set("transparentBg3", themeAlpha(0, 0, 0, 0.03));
        set("transparentBg8", themeAlpha(0, 0, 0, 0.08));
        set("transparentBg12", themeAlpha(0, 0, 0, 0.12));
        set("transparentBg16", themeAlpha(0, 0, 0, 0.16));
        set("transparentBg54", themeAlpha(0, 0, 0, 0.54));
        set("textDefault", themeAlpha(0, 0, 0, 0.87));
        set("textSecondary", themeAlpha(0, 0, 0, 0.698));
        set("textDisabled", themeAlpha(0, 0, 0, 0.38));
        set("textFieldEnabled", themeAlpha(0, 0, 0, 0.38));
        set("iconColor", themeAlpha(0, 0, 0, 0.54));
        set("selectionBg", accent);
        set("selectionText", themeOnAccent(accent));
        set("hoverBg", themeAlpha(118, 118, 128, 0.12));
        set("fillNeutral", themeAlpha(118, 118, 128, 0.12));
        set("widgetTabbar", themeColor(themeMix(widget, ThemeBlack, 0.035)));
        set("cardBorder", themeAlpha(60, 60, 67, 0.08));
        set("navigatorBorder", themeAlpha(60, 60, 67, 0.14));
        set("sheetBorder", themeAlpha(60, 60, 67, 0.1));
        set("drawerBorder", themeAlpha(60, 60, 67, 0.08));
        set("drawerFloatBorder", themeAlpha(60, 60, 67, 0.08));
        set("sheetShadow", themeAlpha(0, 0, 0, 0.14)); // Cloud sheet-shadow 0 12px 40px: the color, the host paints the shadow
        set("switchTrackOff", themeAlpha(120, 120, 128, 0.32));
        set("switchThumb", QColor(0xff, 0xff, 0xff));
        set("scrollbarThumb", QColor(0xc4, 0xc4, 0xca));
        set("scrollbarThumbHover", QColor(0xa1, 0xa1, 0xa9));
        set("resizeLine", themeAlpha(0, 0, 0, 0.24));
        set("dialogScrim", themeAlpha(15, 23, 42, 0.24));
    } else {
        set("transparentBg3", themeAlpha(255, 255, 255, 0.03));
        set("transparentBg8", themeAlpha(255, 255, 255, 0.08));
        set("transparentBg12", themeAlpha(255, 255, 255, 0.12));
        set("transparentBg16", themeAlpha(255, 255, 255, 0.16));
        set("transparentBg54", themeAlpha(255, 255, 255, 0.54));
        set("textDefault", QColor(255, 255, 255));
        set("textSecondary", themeAlpha(255, 255, 255, 0.698));
        set("textDisabled", themeAlpha(255, 255, 255, 0.5));
        set("textFieldEnabled", themeAlpha(255, 255, 255, 0.24));
        set("iconColor", QColor(255, 255, 255));
        set("selectionBg", themeAlpha(accent, 0.3));
        set("selectionText", QColor(255, 255, 255));
        set("hoverBg", themeAlpha(255, 255, 255, 0.07));
        set("fillNeutral", themeAlpha(118, 118, 128, 0.24));
        set("widgetTabbar", themeColor(themeMix(widget, ThemeBlack, 0.12)));
        set("cardBorder", themeAlpha(255, 255, 255, 0.08));
        set("navigatorBorder", themeAlpha(255, 255, 255, 0.12));
        set("sheetBorder", themeAlpha(255, 255, 255, 0.08));
        set("drawerBorder", themeAlpha(255, 255, 255, 0.12));
        set("drawerFloatBorder", themeAlpha(255, 255, 255, 0.1));
        set("sheetShadow", themeAlpha(0, 0, 0, 0.45)); // Cloud sheet-shadow 0 12px 40px: the color, the host paints the shadow
        set("switchTrackOff", themeAlpha(255, 255, 255, 0.24));
        set("switchThumb", QColor(0xff, 0xff, 0xff));
        set("scrollbarThumb", QColor(0x55, 0x57, 0x5f));
        set("scrollbarThumbHover", QColor(0x73, 0x75, 0x7e));
        set("resizeLine", themeAlpha(255, 255, 255, 0.24));
        set("dialogScrim", themeAlpha(0, 0, 0, 0.55));
    }

    // CORE_THEME_COLORS / root.scss: statuses read the same in every theme
    set("error", QColor(0xff, 0x52, 0x52));
    set("warning", QColor(0xfb, 0x8c, 0x00));
    set("success", QColor(0x4c, 0xaf, 0x50));

    // Desktop helpers (not in Cloud): alpha steps of the accent and statuses, ink steps, and opaque mixes over the
    // widget surface - QSS has no color-mix, and rounded borders / top-level windows need opaque colors
    for(const auto step : { 4, 5, 8, 10, 12, 16, 20, 24, 32, 60 }) {
        result.insert(QStringLiteral("accentA%1").arg(step), themeAlpha(accent, step / 100.0));
    }
    for(const auto step : { 8, 12, 24 }) {
        result.insert(QStringLiteral("errorA%1").arg(step), themeAlpha(result.value(QStringLiteral("error")), step / 100.0));
        result.insert(QStringLiteral("warningA%1").arg(step), themeAlpha(result.value(QStringLiteral("warning")), step / 100.0));
        result.insert(QStringLiteral("successA%1").arg(step), themeAlpha(result.value(QStringLiteral("success")), step / 100.0));
    }
    const auto& ink = light ? ThemeBlack : ThemeWhite;
    set("transparentBg4", themeColor(ink, 0.04));
    set("transparentBg6", themeColor(ink, 0.06));
    auto overSurface = [&result, &widget](const QString& token) {
        const auto color = result.value(token);
        return themeColor(themeMix(widget, themeRgb(color), color.alphaF()));
    };
    set("surfaceHover", overSurface(QStringLiteral("hoverBg")));
    set("surfacePlate", overSurface(QStringLiteral("transparentBg3")));
    set("fillDisabled", overSurface(QStringLiteral("transparentBg12")));
    set("borderStrong", themeColor(themeMix(widget, ink, 0.24)));
    set("textSecondaryOpaque", overSurface(QStringLiteral("textSecondary")));
    set("textDisabledOpaque", overSurface(QStringLiteral("textDisabled")));
    set("overlayHover", themeColor(themeMix(overlay, ink, light ? 0.04 : 0.08)));
    // Filled buttons under the mouse / pressed: the text color over the fill at 8% / 16% (Vuetify state overlay), opaque
    const auto accentRgb = themeRgb(accent);
    const auto onAccentRgb = themeRgb(themeOnAccent(accent));
    set("accentHover", themeColor(themeMix(accentRgb, onAccentRgb, 0.08)));
    set("accentPressed", themeColor(themeMix(accentRgb, onAccentRgb, 0.16)));
    const auto errorRgb = themeRgb(result.value(QStringLiteral("error")));
    set("errorHover", themeColor(themeMix(errorRgb, ThemeWhite, 0.08)));
    set("errorPressed", themeColor(themeMix(errorRgb, ThemeWhite, 0.16)));

    // chartGridLineColor: brightness (%) x mode multiplier
    const double gridAlpha = std::min(1.0, GridBrightness.Native() / 100.0 * (light ? 1.75 : 2.5));
    set("gridLine", light ? themeAlpha(0, 0, 0, gridAlpha) : themeAlpha(255, 255, 255, gridAlpha));
    return result;
}

QHash<QString, QString> WidgetsThemeManager::ResolveTokens() const
{
    return ResolveTokens(Mode.Native());
}

QHash<QString, QString> WidgetsThemeManager::ResolveTokens(WidgetsThemeMode mode) const
{
    QHash<QString, QString> result;
    const auto colors = ResolveColors(mode);
    for(auto it = colors.cbegin(); it != colors.cend(); ++it) {
        result.insert(ThemeTokenPrefix + it.key(), themeQss(it.value()));
    }

    // Ambient mode: the page background lit by the accent (top left) and the horizon (bottom right); a plain
    // background without ambient. QSS has one gradient per background: the ambient spot is mixed into the accent one
    const auto background = themeRgb(colors.value(QStringLiteral("background")));
    QString ambientGlow = themeQss(colors.value(QStringLiteral("background")));
    if(Ambient.Native()) {
        const auto top = themeMix(themeMix(background, themeRgb(colors.value(QStringLiteral("accent"))), 0.22),
                                  themeRgb(colors.value(QStringLiteral("ambient"))), mode == WidgetsThemeMode::Light ? 0.15 : 0.18);
        const auto bottom = themeMix(background, themeRgb(colors.value(QStringLiteral("ambientHorizon"))), 0.13);
        ambientGlow = QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %1, stop:0.5 %2, stop:1 %3)")
                          .arg(themeQss(themeColor(top)), themeQss(themeColor(background)), themeQss(themeColor(bottom)));
    }
    result.insert(ThemeTokenPrefix + QStringLiteral("ambientGlow"), ambientGlow);

    auto setPx = [&result](const QString& name, qint32 value) {
        result.insert(AppearanceTokenPrefix + name, QStringLiteral("%1px").arg(value));
        result.insert(AppearanceTokenPrefix + name + QStringLiteral("N"), QString::number(value));
    };
    const qint32 radius = Radius.Native();
    setPx(QStringLiteral("radius"), radius);
    setPx(QStringLiteral("widgetGap"), WidgetGap.Native());
    setPx(QStringLiteral("rowHeight"), RowHeight());
    // COMMON_THEME_VARIABLES: radii derived from Corner rounding
    setPx(QStringLiteral("radiusControl"), std::min(qint32(std::lround(radius * 1.5)), 18));
    setPx(QStringLiteral("radiusItem"), std::min(qint32(std::lround(radius * 1.25)), 14));
    const qint32 radiusSheet = std::min(qint32(std::lround(radius * 2.75)), 32);
    setPx(QStringLiteral("radiusSheet"), radiusSheet);
    setPx(QStringLiteral("radiusSheetDocked"), std::max(0, radiusSheet - 2)); // docked drawer: a step less round (vuetify-global.scss)
    setPx(QStringLiteral("cardRadius"), qint32(std::lround(radius * 0.75)));
    setPx(QStringLiteral("dialogRadius"), radius + 8);
    // WidgetsTileMetrics for the transitional QSS rules (the tiles paint themselves): @cAppearance.tileHeight, ...
    setPx(QStringLiteral("tileHeight"), m_tileMetrics.Height);
    setPx(QStringLiteral("tileCompactHeight"), m_tileMetrics.CompactHeight);
    setPx(QStringLiteral("tileFieldPitch"), m_tileMetrics.FieldPitch);
    result.insert(AppearanceTokenPrefix + QStringLiteral("gridBrightness"), QString::number(GridBrightness.Native()));
    result.insert(AppearanceTokenPrefix + QStringLiteral("gridTickScaleN"), QString::number(GridTickScale()));
    result.insert(AppearanceTokenPrefix + QStringLiteral("tableColumnLinesN"), TableColumnLines.Native() ? QStringLiteral("1") : QStringLiteral("0"));
    result.insert(AppearanceTokenPrefix + QStringLiteral("widgetToolsHoverN"), WidgetTools == WidgetsControlsVisibility::Hover ? QStringLiteral("1") : QStringLiteral("0"));
    result.insert(AppearanceTokenPrefix + QStringLiteral("tableActionsHoverN"), TableActions == WidgetsControlsVisibility::Hover ? QStringLiteral("1") : QStringLiteral("0"));
    result.insert(AppearanceTokenPrefix + QStringLiteral("ambientN"), Ambient.Native() ? QStringLiteral("1") : QStringLiteral("0"));
    return result;
}

QColor WidgetsThemeManager::Token(const QString& name) const
{
    QString key = name;
    if(key.startsWith(QChar('@'))) {
        key.remove(0, 1);
    }
    if(key.startsWith(ThemeTokenPrefix)) {
        key.remove(0, ThemeTokenPrefix.size());
    }
    // Cached (CR3-12): Token() runs on paint and data() paths, ResolveColors builds the whole palette
    const qint32 mode = qint32(Mode.Native()) == qint32(WidgetsThemeMode::Light) ? 0 : 1;
    if(!m_colorsCacheValid[mode]) {
        m_colorsCache[mode] = ResolveColors(Mode.Native());
        m_colorsCacheValid[mode] = true;
    }
    return m_colorsCache[mode].value(key);
}

void WidgetsThemeManager::invalidateColors()
{
    m_colorsCacheValid[0] = false;
    m_colorsCacheValid[1] = false;
}

qint32 WidgetsThemeManager::RowHeight() const
{
    // Balanced is the ag-grid rowHeight of Cloud (core/components/AgTable/themes.ts); Cloud keeps it for every density
    switch(GridDensity.Native()) {
    case WidgetsGridDensity::Airy: return 48;
    case WidgetsGridDensity::Dense: return 34;
    default: break;
    }
    return 42;
}

double WidgetsThemeManager::GridTickScale() const
{
    switch(GridDensity.Native()) {
    case WidgetsGridDensity::Airy: return 1.6;
    case WidgetsGridDensity::Dense: return 0.6;
    default: break;
    }
    return 1.0;
}

QColor WidgetsThemeManager::GridLineColor() const
{
    return Token(QStringLiteral("gridLine"));
}

void WidgetsThemeManager::SetTileHeight(qint32 height)
{
    height = qBound(30, height, 64);
    if(height == m_tileMetrics.Height) {
        return;
    }
    updateTileMetrics(height);
    requestApply(); // the style change makes every tile lay out with the new metrics
}

void WidgetsThemeManager::updateTileMetrics(qint32 height)
{
    const auto metrics = WidgetsTileMetrics::Make(height, Radius.Native());
    if(metrics.Height == m_tileMetrics.Height && metrics.RadiusControl == m_tileMetrics.RadiusControl
       && metrics.RadiusCompact == m_tileMetrics.RadiusCompact) {
        return;
    }
    m_tileMetrics = metrics;
    emit m_qmlTokens->GetTile()->changed();
}

QVariantMap WidgetsThemeManager::qmlColors(WidgetsThemeMode mode) const
{
    QVariantMap result;
    const auto colors = ResolveColors(mode);
    for(auto it = colors.cbegin(); it != colors.cend(); ++it) {
        result.insert(it.key(), it.value());
    }
    return result;
}

void WidgetsThemeManager::fillQSSVariables(QHash<Name, QString>& variables) const
{
    auto mode = Mode.Native();
    const auto declared = variables.value(Name("@cTheme.mode")).trimmed();
    if(declared == QStringLiteral("light")) {
        mode = WidgetsThemeMode::Light;
    } else if(declared == QStringLiteral("dark")) {
        mode = WidgetsThemeMode::Dark;
    }
    m_styleMode = mode;
    const auto tokens = ResolveTokens(mode);
    for(auto it = tokens.cbegin(); it != tokens.cend(); ++it) {
        variables.insert(Name(QStringLiteral("@") + it.key()), it.value());
    }
}

void WidgetsThemeManager::styleApplied()
{
    invalidateColors(); // any palette input changed before an apply is taken again
    m_qmlTokens->Update(qmlColors(m_styleMode), m_styleMode == WidgetsThemeMode::Dark);
    emit m_qmlTokens->GetTile()->changed(); // captionColor follows the applied colors
    OnApplied();
}

void WidgetsThemeManager::requestApply()
{
    if(!m_initialized || m_loading) {
        return;
    }
#ifdef SHARED_LIB_ADD_UI
    m_applyDelayed.Call(CDL, []{
        auto& styleSettings = SharedSettings::GetInstance().StyleSettings;
        const QString path = styleSettings.StylesQSSFile.Native();
        if(!path.isEmpty()) {
            styleSettings.InstallQSSReader(path);
        }
    });
#endif
}

void WidgetsThemeManager::save() const
{
    if(!m_initialized || m_loading) {
        return;
    }
    QSettings settings(SettingsFile(), QSettings::IniFormat);
    settings.beginGroup(QStringLiteral("Appearance"));
    settings.setValue(QStringLiteral("ThemeId"), ThemeId.Native().AsString());
    settings.setValue(QStringLiteral("Mode"), Mode.Value());
    settings.setValue(QStringLiteral("Ambient"), Ambient.Native());
    settings.setValue(QStringLiteral("Radius"), Radius.Native());
    settings.setValue(QStringLiteral("WidgetGap"), WidgetGap.Native());
    settings.setValue(QStringLiteral("GridBrightness"), GridBrightness.Native());
    settings.setValue(QStringLiteral("GridDensity"), GridDensity.Value());
    settings.setValue(QStringLiteral("TableColumnLines"), TableColumnLines.Native());
    settings.setValue(QStringLiteral("WidgetTools"), WidgetTools.Value());
    settings.setValue(QStringLiteral("TableActions"), TableActions.Value());
}
