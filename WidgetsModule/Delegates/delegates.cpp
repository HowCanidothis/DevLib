#include "delegates.h"

#include <QLabel>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QApplication>
#include <QDateTimeEdit>
#include <QDoubleSpinBox>
#include <QWidgetAction>
#include <QTableView>
#include <QMenu>
#include <QColorDialog>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>
#include <QDesktopWidget>
#include <QLineEdit>
#include <QAbstractTextDocumentLayout>
#include <QPainter>
#include <QStyle>
#include <QHash>
#include <QToolTip>
#include <QHelpEvent>
#include <QAbstractItemView>
#include <limits>
#include <SharedModule/internal.hpp>

#include "WidgetsModule/Widgets/widgetsspinboxwithcustomdisplay.h"
#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Widgets/DateTime/widgetsdatetimepopuppicker.h"
#include "WidgetsModule/Widgets/DateTime/widgetsdatetimewidget.h"
#include "WidgetsModule/Widgets/DateTime/widgetstimewidget.h"
#include "WidgetsModule/Widgets/DateTime/widgetsdatetimeedit.h"
#include "WidgetsModule/Widgets/DateTime/widgetsmonthpicker.h"
#include "WidgetsModule/Widgets/DateTime/widgetsmonthpopuppicker.h"
#include "WidgetsModule/Managers/widgetsdialogsmanager.h"
#include "WidgetsModule/Managers/widgetsthememanager.h"
#include "WidgetsModule/TableViews/widgetstableviewbase.h"
#include "WidgetsModule/TableViews/widgetstablecolumnlayout.h"

QStyledItemDelegateBase::QStyledItemDelegateBase(QObject* parent)
    : Super(parent)
    , m_drawRichText(false)
    , m_selectionColoredIcons(false)
{}

namespace {
// Set while the style paints an item that already got its background from paint(): the brush is not given to the style again.
thread_local bool BackgroundPainted = false;
// Set while an item with an open editor is painted: the editor shows the value, the item under it has no text and icon
// (an editor with a transparent background - a combo box of the style sheet - showed both texts shifted).
thread_local bool EditorShown = false;
// The right edge of the text of the item being painted (SetTextRightLimit); max - no limit.
constexpr qint32 NoTextRightLimit = std::numeric_limits<qint32>::max();
thread_local qint32 TextRightLimit = NoTextRightLimit;
// Set while DelegatesCombobox paints an editable item: its drop-down arrow is the item decoration at the right.
thread_local bool ComboArrowPainting = false;
// Set while the item of a control column is painted without its icon (the icon is painted in the middle afterwards).
thread_local bool ControlIconPainting = false;

// The text elided to end before limit (the coordinates of option->rect). The style draws the text in SE_ItemViewItemText
// within its text margins and elides it only to that rectangle, so the shorter text fits there and is drawn as is.
void elideTextBefore(QStyleOptionViewItem* option, qint32 limit)
{
    const QWidget* widget = option->widget;
    const QStyle* style = widget != nullptr ? widget->style() : QApplication::style();
    const QRect textRect = style->subElementRect(QStyle::SE_ItemViewItemText, option, widget);
    if(textRect.isEmpty() || textRect.right() <= limit) {
        return;
    }
    const qint32 textMargin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, widget) + 1; // as QCommonStyle draws the text
    const qint32 width = qMax(0, limit - textRect.left() - 2 * textMargin);
    const auto mode = option->textElideMode == Qt::ElideNone ? Qt::ElideRight : option->textElideMode;
    option->text = QFontMetrics(option->font).elidedText(option->text, mode, width);
}

// A table with a pane of row buttons at its right edge (WidgetsAbstractViewRowAttachment sets "rowPaneReservedWidth"): the
// content of a cell that reaches under the pane ends before it, as the Cloud actions column takes its own width (UT-13: the
// edit / delete buttons covered the last digits of Northing / Easting; UT2-21: also the cell cut by the viewport edge of a
// scrolled table). Only when the whole text still fits before the pane (WP3-03: a cut-off cell showed a lone "..."): the
// value is moved, never elided by this. The background is painted on the whole cell before.
void insetBeforeRowPane(QStyleOptionViewItem* option, const std::function<qint32 ()>& textWidth)
{
    const auto* table = qobject_cast<const QTableView*>(option->widget);
    if(table == nullptr) {
        return;
    }
    // A WidgetsTableViewBase answers with the strip its columns leave (also the strip of an On hover pane before a check
    // box column, WPS-3709 C1); another table with the property of the attachment
    qint32 reserved = 0;
    if(const auto* base = qobject_cast<const WidgetsTableViewBase*>(table)) {
        reserved = base->GetRowPaneReserve();
    } else {
        reserved = table->property("rowPaneReservedWidth").toInt();
    }
    if(reserved <= 0) {
        return;
    }
    const qint32 limit = table->viewport()->width() - reserved;
    if(option->rect.right() <= limit || limit - option->rect.left() < textWidth()) {
        return;
    }
    option->rect.setRight(limit);
}

// The same pixmap in every mode: a pixmap icon without a Selected pixmap gets the style tint (highlight 30%) over its color.
QIcon everyModeIcon(const QPixmap& pixmap)
{
    QIcon result;
    for(const auto state : { QIcon::Off, QIcon::On }) {
        for(const auto mode : { QIcon::Normal, QIcon::Active, QIcon::Selected }) {
            result.addPixmap(pixmap, mode, state);
        }
    }
    return result;
}

bool hasOwnColor(const QPixmap& pixmap) // not monochrome (white, gray)
{
    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    static constexpr int MinChroma = 48; // the text colors of the themes are grays, some with a tint
    for(int y = 0; y < image.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for(int x = 0; x < image.width(); ++x) {
            const QRgb pixel = line[x];
            if(qAlpha(pixel) > 128) {
                const auto range = std::minmax({ qRed(pixel), qGreen(pixel), qBlue(pixel) });
                if(range.second - range.first >= MinChroma) {
                    return true;
                }
            }
        }
    }
    return false;
}

