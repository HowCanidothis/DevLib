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

// Column kinds of the tables on WidgetsTableViewBase (B_columns.md 2.1). Resolved once per column by WidgetsColumnKinds::Resolve
// (TableViews/widgetstablecolumnlayout.h); the model header alignment, the delegate (alignment, padding, elide) and the column
// layout (WidgetsColumnLayout) all read that one result instead of guessing each on its own.
enum class WidgetsColumnKind
{
    Auto = 0, // not declared: resolved from the model (UnitRole, the value type) and the delegate
    Text,     // names, descriptions, enums, paths: left, elided first when the table is too narrow
    Number,   // measurements, numbers: right (value and title), never elided
    Date,     // date / time: left, never elided
    Control,  // a control of fixed width (drag handle, check box, color, icon, actions, index): centered, never measured as text
    Record    // a column of a transposed table (InitializeVertical): one width for every record
};

enum class WidgetsColumnControl
{
    None = 0,
    DragHandle, // drag icon 16 + 2 x 8 = 32
    Check,      // check box 18 + 16 = 34
    Color,      // dot 12 + gap 4 + arrow 16 + 16 = 48
    Icon,       // icon 20 + 16 = 36
    Actions,    // n x 28 + (n - 1) x 4 + 16 (contentWidth)
    Index       // the longest number + 16, at least 40
};

enum class WidgetsColumnLayoutMode
{
    Content,   // widths from the titles and values (B_columns.md 2.4)
    Fill,      // Content, the free width evenly over all the columns: a short table of numbers in a dialog (Cloud flex: 1)
    Transposed // columns are records (Run Summary, AC Risk): one width for all, max(Want) up to 240
};

// headerData(section, Qt::Horizontal, role) roles of the column layout. A model that knows its columns declares them (the
// builder: AddDragField -> Control / DragHandle); otherwise WidgetsColumnKinds::Resolve finds the kind.
enum WidgetsColumnRoles
{
    ColumnKindRole = Qt::UserRole + 0x4C00, // qint32(WidgetsColumnKind)
    ColumnControlRole,                      // qint32(WidgetsColumnControl)
    ColumnKeyRole,                          // QByteArray: the stable key of the saved header state (default: the logical index)
    ColumnControlWidthRole                  // qint32: the content width of the control (Actions), -1 - the default of the control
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
        // Column layout (WidgetsColumnLayout, B_columns.md 3.2): declared by the view only where the model does not know
        WidgetsColumnKind Kind = WidgetsColumnKind::Auto;
        WidgetsColumnControl Control = WidgetsColumnControl::None;
        qint32 ControlContentWidth = -1;
        bool Primary = false;
        qint32 Priority = 0;
        qint32 MinWidth = -1;
        qint32 MaxWidth = -1;
        qint32 ElideMode = -1; // Qt::TextElideMode; -1 - the view's
        bool Resizable = true;

        ColumnParam& MoveTo(qint32 logicalIndex) { ReplacePlaceTo = logicalIndex; return *this; }
        ColumnParam& ShowAlways() { Visible = true; CanBeHidden = false; return *this; }
        ColumnParam& Show() { Visible = true; return *this; }
        ColumnParam& Add() { Visible = true; CanBeHidden = true; return *this;  }
        ColumnParam& Hide() { Visible = false; return *this;  }
        ColumnParam& Remove() { Visible = false; CanBeHidden = false; return *this;  }

        // Only if the model does not know the kind of the column (or is wrong)
        ColumnParam& SetKind(WidgetsColumnKind kind) { Kind = kind; return *this; }
        // A control column: its width is the control + the cell paddings 8 / 8 (contentWidth -1: the default of the control)
        ColumnParam& SetControl(WidgetsColumnControl control, qint32 contentWidth = -1) { Kind = WidgetsColumnKind::Control; Control = control; ControlContentWidth = contentWidth; return *this; }
        // The identifier column: narrowed last, double share of the free width, never hidden
        ColumnParam& SetPrimary() { Primary = true; Visible = true; CanBeHidden = false; return *this; }
        // Text columns: a lower priority is narrowed earlier (default 0)
        ColumnParam& SetPriority(qint32 priority) { Priority = priority; return *this; }
        // Width limits in px; -1 - the default of the kind (Text 48 / 600, Number: its values)
        ColumnParam& SetWidthRange(qint32 min, qint32 max) { MinWidth = min; MaxWidth = max; return *this; }
        ColumnParam& SetElide(Qt::TextElideMode mode) { ElideMode = mode; return *this; }
        ColumnParam& SetResizable(bool resizable) { Resizable = resizable; return *this; }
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

    QMap<qint32, ColumnParam> ColumnsParams;
    Latin1Name StateTag;
    bool UseStandardActions = true;
    bool UseStandardActionHandlers = false;
    WidgetsColumnLayoutMode LayoutMode = WidgetsColumnLayoutMode::Content;
    bool ColumnsResettable = true;
    DescTableViewParams& SetLayoutMode(WidgetsColumnLayoutMode mode) { LayoutMode = mode; return *this; }
    // "Autosize column" / "Reset columns" in the column menu (default true)
    DescTableViewParams& SetColumnsResettable(bool resettable) { ColumnsResettable = resettable; return *this; }

    // The vertical header only (InitializeVertical: a transposed table, one row per field). The horizontal header of a
    // WidgetsTableViewBase does not use it: the column layout owns the widths (B_columns.md 3.2) and fills the table itself.
    bool StretchLastSection = true;
    bool SectionsMovable = true;
    bool SectionsClickable = true;
    bool HighlightSections = true;
    bool DropIndicatorShown = true;
    bool SortIndicatorShown = true;
    DescTableViewParams& SetVerticalStretchLastSection(bool state) { StretchLastSection = state; return *this; }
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

// Width of every side drawer: the minimum width of a drawer in the drawer host and the width of an inline drawer (WidgetsToolBar).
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
