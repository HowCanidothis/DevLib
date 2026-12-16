#ifndef WIDGETSDECLARATIONS_H
#define WIDGETSDECLARATIONS_H

#include <QHash>
#include <SharedModule/internal.hpp>

#ifdef WIDGETS_MODULE_LIB
#include <QDialogButtonBox>
#endif

enum class GroupKeyboardSeparator {
    Space,
    Semicolon,
    Tab,
    Hash,
    Pipe,
    Comma,
    First = Space,
    Last = Comma,
};

template<>
struct EnumHelper<GroupKeyboardSeparator>
{
    static QStringList GetNames() { return { tr("Space"), ";", tr("Tab"), "#", "|", ","}; }
    Q_DECLARE_TR_FUNCTIONS(EnumHelper)
};

enum class DecimalKeyboardSeparator {
    Dot,
    Comma,
    First = Dot,
    Last = Comma,
};

template<>
struct EnumHelper<DecimalKeyboardSeparator>
{
    static QStringList GetNames() { return { ".", ","}; }
    Q_DECLARE_TR_FUNCTIONS(EnumHelper)
};

enum class DateTimeDisplayFormatEnum {
    DateTime,
    Date,
    Time,
    Month,
    First = DateTime,
    Last = Month
};

template<>
struct EnumHelper<DateTimeDisplayFormatEnum>
{
    static QStringList GetNames() { return { tr("Date Time"), tr("Date"), tr("Time"), tr("Month")}; }
    Q_DECLARE_TR_FUNCTIONS(EnumHelper)
};

template<class T> class TViewModelsTableBase;
template<class T> class TViewModelsEditTable;

struct DescWidgetsLocationAttachmentParams
{
    DescWidgetsLocationAttachmentParams(QuadTreeF::BoundingRect_Location location = QuadTreeF::Location_Center)
        : Location(location)
        , Delay(0)
        , RelativeParent(nullptr)
        , FullParentSize(true)
        , AddSizeAdjuster(true)
    {}

    QuadTreeF::BoundingRect_Location Location;
    qint32 Delay;
    QWidget* RelativeParent;
    QPoint Offset;
    bool FullParentSize;
    bool AddSizeAdjuster;

    DescWidgetsLocationAttachmentParams& SetOffset(const QPoint& offset) { Offset = offset; return *this; }
    DescWidgetsLocationAttachmentParams& SetDelay(qint32 delay) { Delay = delay; return *this; }
    DescWidgetsLocationAttachmentParams& SetRelativeParent(QWidget* parent) { RelativeParent = parent; return *this; }
    DescWidgetsLocationAttachmentParams& DisableFullParentSize() { FullParentSize = false; return *this; }
    DescWidgetsLocationAttachmentParams& RemoveSizeAdjuster() { AddSizeAdjuster = false; return *this; }
};

#ifdef WIDGETS_MODULE_LIB
struct WidgetsDialogsManagerButtonStruct
{
    QDialogButtonBox::ButtonRole Role;
    FTranslationHandler Text;
    Name Icon;

    WidgetsDialogsManagerButtonStruct()
        : Role(QDialogButtonBox::RejectRole)
    {}
    WidgetsDialogsManagerButtonStruct(QDialogButtonBox::ButtonRole role, const FTranslationHandler& text)
        : Role(role)
        , Text(text)
    {}
    WidgetsDialogsManagerButtonStruct(QDialogButtonBox::ButtonRole role, const FTranslationHandler& text, const Name& icon)
        : Role(role)
        , Text(text)
        , Icon(icon)
    {}
};

// Button look in QSS: the a_control property (number = value). A button without a role is the default button.
enum class ButtonRole
{
    Icon = 1,          // square icon button
    Save = 2,          // primary (accent fill)
    Reset = 3,         // destructive (error fill)
    Cancel = 4,        // drawn as the default button
    AddIcon = 5,       // icon + text, checked - accent text
    AddIconAccented = 6, // icon + text in the accent color
    Tab = 7,           // tab button, checked - accent underline
    AddIconCounter = 8, // icon + text + counter badge on the right (WidgetAbstractButtonWrapper::WidgetCounter)
    MenuNoArrow = 9,   // default button with a menu, without the end arrow (menu indicator)
    Selector = 10,     // value selector with a menu (reference / projection of a view): filled by default (cbtn.secondary)
    IconWithText = 13  // icon + text, left aligned, checked - accent text
};

struct WidgetsDialogsManagerDefaultButtons
{
    static WidgetsDialogsManagerButtonStruct ConfirmButton();
    static WidgetsDialogsManagerButtonStruct CloseButton();
    static WidgetsDialogsManagerButtonStruct ApplyButton();
    static WidgetsDialogsManagerButtonStruct SaveButton();
    static WidgetsDialogsManagerButtonStruct OkButton();
    static WidgetsDialogsManagerButtonStruct CancelButton();
    static WidgetsDialogsManagerButtonStruct DiscardButton();
    static WidgetsDialogsManagerButtonStruct DeleteButton();
    static WidgetsDialogsManagerButtonStruct ReplaceButton();
    static WidgetsDialogsManagerButtonStruct MergeButton();
    static WidgetsDialogsManagerButtonStruct InsertButton();
    static WidgetsDialogsManagerButtonStruct SelectButton();
    static WidgetsDialogsManagerButtonStruct ImportButton();