// The icon of a selected row that is only tinted (dark themes): an icon with the color of its kind (wellbore, plan, survey) keeps
// it, a monochrome one takes the color of the text.
QIcon tintedRowIcon(const QIcon& icon, const QSize& size, const QColor& textColor)
{
    static QHash<QString, QIcon> cache; // as in ColoredIcon: for every paint of a selected item
    const QString key = QStringLiteral("%1/%2x%3/%4").arg(icon.cacheKey()).arg(size.width()).arg(size.height()).arg(textColor.rgba());
    const auto foundIt = cache.constFind(key);
    if(foundIt != cache.constEnd()) {
        return foundIt.value();
    }
    if(cache.size() > 512) {
        cache.clear();
    }
    const QPixmap pixmap = icon.pixmap(size, QIcon::Normal, QIcon::Off);
    const QIcon result = !pixmap.isNull() && hasOwnColor(pixmap) ? everyModeIcon(pixmap)
                                                                 : QStyledItemDelegateBase::ColoredIcon(icon, size, textColor);
    cache.insert(key, result);
    return result;
}
}

QIcon QStyledItemDelegateBase::ColoredIcon(const QIcon& icon, const QSize& size, const QColor& color, QIcon::State state)
{
    // CR3-12: painted for every selected item on every paint: the recoloured icon is kept per (icon, size, color, state)
    // (GUI thread only; dropped as a whole when it grows - icons of a theme are few)
    static QHash<QString, QIcon> cache;
    const QString key = QStringLiteral("%1/%2x%3/%4/%5").arg(icon.cacheKey()).arg(size.width()).arg(size.height())
                            .arg(color.rgba()).arg(int(state));
    auto foundIt = cache.constFind(key);
    if(foundIt != cache.constEnd()) {
        return foundIt.value();
    }
    if(cache.size() > 512) {
        cache.clear();
    }
    QIcon colored = coloredIconUncached(icon, size, color, state);
    cache.insert(key, colored);
    return colored;
}

QIcon QStyledItemDelegateBase::coloredIconUncached(const QIcon& icon, const QSize& size, const QColor& color, QIcon::State state)
{
    QPixmap pixmap = icon.pixmap(size, QIcon::Normal, state);
    if(pixmap.isNull()) {
        return icon;
    }
    {
        QPainter painter(&pixmap);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn); // the color where the icon is, its alpha kept
        painter.fillRect(pixmap.rect(), color);
    }
    return everyModeIcon(pixmap);
}

QColor QStyledItemDelegateBase::SelectionTextColor()
{
    return WidgetsThemeManager::GetInstance().Token(QStringLiteral("selectionText"));
}

bool QStyledItemDelegateBase::IsDecimalWithoutAlignment(const QModelIndex& index)
{
    if(index.data(Qt::TextAlignmentRole).isValid()) {
        return false;
    }
    const int type = index.data(Qt::DisplayRole).userType();
    return type == QMetaType::Double || type == QMetaType::Float;
}

bool QStyledItemDelegateBase::IsEditorShown(const QStyleOptionViewItem& option, const QModelIndex& index)
{
    const auto* view = qobject_cast<const QAbstractItemView*>(option.widget);
    if(view == nullptr) {
        return false;
    }
    const QWidget* editor = view->indexWidget(index);
    return editor != nullptr && editor->isVisible();
}

void QStyledItemDelegateBase::initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const
{
    Super::initStyleOption(option, index);
    if(option->features & QStyleOptionViewItem::Alternate) {
        option->backgroundBrush = qvariant_cast<QBrush>(index.data(BackgroundAltRole));
    }
    if(BackgroundPainted) {
        option->backgroundBrush = QBrush();
    }
    if(EditorShown) {
        option->text.clear();
        option->icon = QIcon();
        option->features &= ~(QStyleOptionViewItem::HasDisplay | QStyleOptionViewItem::HasDecoration);
    }
    if(ControlIconPainting) {
        option->icon = QIcon();
        option->features &= ~QStyleOptionViewItem::HasDecoration;
    }
    // The kind of the column (WidgetsColumnKinds: one source with the header and the column layout, B_columns.md 2.6):
    // numbers right, controls centered, the rest left. An explicit alignment of the model wins (Cloud useNumericAlignment.ts:
    // the column alignment over the type).
    const auto kind = WidgetsColumnKinds::ForIndex(option->widget, index);
    if(!index.data(Qt::TextAlignmentRole).isValid()) {
        option->displayAlignment = WidgetsColumnKinds::Alignment(kind.Kind);
    }
    if(const auto* table = qobject_cast<const WidgetsTableViewBase*>(option->widget)) {
        const qint32 elide = table->ColumnElideMode(index.column());
        if(elide >= 0) {
            option->textElideMode = Qt::TextElideMode(elide); // SetElide (ElideMiddle for paths)
        }
        // A number ends 16 px before the cell edge (the right edge of its header title, numberPaddingRight 16 - WP4-02), not
        // at the ::item padding-right 4: >= 24 px to the next left-aligned text (R3-36). An empty decoration at the right takes
        // the extra room, so the size hint (the column layout) and the painting agree. From the cell edge the text ends after
        // the ::item border (1) and padding-right (4), the decoration with the frame margin on both its sides (2 x margin) and
        // the text margin of QCommonStyle (margin): 5 + extra + 3 x margin = 16.
        if(kind.Kind == WidgetsColumnKind::Number && numberRightPadding() && !EditorShown && (option->displayAlignment & Qt::AlignRight)
           && !(option->features & QStyleOptionViewItem::HasDecoration)) {
            const QStyle* style = option->widget->style();
            const qint32 margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, option->widget) + 1;
            static constexpr qint32 ItemBorder = 1; // style.qss QTableView::item border: 1px solid transparent
            const qint32 extra = WidgetsColumnKinds::NumberRightPadding - WidgetsColumnKinds::CellRightPadding - ItemBorder - 3 * margin;
            if(extra > 0) {
                option->icon = QIcon();
                option->features |= QStyleOptionViewItem::HasDecoration;
                option->decorationPosition = QStyleOptionViewItem::Right;
                option->decorationAlignment = Qt::AlignCenter;
                option->decorationSize = QSize(extra, 1);
            }
        }
    }
    if(m_selectionColoredIcons && (option->state & QStyle::State_Selected) && !option->icon.isNull()) {
        const QColor color = SelectionTextColor();
        if(color.isValid()) {
            // Dark themes tint the selected row, its text keeps the color. The solid accent of light mode has its own text color:
            // an icon in the color of its kind would be lost on it.
            static constexpr int SameTextLightness = 64;
            const QColor text = WidgetsThemeManager::GetInstance().Token(QStringLiteral("textDefault"));
            const bool tintedRow = text.isValid() && qAbs(text.lightness() - color.lightness()) < SameTextLightness;
            option->icon = tintedRow ? tintedRowIcon(option->icon, option->decorationSize, color)
                                     : ColoredIcon(option->icon, option->decorationSize, color);
        }
    }
    // Rich text is laid out from the markup: not elided here
    if(TextRightLimit < option->rect.right() && !m_drawRichText && (option->features & QStyleOptionViewItem::HasDisplay)
       && !option->text.isEmpty()) {
        elideTextBefore(option, TextRightLimit);
    }
}

