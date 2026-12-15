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
#include <QTextDocument>
#include <QDesktopWidget>
#include <QLineEdit>
#include <QAbstractTextDocumentLayout>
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

QStyledItemDelegateBase::QStyledItemDelegateBase(QObject* parent)
    : Super(parent)
    , m_drawRichText(false)
{}

namespace {
// Set while the style paints an item that already got its background from paint(): the brush is not given to the style again.
thread_local bool BackgroundPainted = false;
// Set while an item with an open editor is painted: the editor shows the value, the item under it has no text and icon
// (an editor with a transparent background - a combo box of the style sheet - showed both texts shifted).
thread_local bool EditorShown = false;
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
        explicit BackgroundGuard(bool editorShown) { BackgroundPainted = true; EditorShown = editorShown; }
        ~BackgroundGuard() { BackgroundPainted = false; EditorShown = false; }
    } backgroundGuard(IsEditorShown(inOption, index));

    if(m_drawRichText) {
        QStyleOptionViewItem option = inOption;
        initStyleOption(&option, index);

        QStyle* style = option.widget? option.widget->style() : QApplication::style();

        QTextOption textOption;
        textOption.setAlignment(option.displayAlignment);
        textOption.setWrapMode(QTextOption::NoWrap);

        QTextDocument doc;
        option.font.setPixelSize(option.font.pixelSize() + 1);
        doc.setDefaultFont(option.font);
        doc.setDefaultTextOption(textOption);
        doc.setTextWidth(option.rect.width());
        doc.setIndentWidth(0.0);
        doc.setHtml(option.text);

        /// Painting item without text
        option.text = QString();
        option.state &= ~QStyle::State_HasFocus;
        style->drawControl(QStyle::CE_ItemViewItem, &option, painter, option.widget);

        QAbstractTextDocumentLayout::PaintContext ctx;

        ctx.palette = option.palette;

        QRect textRect = style->subElementRect(QStyle::SE_ItemViewItemText, &option);
        painter->save();
        painter->translate(textRect.topLeft());
        painter->setClipRect(textRect.translated(-textRect.topLeft()).adjusted(0,0, -rightPadding(),0));
        doc.documentLayout()->draw(painter, ctx);
        painter->restore();
    } else {
        if(index.model()->headerData(index.column(), Qt::Horizontal, UnitRole).isValid()) {
            auto opt = inOption;
            opt.displayAlignment = Qt::AlignVCenter | Qt::AlignRight;
            Super::paint(painter, opt, index);
        } else {
            Super::paint(painter, inOption, index);
        }
    }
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

void DelegatesCombobox::paint(QPainter* painter, const QStyleOptionViewItem& inOption, const QModelIndex& index) const
{
    Super::paint(painter, inOption, index);
    if(index.flags().testFlag(Qt::ItemIsEditable) && !IsEditorShown(inOption, index)) { // the open editor has its own arrow
        static auto expandIcon = IconsManager::GetInstance().GetIcon(ActionIcons::DropDown);
        const auto h = inOption.rect.height();
        if(!expandIcon.isNull() && inOption.rect.width() > dcbIconSize && h > dcbIconSize) {
            const auto tl = inOption.rect.topLeft();
            const auto br = inOption.rect.bottomRight();

            expandIcon.paint(painter, br.x() - dcbIconRightMargin - dcbIconSize, tl.y() + (h - dcbIconSize) / 2.0, dcbIconSize, dcbIconSize, Qt::AlignCenter);
        }
    }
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
    
    checkboxstyle.rect = option.rect.adjusted(2,1,-1,-1);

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
    painter->setPen(Qt::NoPen);
    painter->setBrush(value.value<QColor>());
    const qint32 iconSize = 20;
    const qint32 right = 5;
    painter->drawRoundedRect(option.rect.adjusted(9,4,-(iconSize + right + 4),-4), 4,4);
    if(index.flags().testFlag(Qt::ItemIsEditable)) {
        static auto expandIcon = IconsManager::GetInstance().GetIcon(ActionIcons::DropDown);
        const auto h = option.rect.height();

        if(!expandIcon.isNull() && option.rect.width() > iconSize && h > iconSize) {
            const auto tl = option.rect.topLeft();
            const auto br = option.rect.bottomRight();

            expandIcon.paint(painter, br.x() - right - iconSize, tl.y() + (h - iconSize) / 2.0, iconSize, iconSize, Qt::AlignCenter);
        }
    }
}

void DelegatesColor::updateEditorGeometry(QWidget* w, const QStyleOptionViewItem& option, const QModelIndex&) const
{
    Delegates::AdjustDialogEditorToCell(w, option);
}