    static WidgetsDialogsManagerButtonStruct SaveRoleButton(const FTranslationHandler& text);
    static WidgetsDialogsManagerButtonStruct CancelRoleButton(const FTranslationHandler& text);
    static WidgetsDialogsManagerButtonStruct DiscardRoleButton(const FTranslationHandler& text);
    static WidgetsDialogsManagerButtonStruct ActionRoleButton(const FTranslationHandler& text, const Name& icon);

    Q_DECLARE_TR_FUNCTIONS(WidgetsDialogsManagerDefaultButtons)
};

struct DescCustomDialogParams
{
    QVector<WidgetsDialogsManagerButtonStruct> Buttons;
    QWidget* View = nullptr;
    qint32 DefaultButtonIndex = 0;
    bool DefaultSpacing = true;
    FTranslationHandler Title;
    std::function<void (const QVector<QAbstractButton*>&)> OnInitialized;
    std::function<bool (qint32)> OnDone;
    std::optional<bool> Resizeable;
    std::optional<bool> Closeable;
    std::function<void (bool)> DontShowHandler;
    QSize CustomSize;

    DescCustomDialogParams& SetDontShowHandler(const std::function<void (bool)>& dontShowHandler) { DontShowHandler = dontShowHandler; return *this; }
    DescCustomDialogParams& SetResizeable(){ Resizeable = true; return *this; }
    DescCustomDialogParams& SetNoClose(){ Closeable = false; return *this; }
    DescCustomDialogParams& SetOnDone(const std::function<bool (qint32)>& onDone){ OnDone = onDone; return *this; }
    DescCustomDialogParams& SetOnInitialized(const std::function<void (const QVector<QAbstractButton*>&)>& onInitialized) { OnInitialized = onInitialized; return *this; }
    DescCustomDialogParams& SetTitle(const FTranslationHandler& title) { Title = title; return *this; }
    DescCustomDialogParams& FillWithText(const QString& text);
    DescCustomDialogParams& SetCustomSize(const QSize& size) { CustomSize = size; return *this; }
    DescCustomDialogParams& SetDefaultSpacing(bool defaultSpacing) { DefaultSpacing = defaultSpacing; return *this; }
    DescCustomDialogParams& AddButton(const WidgetsDialogsManagerButtonStruct& button)
    {
        Buttons.append(button);
        return *this;
    }
    template<typename ... Args>
    DescCustomDialogParams& AddButtons(const Args&... buttons)
    {
        adapters::Combine([&](const auto& button){
            AddButton(button);
        }, buttons...);
        return *this;
    }
    DescCustomDialogParams& SetView(QWidget* view) { Q_ASSERT(View == nullptr); View = view; return *this; }
};
Q_DECLARE_METATYPE(DescCustomDialogParams)

struct DescShowDialogParams
{
    bool Modal = true;
    bool ResizeToDefault = false;
    std::function<void (qint32)> OnResult = [](qint32){};

    DescShowDialogParams& SetOnResult(const std::function<void (qint32)>& onResult) { OnResult = onResult; return *this; }
    DescShowDialogParams& SetModal(bool modal) { Modal = modal; return *this; }
    DescShowDialogParams& SetResizeToDefault(bool resize) { ResizeToDefault = resize; return *this; }
};


struct DescTableViewParams
{
    struct ColumnParam
    {
        bool Visible = true;
        bool CanBeHidden = true;
        qint32 ReplacePlaceTo = -1;
        qint32 FixedSize = -1;

        ColumnParam& MoveTo(qint32 logicalIndex) { ReplacePlaceTo = logicalIndex; return *this; }
        ColumnParam& ShowAlways() { Visible = true; CanBeHidden = false; return *this; }
        ColumnParam& Show() { Visible = true; return *this; }
        ColumnParam& Add() { Visible = true; CanBeHidden = true; return *this;  }
        ColumnParam& Hide() { Visible = false; return *this;  }
        ColumnParam& Remove() { Visible = false; CanBeHidden = false; return *this;  }
        ColumnParam& SetFixedSize(qint32 size) { FixedSize = size; return *this; }
    };

    DescTableViewParams(const QSet<qint32>& ignoreColumns);
    DescTableViewParams() {}

    DescTableViewParams& SetUseStandardActions(bool use)
    {
        UseStandardActions = use;
        return *this;
    }

    DescTableViewParams& CreateStandardActionHandlers()
    {
        UseStandardActionHandlers = true;
        return *this;
    }

    DescTableViewParams& ShowColumns(const QVector<qint32>& columns)
    {
        for(auto column : columns) {
            Column(column).Show();
        }
        return *this;
    }