void QStyledItemDelegateBase::paint(QPainter *painter, const QStyleOptionViewItem& inOption, const QModelIndex &index) const
{
    // The item background of the model (BackgroundRole / BackgroundAltRole) is painted here, under the item.
    // A style sheet with a border on ::item (needed for its padding) paints the rule instead of this brush,
    // so the style gets the item without the brush (once in both cases).
    {
        QStyleOptionViewItem backgroundOption = inOption;
        initStyleOption(&backgroundOption, index);
        if(backgroundOption.backgroundBrush.style() != Qt::NoBrush) {
            painter->fillRect(backgroundOption.rect, backgroundOption.backgroundBrush);
        }
    }
    struct BackgroundGuard {
        BackgroundGuard(bool editorShown, qint32 textRightLimit)
        {
            BackgroundPainted = true;
            EditorShown = editorShown;
            TextRightLimit = textRightLimit;
        }
        ~BackgroundGuard() { BackgroundPainted = false; EditorShown = false; TextRightLimit = NoTextRightLimit; }
    } backgroundGuard(IsEditorShown(inOption, index), m_textRightLimit != nullptr ? m_textRightLimit(inOption, index) : NoTextRightLimit);

    if(m_drawRichText) {
        QStyleOptionViewItem option = inOption;
        initStyleOption(&option, index);

        QStyle* style = option.widget? option.widget->style() : QApplication::style();

        // The place of the text of a plain cell: the paddings of ::item (the style does not take them into its rect of a rich text),
        // after the icon with the gap between an icon and its text. In the middle of the row, as the icon.
        static constexpr qint32 CellLeftPadding = 12; // sectionPaddingLeft of the header: border 1 + padding 8 + text margin 3
        static constexpr qint32 IconTextGap = 8;
        QRect textRect = option.rect.adjusted(CellLeftPadding, 0, -WidgetsColumnKinds::CellRightPadding, 0);
        if((option.features & QStyleOptionViewItem::HasDecoration) && !option.icon.isNull() && option.decorationPosition == QStyleOptionViewItem::Left) {
            textRect.setLeft(textRect.left() + option.decorationSize.width() + IconTextGap);
        }

        QTextOption textOption;
        textOption.setAlignment(option.displayAlignment);
        textOption.setWrapMode(QTextOption::NoWrap);

        QTextDocument doc;
        option.font.setPixelSize(option.font.pixelSize() + 1);
        doc.setDefaultFont(option.font);
        doc.setDefaultTextOption(textOption);
        doc.setDocumentMargin(0.0);
        doc.setTextWidth(textRect.width());
        doc.setIndentWidth(0.0);
        doc.setHtml(option.text);

        /// Painting item without text
        option.text = QString();
        option.state &= ~QStyle::State_HasFocus;
        style->drawControl(QStyle::CE_ItemViewItem, &option, painter, option.widget);

        QAbstractTextDocumentLayout::PaintContext ctx;

        ctx.palette = option.palette;

        // The letters in the middle, not the line boxes: a small last line has less room under it than the first one above
        const qreal docHeight = doc.size().height(); // lays the document out: the lines exist after it
        const QTextLayout* firstLayout = doc.firstBlock().layout();
        const QTextLayout* lastLayout = doc.lastBlock().layout();
        qreal lettersShift = 0.0;
        if(firstLayout->lineCount() > 0 && lastLayout->lineCount() > 0) {
            const qreal above = firstLayout->lineAt(0).ascent() - QFontMetricsF(option.font).capHeight();
            const qreal below = lastLayout->lineAt(lastLayout->lineCount() - 1).descent();
            lettersShift = (above - below) / 2.0;
        }
        const qint32 textTop = qRound((textRect.height() - docHeight) / 2.0 - lettersShift);
        painter->save();
        painter->setClipRect(textRect.adjusted(0, 0, -rightPadding(), 0));
        painter->translate(textRect.left(), textRect.top() + textTop);
        doc.documentLayout()->draw(painter, ctx);
        painter->restore();
    } else {
        auto opt = inOption;
        insetBeforeRowPane(&opt, [&]{ return sizeHint(inOption, index).width(); });
        // The alignment comes from the column kind (initStyleOption). A control column (drag handle, icon, index icon): its icon
        // in the middle of the cell, paddings 8 / 8 (B_columns.md 2.1: the style would put it at the left edge)
        const auto kind = WidgetsColumnKinds::ForIndex(opt.widget, index);
        if(kind.Kind == WidgetsColumnKind::Control) {
            QStyleOptionViewItem probe = opt;
            initStyleOption(&probe, index);
            if(!probe.icon.isNull() && probe.text.isEmpty()) {
                QSize size = kind.Control == WidgetsColumnControl::DragHandle ? QSize(16, 16) : probe.decorationSize;
                size = size.boundedTo(QSize(qMax(0, opt.rect.width() - WidgetsColumnKinds::ControlPadding), opt.rect.height()));
                {
                    struct ControlIconGuard {
                        ControlIconGuard() { ControlIconPainting = true; }
                        ~ControlIconGuard() { ControlIconPainting = false; }
                    } guard;
                    Super::paint(painter, opt, index);
                }
                const QIcon::Mode mode = !(probe.state & QStyle::State_Enabled) ? QIcon::Disabled
                                       : (probe.state & QStyle::State_Selected) ? QIcon::Selected : QIcon::Normal;
                probe.icon.paint(painter, QStyle::alignedRect(probe.direction, Qt::AlignCenter, size, opt.rect), Qt::AlignCenter, mode);
                return;
            }
        }
        Super::paint(painter, opt, index);
    }
}

bool QStyledItemDelegateBase::helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option, const QModelIndex& index)
{
    if(event != nullptr && view != nullptr && event->type() == QEvent::ToolTip && index.isValid() && !m_drawRichText) {
        const QVariant tooltip = index.data(Qt::ToolTipRole);
        if(!tooltip.isValid() || tooltip.toString().isEmpty()) {
            QStyleOptionViewItem opt = option;
            initStyleOption(&opt, index);
            if((opt.features & QStyleOptionViewItem::HasDisplay) && !opt.text.isEmpty() && !opt.text.contains(QLatin1Char('\n'))) {
                const QWidget* widget = opt.widget;
                const QStyle* style = widget != nullptr ? widget->style() : QApplication::style();
                const QRect textRect = style->subElementRect(QStyle::SE_ItemViewItemText, &opt, widget);
                const qint32 textMargin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, widget) + 1; // as QCommonStyle draws the text
                if(QFontMetrics(opt.font).horizontalAdvance(opt.text) > textRect.width() - 2 * textMargin) {
                    QToolTip::showText(event->globalPos(), opt.text, view->viewport(), view->visualRect(index));
                    return true;
                }
            }
        }
    }
    return Super::helpEvent(event, view, option, index);
}

DelegatesLineEdit::DelegatesLineEdit(QObject* parent)
    : Super(parent)
{

}

QWidget* DelegatesLineEdit::createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    auto* editor = new QLineEdit(parent);
    OnEditorAboutToBeShown(editor, index);
    return editor;
}

DelegatesComboboxCustomViewModel::DelegatesComboboxCustomViewModel(const ModelGetter& getter, QObject* parent, bool completer)
    : Super([]()-> QStringList { return {}; }, parent)
    , m_column(0)
    , m_includeCompleter(completer)
    , m_getter(getter)
{}

QWidget* DelegatesComboboxCustomViewModel::createEditor(QWidget* parent, const QStyleOptionViewItem& , const QModelIndex&) const
{
    QComboBox* comboBox = new QComboBox(parent);
    auto* model = m_getter();
    if(!m_includeCompleter) {
        comboBox->setModel(model);
        comboBox->setModelColumn(m_column);
        return comboBox;
    }

    WidgetComboboxWrapper(comboBox).Make([this, model](const WidgetComboboxWrapper& wrapper){
        wrapper.CreateCompleter(model, [](const QModelIndex&){}, m_column, QCompleter::UnsortedModel);
        wrapper.BlockWheel();
    });
    return comboBox;
}

DelegatesComboboxCustomViewModel* DelegatesComboboxCustomViewModel::SetModelColumn(int c)
{
    m_column = c; return this;
}

DelegatesCombobox::DelegatesCombobox(QObject* parent)
    : DelegatesCombobox([]{ return QStringList(); }, parent)
{

}

DelegatesCombobox::DelegatesCombobox(const std::function<QStringList ()>& valuesExtractor, QObject* parent)
    : Super(parent)
    , m_valuesExtractor(valuesExtractor)
    , m_aligment(Qt::AlignLeft)
    , m_initializeHandler([](QComboBox* , const QModelIndex& ){ return false; })
{}

QWidget* DelegatesCombobox::createEditor(QWidget* parent, const QStyleOptionViewItem& , const QModelIndex& index) const
{
    QComboBox* comboBox = new QComboBox(parent);
    WidgetWrapper(comboBox).BlockWheel();
    if(!m_initializeHandler(comboBox, index)){
        comboBox->addItems(m_valuesExtractor());
    }
    for (int i = 0; i < comboBox->count() ; ++i) {
        comboBox->setItemData(i, m_aligment, Qt::TextAlignmentRole);
    }
    auto commitData = [this, comboBox](QAbstractItemDelegate::EndEditHint hints){
        if(comboBox->lineEdit() != nullptr) {
            return;
        }
        auto* nonConstThis = const_cast<DelegatesCombobox*>(this);
        emit nonConstThis->commitData(comboBox);
        emit nonConstThis->closeEditor(comboBox, hints);
    };
    connect(comboBox, QOverload<qint32>::of(&QComboBox::activated), [commitData]{
        commitData(QAbstractItemDelegate::NoHint);
    });
    WidgetComboboxWrapper(comboBox).AddViewModelEndEditHints(commitData);
    WidgetWrapper(comboBox).InjectedCommutator("a_clickOnShow", [comboBox](QObject*){
        WidgetWrapper(comboBox).Click();
    }, 0)->Commutator.Invoke();
    return comboBox;
}

void DelegatesCombobox::setEditorData(QWidget* editor, const QModelIndex& index) const {
    QString data = index.model()->data(index, Qt::EditRole).toString();

    QComboBox* comboBox = qobject_cast<QComboBox*>(editor);
    Q_ASSERT(comboBox != nullptr);
    OnEditorAboutToBeShown(comboBox, index);

    comboBox->setCurrentText(data);
    WidgetComboboxWrapper(comboBox).FitPopupToContents(); // a narrow column cut the items: "Strai...to CL", "Strai...to VS"
}

void DelegatesCombobox::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const {
    QComboBox* combo = static_cast<QComboBox*>(editor);
    const QString& text = combo->currentText();
    OnAboutToSetModelData(combo, index);
    model->setData(index, text, Qt::EditRole);
}

void DelegatesCombobox::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& ) const {
    editor->setGeometry(option.rect);
}

static const qint32 dcbIconSize = 20;
static const qint32 dcbIconRightMargin = 5;