    DescTableViewParams& ShowColumnsAlways(const QVector<qint32>& columns)
    {
        for(auto column : columns) {
            Column(column).ShowAlways();
        }
        return *this;
    }

    DescTableViewParams& HideColumns(const QVector<qint32>& columns)
    {
        for(auto column : columns) {
            Column(column).Hide();
        }
        return *this;
    }

    DescTableViewParams& AddColumns(const QVector<qint32>& columns)
    {
        for(auto column : columns) {
            Column(column).Add();
        }
        return *this;
    }

    DescTableViewParams& RemoveColumns(const QVector<qint32>& columns)
    {
        for(auto column : columns) {
            Column(column).Remove();
        }
        return *this;
    }

    DescTableViewParams& RemoveTill(qint32 count)
    {
        while(--count != -1) {
            Column(count).Remove();
        }
        return *this;
    }

    DescTableViewParams& HideTill(qint32 count)
    {
        while(--count != -1) {
            Column(count).Hide();
        }
        return *this;
    }

    DescTableViewParams& Make(const std::function<void (DescTableViewParams& params)>& handler)
    {
        handler(*this);
        return *this;
    }

    ColumnParam& Column(qint32 column)
    {
        auto foundIt = ColumnsParams.find(column);
        if(foundIt == ColumnsParams.end()) {
            return *ColumnsParams.insert(column, ColumnParam());
        }
        return foundIt.value();
    }
    DescTableViewParams& SetStateTag(const Latin1Name& stateTag) { StateTag = stateTag; return *this; }
    // Default widths of the columns: { logicalIndex, width }. InitializeHorizontal applies them after the header gets the model
    // and before the header state is registered, so a saved state of StateTag wins over them
    DescTableViewParams& SetColumnsWidths(const QVector<std::pair<qint32, qint32>>& widths)
    {
        for(const auto& [column, width] : widths) {
            ColumnsWidths.insert(column, width);
        }
        return *this;
    }

    QMap<qint32, ColumnParam> ColumnsParams;
    QMap<qint32, qint32> ColumnsWidths;
    Latin1Name StateTag;
    bool UseStandardActions = true;
    bool UseStandardActionHandlers = false;

    bool StretchLastSection = true;
    bool SectionsMovable = true;
    bool SectionsClickable = true;
    bool HighlightSections = true;
    bool DropIndicatorShown = true;
    bool SortIndicatorShown = true;
    DescTableViewParams& SetStretchLastSection (bool state) { StretchLastSection = state; return *this; }
    DescTableViewParams& SetSectionsMovable    (bool state) { SectionsMovable = state; return *this; }
    DescTableViewParams& SetSectionsClickable  (bool state) { SectionsClickable = state; return *this; }
    DescTableViewParams& SetHighlightSections  (bool state) { HighlightSections = state; return *this; }
    DescTableViewParams& SetDropIndicatorShown (bool state) { DropIndicatorShown = state; return *this; }
    DescTableViewParams& SetSortIndicatorShown (bool state) { SortIndicatorShown = state; return *this; }
};

inline DescTableViewParams::DescTableViewParams(const QSet<qint32>& ignoreColumns)
    : DescTableViewParams()
{
    for(const auto& column : ignoreColumns) {
        ColumnsParams.insert(column, ColumnParam().ShowAlways());
    }
}
#endif

using WidgetsGlobalTableActionsScopeHandlersPtr = SharedPointer<struct WidgetsGlobalTableActionsScopeHandlers>;
template<class Enum>
using ViewModelsCategoriesContainer = QVector<std::pair<FTranslationHandler, QVector<Enum>>>;
template<class Enum>
ContainerBuilder<ViewModelsCategoriesContainer<Enum>> ViewModelsCategoriesContainerCreate() { return ContainerBuilder<ViewModelsCategoriesContainer<Enum>>(); }
using ModelsStandardListModelContainer = QVector<QHash<qint32, QVariant>>;

// Width of every side drawer: in a splitter (WidgetsToolBar::BindDrawerButton) and over a view (property a_overlay).
// Comes from the theme: palette.qss qproperty-drawerWidth (token cDrawer.widthN) -> SharedSettings MetricSettings.DrawerWidth.
qint32 WidgetsDrawerWidth();

namespace WidgetProperties {
DECLARE_GLOBAL_CHAR(ExtraFieldsCount)
DECLARE_GLOBAL_CHAR(InnerSplitter)
DECLARE_GLOBAL_CHAR(Footer)
DECLARE_GLOBAL_CHAR(InvertedModel)
DECLARE_GLOBAL_CHAR(ActionWidget)
DECLARE_GLOBAL_CHAR(Highlighted)
DECLARE_GLOBAL_CHAR(VSeparator) // QFrame - vertical separator line between groups of controls (QSS QFrame[VSeparator=true])
}

#endif // WIDGETSDECLARATIONS_H