qint32 DelegatesCombobox::rightPadding() const
{
    return dcbIconSize + dcbIconRightMargin;
}

static const QIcon& comboArrowIcon()
{
    static auto expandIcon = IconsManager::GetInstance().GetIcon(ActionIcons::DropDown);
    return expandIcon;
}

struct ComboArrowGuard
{
    ComboArrowGuard() { ComboArrowPainting = true; }
    ~ComboArrowGuard() { ComboArrowPainting = false; }
};

void DelegatesCombobox::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const
{
    Super::initStyleOption(option, index);
    // The arrow of an editable item is its decoration at the right: the style elides the text before it (Cloud: the text is
    // elided before the chevron; it was painted over the text). Items with their own icon get the arrow over them (paint).
    if(ComboArrowPainting && !EditorShown && option->icon.isNull() && !(option->features & QStyleOptionViewItem::HasDecoration)) {
        option->icon = comboArrowIcon();
        option->features |= QStyleOptionViewItem::HasDecoration;
        option->decorationPosition = QStyleOptionViewItem::Right;
        option->decorationAlignment = Qt::AlignCenter;
        option->decorationSize = QSize(dcbIconSize, dcbIconSize);
    }
}

QSize DelegatesCombobox::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    // The arrow of an editable item takes its place at the right: the column fit (WidgetsTableViewBase) keeps the longest
    // item beside it (SD-11: "Lease ..." was cut under the arrow)
    QSize result = Super::sizeHint(option, index);
    if(index.flags().testFlag(Qt::ItemIsEditable) && !index.data(LastEditRowRole).toBool()) {
        if(index.data(Qt::DecorationRole).isValid()) {
            result.rwidth() += rightPadding();
        } else {
            // The layout of paint: the arrow is the decoration with its margins, rightPadding is some pixels less ("MWD ...")
            ComboArrowGuard arrowGuard;
            result.setWidth(Super::sizeHint(option, index).width());
        }
    }
    return result;
}

void DelegatesCombobox::paint(QPainter* painter, const QStyleOptionViewItem& inOption, const QModelIndex& index) const
{
    const auto& expandIcon = comboArrowIcon();
    const auto h = inOption.rect.height();
    // The open editor has its own arrow; the append row is a quiet "-" (DR-03: it showed a combo arrow on empty tables)
    const bool drawArrow = index.flags().testFlag(Qt::ItemIsEditable) && !IsEditorShown(inOption, index)
                           && !index.data(LastEditRowRole).toBool()
                           && !expandIcon.isNull() && inOption.rect.width() > dcbIconSize && h > dcbIconSize;
    if(!drawArrow) {
        Super::paint(painter, inOption, index);
        return;
    }
    if(!index.data(Qt::DecorationRole).isValid()) {
        ComboArrowGuard arrowGuard;
        Super::paint(painter, inOption, index);
        return;
    }
    Super::paint(painter, inOption, index);
    const auto tl = inOption.rect.topLeft();
    const auto br = inOption.rect.bottomRight();
    expandIcon.paint(painter, br.x() - dcbIconRightMargin - dcbIconSize, tl.y() + (h - dcbIconSize) / 2.0, dcbIconSize, dcbIconSize, Qt::AlignCenter);
}

DelegatesIntSpinBox::DelegatesIntSpinBox(QObject* parent)
    : QStyledItemDelegateBase(parent)
    , m_editHandler([](QAbstractItemModel*, const QModelIndex&)->bool {return true;})//todo static default
{

}

QWidget* DelegatesIntSpinBox::createEditor(QWidget* parent, const QStyleOptionViewItem& , const QModelIndex& index) const
{
    auto* spin = new WidgetsSpinBoxWithCustomDisplay(parent);
    spin->setMinimum(std::numeric_limits<qint32>().min());
    spin->setMaximum(std::numeric_limits<qint32>().max());
    spin->MakeOptional();
    OnEditorAboutToBeShown(spin, index);
    connect(spin, QOverload<qint32>::of(&QSpinBox::valueChanged), [this, index](int value){
        OnEditorValueChanged(value, index);
    });
    return spin;
}

void DelegatesIntSpinBox::setEditorData(QWidget* editor, const QModelIndex& index) const {
    auto data = index.model()->data(index, Qt::EditRole).toInt();
    auto* spin = qobject_cast<QSpinBox*>(editor);
    Q_ASSERT(spin != nullptr);
    spin->setValue(data);
}

void DelegatesIntSpinBox::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const {
    WidgetsSpinBoxWithCustomDisplay* spin = static_cast<WidgetsSpinBoxWithCustomDisplay*>(editor);
    const auto& val = ::clamp(spin->value(), spin->minimum(), spin->maximum());
    
    bool accept = true;
    OnEditingFinished(val, index, accept);
    if(accept) {
        model->setData(index, spin->IsValid() ? val : QVariant(), Qt::EditRole);
    }
}

void DelegatesIntSpinBox::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& ) const {
    editor->setGeometry(option.rect);
}

bool DelegatesIntSpinBox::editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index)
{
    if(event->type() == QEvent::MouseButtonDblClick){
        auto isEditable = m_editHandler(model, index);
        if (!isEditable){///block
            return true;
        }
    }
    return Super::editorEvent(event, model, option, index);
}

void DelegatesIntSpinBox::SetEditHandler(const std::function<bool (QAbstractItemModel*, const QModelIndex&)>& handler){
    m_editHandler = handler;
}

DelegatesDoubleSpinBox::DelegatesDoubleSpinBox(QObject* parent)
    : QStyledItemDelegateBase(parent)
    , m_editHandler([](QAbstractItemModel*, const QModelIndex&)->bool {return true;})//todo static default
{
}

QWidget* DelegatesDoubleSpinBox::createEditor(QWidget* parent, const QStyleOptionViewItem& , const QModelIndex& index) const
{
    auto* spin = new WidgetsDoubleSpinBoxWithCustomDisplay (parent);
    spin->setMinimum(-std::numeric_limits<double>::max());
    spin->setMaximum(std::numeric_limits<double>::max());
    spin->MakeOptional();
    OnEditorAboutToBeShown(spin, index);
    connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this, index](double value){
        OnEditorValueChanged(value, index);
    });
    return spin;
}

void DelegatesDoubleSpinBox::setEditorData(QWidget* editor, const QModelIndex& index) const {
    double data = index.model()->data(index, Qt::EditRole).toDouble();

    QDoubleSpinBox* spin = qobject_cast<QDoubleSpinBox*>(editor);
    Q_ASSERT(spin != nullptr);
    spin->setValue(data);
}

void DelegatesDoubleSpinBox::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const {
    WidgetsDoubleSpinBoxWithCustomDisplay* spin = static_cast<WidgetsDoubleSpinBoxWithCustomDisplay*>(editor);
    double val = spin->value();

    bool accept = true;
    OnEditingFinished(val, index, accept);
    if(accept) {
        model->setData(index, spin->IsValid() ? val : QVariant(), Qt::EditRole);
    }
}

void DelegatesDoubleSpinBox::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& ) const {
    editor->setGeometry(option.rect);
}

bool DelegatesDoubleSpinBox::editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index)
{
    if(event->type() == QEvent::MouseButtonDblClick){
        auto isEditable = m_editHandler(model, index);
        if (!isEditable){///block
            return true;
        }
    }
    return Super::editorEvent(event, model, option, index);
}

void DelegatesDoubleSpinBox::SetEditHandler(const std::function<bool (QAbstractItemModel*, const QModelIndex&)>& handler){
    m_editHandler = handler;
}

DelegatesDateTime::DelegatesDateTime(QObject* parent)
    : QStyledItemDelegateBase(parent)
{
    
}

QWidget* DelegatesDateTime::createEditor(QWidget* parent, const QStyleOptionViewItem& , const QModelIndex& index) const
{
    auto* editor = new QDateTimeEdit(parent);
	OnEditorAboutToBeShown(editor, index);
    connect(editor,&QDateTimeEdit::dateTimeChanged, [this, index](const QDateTime&dateTime){
        OnEditorValueChanged(dateTime, index);
    });
    return editor;
}

void DelegatesDateTime::setEditorData(QWidget* editor, const QModelIndex& index) const {
    const auto& dateTime = index.model()->data(index, Qt::EditRole).toDateTime();
	
    QDateTimeEdit* dt = qobject_cast<QDateTimeEdit*>(editor);
    Q_ASSERT(dt != nullptr);
	dt->setTimeSpec(dateTime.timeSpec());
    dt->setDateTime(dateTime);
}

void DelegatesDateTime::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const {
    QDateTimeEdit* dtEdit = static_cast<QDateTimeEdit*>(editor);
    QVariant dt = dtEdit->dateTime();
    OnAboutToSetData(dt, index);
    model->setData(index, dt, Qt::EditRole);
}

void DelegatesDateTime::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& ) const {
    editor->setGeometry(option.rect);
}

QString DelegatesDateTime::displayText(const QVariant& value, const QLocale&) const
{
    return value.toString();
}

DelegatesCheckBox::DelegatesCheckBox(QObject* parent)
    : QStyledItemDelegateBase(parent)
{

}

void DelegatesCheckBox::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    auto value = index.data(Qt::EditRole);
    if(value.isNull() || index.data(Qt::CheckStateRole).isValid()){
        Super::paint(painter, option, index);
        return;
    }
    QStyleOptionButton checkboxstyle;
    // Control / Check: the box in the middle of the cell, paddings 8 / 8 (B_columns.md 2.1; Cloud centers its check cells)
    const QStyle* style = QApplication::style();
    const QSize indicator(style->pixelMetric(QStyle::PM_IndicatorWidth, nullptr, option.widget),
                          style->pixelMetric(QStyle::PM_IndicatorHeight, nullptr, option.widget));
    // The last column of a scrolled table takes the row pane strip (WidgetsColumnLayout): the box stays out from under the
    // pane as the text does
    QStyleOptionViewItem cell = option;
    insetBeforeRowPane(&cell, [&]{ return indicator.width() + WidgetsColumnKinds::ControlPadding; });
    checkboxstyle.rect = QStyle::alignedRect(option.direction, Qt::AlignCenter, indicator, cell.rect);

    if(value.toBool()) {
        checkboxstyle.state = QStyle::State_On|QStyle::State_Enabled;
    } else {
        checkboxstyle.state = QStyle::State_Off|QStyle::State_Enabled;
    }
    Super::paint(painter, option, index);
    QApplication::style()->drawControl(QStyle::CE_CheckBox,&checkboxstyle, painter, option.widget);
}

bool DelegatesCheckBox::editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& , const QModelIndex& index)
{
    if(index.flags().testFlag(Qt::ItemIsEditable)) {
        if(event->type() == QEvent::MouseButtonRelease){
            model->setData(index, !model->data(index, Qt::EditRole).toBool());
            event->accept();
        } else if(event->type() == QEvent::MouseButtonDblClick){
            event->accept();
            return true;
        }
    }
    return false;
}

QString DelegatesCheckBox::displayText(const QVariant& value, const QLocale& locale) const
{
    return QString();
}

DelegatesDateTimePicker::DelegatesDateTimePicker(QObject* parent)
    : Super(parent)
{

}

QWidget* DelegatesDateTimePicker::createEditor(QWidget* parent, const QStyleOptionViewItem& , const QModelIndex& index) const
{
    auto widget = new WidgetsDatetimePopupPicker(parent);
    widget->GetLineEdit()->AutoResize = false;
    widget->GetDateTimeWidget()->CurrentDateTime = index.data(Qt::EditRole).toDateTime();
    auto min = index.data(MinLimitRole).toDateTime();
    auto max = index.data(MaxLimitRole).toDateTime();
    widget->GetDateTimeWidget()->CurrentDateTime.SetMinMax(min, max);

    m_accepted = false;
    OnEditorAboutToBeShown(widget, index);
    widget->OnDataCommit.Connect(CONNECTION_DEBUG_LOCATION, [this, widget]{
        m_accepted = true;
//        auto* nonConst = const_cast<DelegatesDateTimePicker*>(this);
//        nonConst->emit commitData(widget);
    });

    widget->OnCloseEditor.Connect(CONNECTION_DEBUG_LOCATION, [this, widget]{
        auto* nonConst = const_cast<DelegatesDateTimePicker*>(this);
        nonConst->emit commitData(widget);
        nonConst->emit closeEditor(widget);
    });
    auto* le = widget->GetLineEdit();
    WidgetWrapper(le).AddEventFilter([this, widget, le](QObject*, QEvent* e){
        if(e->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(e);
            auto* nonConst = const_cast<DelegatesDateTimePicker*>(this);
            switch(ke->key()) {
            case Qt::Key_Backtab:
                if(ke->modifiers() & Qt::ShiftModifier) {
                    if(le->currentSectionIndex() == 0) {
                        emit nonConst->commitData(widget);
                        emit nonConst->closeEditor(widget, QAbstractItemDelegate::EditPreviousItem);
                        return true;
                    }
                }
            case Qt::Key_Tab: {
                if(le->currentSectionIndex() == (le->sectionCount() - 1)) {
                    emit nonConst->commitData(widget);
                    emit nonConst->closeEditor(widget, QAbstractItemDelegate::EditNextItem);
                    return true;
                }
                break;
            }
            default: break;
            }
        }
        return false;
    });
    return widget;
}

void DelegatesDateTimePicker::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const
{
    editor->setGeometry(option.rect);
}

void DelegatesDateTimePicker::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const
{
    if(index.data(LastEditRowRole).toBool()) {
        if(!m_accepted) {
            return;
        }
    }
    auto* widget = dynamic_cast<WidgetsDatetimePopupPicker*>(editor);
    Q_ASSERT(widget != nullptr);
    QVariant dt = widget->GetDateTimeWidget()->CurrentDateTime.Native();
    OnAboutToSetData(dt, index);
    model->setData(index, dt);
}

QWidget* DelegatesTimePicker::createEditor(QWidget* parent, const QStyleOptionViewItem& , const QModelIndex& index) const
{
    auto* ac = new QWidgetAction(parent);
    auto* menu = MenuWrapper::CreatePreventedFromClosingMenu(tr("Time"));

    m_editor = new WidgetsTimeWidget(parent);
    m_editor->CurrentTime.SetMinMax(QTime::fromMSecsSinceStartOfDay(0), QTime::fromMSecsSinceStartOfDay(24*3600*1000-1));
    m_editor->CurrentTime = index.data(Qt::EditRole).toTime();
    OnEditorAboutToBeShown(m_editor, index);

    ac->setDefaultWidget(m_editor);
    menu->addAction(ac);
    return menu;
}

void Delegates::AdjustDialogEditorToCell(QWidget* editor, const QStyleOptionViewItem& option)
{
    auto* parentWidget = option.widget;
    QDesktopWidget *desktop = QApplication::desktop();

    auto* table = qobject_cast<QTableView*>(const_cast<QWidget*>(option.widget));
    if(table != nullptr) {
        parentWidget = table->viewport();
    }
    auto screenSize = desktop->screenGeometry(parentWidget);
    auto mappedPos = parentWidget->mapToGlobal(option.rect.bottomLeft());
    auto sh = editor->sizeHint();
    auto editorHeight = sh.height();
    auto editorWidth = sh.width();

    bool fitsBelow = (editorHeight + mappedPos.y() + 100) <= (screenSize.y() + screenSize.height());
    bool fitsAbove = (mappedPos.y() - editorHeight - option.rect.height()) >= screenSize.y();

    if (fitsBelow) {
        // Keep original placement below the cell
    }
    else if (fitsAbove) {
        // Flip to the top of the cell
        mappedPos -= QPoint(0, editorHeight + option.rect.height());
    }
    else {
        // Case: Fits neither up nor down -> Center completely on the screen
        int targetX = screenSize.x() + (screenSize.width() - editorWidth) / 2;
        int targetY = screenSize.y() + (screenSize.height() - editorHeight) / 2;

        // Final sanity check to make sure it doesn't bleed out of top-left boundary
        if (targetX < screenSize.x()) targetX = screenSize.x();
        if (targetY < screenSize.y()) targetY = screenSize.y();

        editor->move(targetX, targetY);
        return; // Exit early since it's already perfectly positioned
    }

    // Standard horizontal positioning if placed near the cell
    if((editorWidth + mappedPos.x()) > (screenSize.x() + screenSize.width())) {
        mappedPos -= QPoint(editorWidth - option.rect.width(), 0);
    }

    // Safety checks to prevent bleeding out of top-left bounds
    if (mappedPos.x() < screenSize.x()) mappedPos.setX(screenSize.x());
    if (mappedPos.y() < screenSize.y()) mappedPos.setY(screenSize.y());

    editor->move(mappedPos);
}

void DelegatesTimePicker::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const
{
    Delegates::AdjustDialogEditorToCell(editor, option);
}

void DelegatesTimePicker::setModelData(QWidget*, QAbstractItemModel* model, const QModelIndex& index) const
{
    QVariant dt = m_editor->CurrentTime.Native();
    OnAboutToSetData(dt, index);
    model->setData(index, dt);
}


QWidget* DelegatesDate::createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    auto* ac = new QWidgetAction(parent);
    auto* menu = MenuWrapper::CreatePreventedFromClosingMenu(tr("Date"));

    m_accepted = false;
    m_editor = new WidgetsDateTimeWidget(parent);
    m_editor->Mode = DateTimeDisplayFormatEnum::Date;
    m_editor->ConnectModel(CDL, &m_dateTime);

    m_dateTime = index.data(Qt::EditRole).toDate().startOfDay();
    m_editor->OnApplyActivate.Connect(CDL, [this, menu]{
        m_accepted = true;
        menu->close();        
    });
    OnEditorAboutToBeShown(m_editor, index);

    ac->setDefaultWidget(m_editor);
    menu->addAction(ac);
    return menu;
}

void DelegatesDate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
}

void DelegatesDate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const
{
    if(index.data(LastEditRowRole).toBool()) {
        if(!m_accepted) {
            return;
        }
    }
    QVariant dt = m_dateTime.Native();
    OnAboutToSetData(dt, index);
    model->setData(index, dt);
}

void DelegatesDate::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    Delegates::AdjustDialogEditorToCell(editor, option);
}

void DelegatesMonth::SetDiplayText(const DisplayHandler& displayHandler)
{
    m_displayHandler = displayHandler;
}

QString DelegatesMonth::displayText(const QVariant& value, const QLocale& locale) const
{
    if(m_displayHandler == nullptr){
        return Super::displayText(value, locale);
    }
    return m_displayHandler(value, locale);
}

QWidget* DelegatesMonth::createEditor(QWidget* parent, const QStyleOptionViewItem&, const QModelIndex& index) const
{
    m_apply = false;
    auto* ac = new QWidgetAction(parent);
    auto* menu = MenuWrapper::CreatePreventedFromClosingMenu(tr("Month"));

    m_editor = new WidgetsMonthPicker(parent);
    m_editor->Date = index.data(Qt::EditRole).toDate();
    m_editor->OnApply.Connect(CDL, [this, menu]{
        m_apply = true;
        menu->close();
    });
    m_editor->OnCancel.Connect(CDL, [menu]{
        menu->close();
    });
    OnEditorAboutToBeShown(m_editor, index);

    ac->setDefaultWidget(m_editor);
    menu->addAction(ac);
    return menu;
}

void DelegatesMonth::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const
{
    Delegates::AdjustDialogEditorToCell(editor, option);
}

void DelegatesMonth::setEditorData(QWidget*, const QModelIndex&) const
{
}

void DelegatesMonth::setModelData(QWidget* w, QAbstractItemModel* model, const QModelIndex& index) const
{
    if(index.data(LastEditRowRole).toBool()) {
        if(!m_apply) {
            return;
        }
    }
    QVariant dt = m_editor->Date.Native();
    OnAboutToSetData(dt, index);
    model->setData(index, dt);
}

void DelegatesDateTimePicker::AttachDateTimeRange(DelegatesDateTimePicker* delegate, const QPair<int,int>& columns, LocalPropertyDateTime* start, LocalPropertyDateTime* stop)
{
    delegate->OnEditorAboutToBeShown.Connect(CONNECTION_DEBUG_LOCATION, [columns, start, stop](QWidget* w, const QModelIndex& index){
        auto* picker = reinterpret_cast<WidgetsDatetimePopupPicker*>(w);
        auto& currentDateTime = picker->GetDateTimeWidget()->CurrentDateTime;
        currentDateTime = index.data(Qt::EditRole).toDateTime();

        if(currentDateTime.IsRealTime()) {
            if(index.column() == columns.second) {
                auto startDateTime = index.model()->index(index.row(), columns.first).data(Qt::EditRole).toDateTime();
                currentDateTime = startDateTime.isValid() ? startDateTime : QDateTime::currentDateTimeUtc();
            } else {
                auto startDateTime = index.model()->index(index.row() - 1, columns.second).data(Qt::EditRole).toDateTime();
                currentDateTime = startDateTime.isValid() ? startDateTime : QDateTime::currentDateTimeUtc();
            }
        }
        currentDateTime.SetMinMax(*start, *stop);
    });
}

QString DelegatesColor::displayText(const QVariant&, const QLocale&) const
{
    return QString();
}

QWidget* DelegatesColor::createEditor(QWidget*, const QStyleOptionViewItem&, const QModelIndex& index) const
{
    auto dialog = WidgetColorDialogWrapper(new QColorDialog(WidgetsDialogsManager::GetInstance().GetParentWindow())).SetShowAlpha(m_alphaEnabled)
                   .SetDefaultLabels();
    auto wdialog = new WidgetsDialog();
    wdialog->SetContent(dialog);
    wdialog->AddButton(WidgetsDialogsManagerDefaultButtons::CancelButton())->hide();
    wdialog->AddButton(WidgetsDialogsManagerDefaultButtons::ApplyButton());
    if(m_addResetColor) {
        wdialog->AddButton(WidgetsDialogsManagerDefaultButtons::ActionRoleButton(TR(tr("Reset Color")), Name()));
    }
    wdialog->Initialize([wdialog](qint32 onDone) {
        if(onDone == 2) {
            wdialog->setProperty("a_resetColor", true);
            wdialog->close();
        }
        return true;
    });

    wdialog->setWindowFlag(Qt::FramelessWindowHint);
    m_editor = wdialog;
    OnEditorAboutToBeShown(m_editor, index);

    return wdialog;
}

void DelegatesColor::setEditorData(QWidget*, const QModelIndex& index) const
{
    m_editor->GetView<QColorDialog>()->setCurrentColor(index.data(Qt::EditRole).value<QColor>());
}

void DelegatesColor::setModelData(QWidget*, QAbstractItemModel* model, const QModelIndex& index) const
{
    if(m_editor->property("a_resetColor").toBool()) {
        model->setData(index, QColor());
        return;
    }
    if(m_editor->result() == QDialog::Accepted) {
        model->setData(index, m_editor->GetView<QColorDialog>()->currentColor());
    }
}

void DelegatesColor::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    auto value = index.data(Qt::EditRole);
    if(value.isNull()) {
        Super::paint(painter, option, index);
        return;
    }

    Super::paint(painter, option, index);
    // Cloud: a small color dot at the text start instead of a cell-wide block with a drop-down arrow (SD-11); a click opens the
    // picker (the edit trigger) as before
    static constexpr qint32 DotSize = 12;
    static constexpr qint32 DotLeft = 9; // the text inset of the cells
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(value.value<QColor>());
    const QRectF dot(option.rect.left() + DotLeft, option.rect.top() + (option.rect.height() - DotSize) / 2.0, DotSize, DotSize);
    painter->drawEllipse(dot);
    painter->restore();
}

void DelegatesColor::updateEditorGeometry(QWidget* w, const QStyleOptionViewItem& option, const QModelIndex&) const
{
    Delegates::AdjustDialogEditorToCell(w, option);
}
