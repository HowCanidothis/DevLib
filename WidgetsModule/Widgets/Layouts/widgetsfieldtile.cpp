#include "widgetsfieldtile.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMetaProperty>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QScreen>
#include <QStyle>
#include <QStyleOption>
#include <QStylePainter>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextEdit>
#include <QToolTip>
#include <QtMath>

#include "WidgetsModule/Managers/widgetsthememanager.h"
#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Widgets/widgetsspinboxwithcustomdisplay.h"
#include "WidgetsModule/widgetsdeclarations.h"
#include "widgetsfilledform.h"
#include "widgetslayoutcomponent.h"

namespace {

// a_roomyTile, set by the owner of the tile (WidgetsInputDialogView): a single field of a message dialog has RoomyExtra more between
// the caption and the value, and is that much higher
const qint32 RoomyExtra = 4;

WidgetsTileMetrics tileMetrics(const QWidget* tile)
{
    WidgetsTileMetrics result = WidgetsThemeManager::GetInstance().TileMetrics();
    if(tile->property("a_roomyTile").toBool()) {
        result.Height += RoomyExtra;
        result.ValueTop += RoomyExtra;
    }
    return result;
}

QColor tileToken(const char* name)
{
    return WidgetsThemeManager::GetInstance().Token(QString::fromLatin1(name));
}

// The error message under an error tile (spec A 2.2.5: 11px, from the value x 9; Cloud v-messages under the field)
const qint32 ErrorFontSize = 11;
const qint32 ErrorMessageGap = 4; // between the box and the message line

bool layoutContains(QLayout* layout, const QWidget* widget)
{
    if(layout == nullptr || widget == nullptr) {
        return false;
    }
    for(qint32 i = 0; i < layout->count(); ++i) {
        QLayoutItem* item = layout->itemAt(i);
        if(item->widget() == widget || (item->layout() != nullptr && layoutContains(item->layout(), widget))) {
            return true;
        }
    }
    return false;
}

QBoxLayout* boxLayoutOf(QLayout* layout, const QWidget* widget, qint32* index)
{
    if(layout == nullptr) {
        return nullptr;
    }
    for(qint32 i = 0; i < layout->count(); ++i) {
        QLayoutItem* item = layout->itemAt(i);
        if(item->widget() == widget) {
            if(auto* box = qobject_cast<QBoxLayout*>(layout)) {
                *index = i;
                return box;
            }
            return nullptr;
        }
        if(item->layout() != nullptr) {
            if(auto* result = boxLayoutOf(item->layout(), widget, index)) {
                return result;
            }
        }
    }
    return nullptr;
}

// The tooltip of an elided text (defined below with the caption elide)
void updateElideToolTip(QWidget* widget, const QString& text, bool elided);

// mdi-calendar (the prepend icon of Cloud DatePickerMenu) in a size x size box, the same glyph as the QML DateField CalendarIcon:
// the frame 3..21 (radius 2, 2px sides, the top bar to 8), the rings 6..8 / 16..18 from 1 to 3, the day 12..17 (24px view box)
void paintCalendarGlyph(QPainter& painter, const QRectF& box, const QColor& color)
{
    const qreal unit = box.width() / 24.0;
    auto rect = [&](qreal x, qreal y, qreal w, qreal h) { return QRectF(box.left() + x * unit, box.top() + y * unit, w * unit, h * unit); };
    QPainterPath frame;
    frame.addRoundedRect(rect(3.0, 3.0, 18.0, 18.0), 2.0 * unit, 2.0 * unit);
    QPainterPath inside;
    inside.addRect(rect(5.0, 8.0, 14.0, 11.0));
    QPainterPath glyph = frame.subtracted(inside);
    glyph.addRect(rect(6.0, 1.0, 2.0, 3.0));
    glyph.addRect(rect(16.0, 1.0, 2.0, 3.0));
    glyph.addRect(rect(12.0, 12.0, 5.0, 5.0));
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawPath(glyph);
}

}

// A long value of a non-editable combo box elided (Cloud .v-select__selection-text: text-overflow ellipsis) instead of cut at the
// arrow (QComboBox clips its text). Only a value that does not fit is painted here, the rest keeps the paint of the combo box. Once
// per combo box (the tile binds its combo box editor; WidgetsDrawer::Adopt the bare ones).
void WidgetsComboBoxElideText(QComboBox* comboBox)
{
    if(comboBox->property("w_elideBound").toBool()) {
        return;
    }
    comboBox->setProperty("w_elideBound", true);
    WidgetWrapper(comboBox).AddEventFilter([comboBox](QObject*, QEvent* e) {
        if(e->type() != QEvent::Paint || comboBox->isEditable() || comboBox->currentIndex() < 0) {
            return false;
        }
        // The option of QComboBox::initStyleOption (protected)
        QStyleOptionComboBox option;
        option.initFrom(comboBox);
        option.editable = false;
        option.frame = comboBox->hasFrame();
        option.subControls = QStyle::SC_All;
        option.activeSubControls = QStyle::SC_None;
        option.iconSize = comboBox->iconSize();
        option.currentIcon = comboBox->itemIcon(comboBox->currentIndex());
        option.currentText = comboBox->currentText();
        if(comboBox->hasFocus()) {
            option.state |= QStyle::State_Selected;
        }
        if(comboBox->view() != nullptr && comboBox->view()->isVisible()) {
            option.state |= QStyle::State_On; // the list is open
        }
        QRect textRect = comboBox->style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, comboBox);
        if(!option.currentIcon.isNull()) {
            textRect.setLeft(textRect.left() + option.iconSize.width() + 4);
        }
        const qint32 available = textRect.width() - 2; // the label is drawn 1px inside the field
        const bool elided = available > 0 && option.fontMetrics.horizontalAdvance(option.currentText) > available;
        // The full value as the tooltip while it is cut (spec A 2.2.6, WP4-03: "RKB=2869+25 ..." of a locked Datum could not be read):
        // on the combo box and on its tile (the caption area)
        updateElideToolTip(comboBox, option.currentText, elided);
        if(auto* tile = qobject_cast<WidgetsFieldTileBase*>(comboBox->parentWidget())) {
            updateElideToolTip(tile, option.currentText, elided);
        }
        if(!elided) {
            return false; // fits: the usual paint
        }
        option.currentText = option.fontMetrics.elidedText(option.currentText, Qt::ElideRight, available);
        QStylePainter painter(comboBox);
        painter.setPen(comboBox->palette().color(QPalette::Text));
        painter.drawComplexControl(QStyle::CC_ComboBox, option);
        painter.drawControl(QStyle::CE_ComboBoxLabel, option);
        return true;
    });
}

namespace {

// The tooltip of an elided caption: set while the text is cut, cleared after; a tooltip of the owner is never replaced
void updateElideToolTip(QWidget* widget, const QString& text, bool elided)
{
    const QString own = widget->property("w_elideToolTip").toString();
    if(elided) {
        if(widget->toolTip().isEmpty() || widget->toolTip() == own) {
            if(widget->toolTip() != text) {
                widget->setToolTip(text);
            }
            widget->setProperty("w_elideToolTip", text);
        }
    } else if(!own.isEmpty() && widget->toolTip() == own) {
        widget->setToolTip(QString());
        widget->setProperty("w_elideToolTip", QVariant());
    }
}

}

void WidgetsElideCaption(QLabel* label)
{
    Q_ASSERT(label != nullptr);
    if(label->property("w_elideBound").toBool()) {
        return;
    }
    label->setProperty("w_elideBound", true);
    WidgetWrapper(label).AddEventFilter([label](QObject*, QEvent* e) {
        if(e->type() != QEvent::Paint || label->wordWrap() || label->text().isEmpty() || label->textFormat() == Qt::RichText
           || (label->textFormat() == Qt::AutoText && Qt::mightBeRichText(label->text()))) {
            return false;
        }
        const qint32 margin = label->margin();
        const QRect rect = label->contentsRect().adjusted(margin, margin, -margin, -margin);
        const QString text = label->text();
        const QFontMetrics metrics = label->fontMetrics();
        const bool elided = metrics.horizontalAdvance(text) > rect.width();
        updateElideToolTip(label, text, elided);
        if(!elided) {
            return false; // fits: the usual paint
        }
        QPainter painter(label);
        label->style()->drawItemText(&painter, rect, QStyle::visualAlignment(label->layoutDirection(), label->alignment()), label->palette(),
                                     label->isEnabled(), metrics.elidedText(text, Qt::ElideRight, rect.width()), label->foregroundRole());
        return true;
    });
}

void WidgetsElideCaption(QAbstractButton* button)
{
    Q_ASSERT(button != nullptr);
    auto* checkBox = qobject_cast<QCheckBox*>(button);
    auto* radioButton = qobject_cast<QRadioButton*>(button);
    if((checkBox == nullptr && radioButton == nullptr) || button->property("w_elideBound").toBool()) {
        return;
    }
    button->setProperty("w_elideBound", true);
    WidgetWrapper(button).AddEventFilter([button, checkBox](QObject*, QEvent* e) {
        if(e->type() != QEvent::Paint || button->text().isEmpty()) {
            return false;
        }
        // The option of QCheckBox / QRadioButton::initStyleOption (protected)
        QStyleOptionButton option;
        option.initFrom(button);
        option.text = button->text();
        option.icon = button->icon();
        option.iconSize = button->iconSize();
        if(button->isDown()) {
            option.state |= QStyle::State_Sunken;
        }
        if(checkBox != nullptr && checkBox->isTristate() && checkBox->checkState() == Qt::PartiallyChecked) {
            option.state |= QStyle::State_NoChange;
        } else {
            option.state |= button->isChecked() ? QStyle::State_On : QStyle::State_Off;
        }
        const auto element = checkBox != nullptr ? QStyle::SE_CheckBoxContents : QStyle::SE_RadioButtonContents;
        QRect textRect = button->style()->subElementRect(element, &option, button);
        if(!option.icon.isNull()) {
            textRect.setLeft(textRect.left() + option.iconSize.width() + 4);
        }
        const bool elided = option.fontMetrics.horizontalAdvance(option.text) > textRect.width();
        updateElideToolTip(button, option.text, elided);
        if(!elided || textRect.width() <= 0) {
            return false; // fits: the usual paint
        }
        option.text = option.fontMetrics.elidedText(option.text, Qt::ElideRight, textRect.width());
        QStylePainter painter(button);
        painter.drawControl(checkBox != nullptr ? QStyle::CE_CheckBox : QStyle::CE_RadioButton, option);
        return true;
    });
}

// ---------------- WidgetsFieldTileLayout ----------------

WidgetsFieldTileLayout::WidgetsFieldTileLayout(WidgetsFieldTileBase* tile)
    : QVBoxLayout(tile)
    , m_tile(tile)
{
    setContentsMargins(0, 0, 0, 0);
}

void WidgetsFieldTileLayout::setGeometry(const QRect& rect)
{
    if(!m_tile->filledGeometry()) {
        QVBoxLayout::setGeometry(rect);
        return;
    }
    QLayout::setGeometry(rect); // the rect only: the items are placed by the tile rectangles
    m_tile->layoutFilled(rect);
}

QSize WidgetsFieldTileLayout::sizeHint() const
{
    return m_tile->filledGeometry() ? m_tile->filledSizeHint() : QVBoxLayout::sizeHint();
}

QSize WidgetsFieldTileLayout::minimumSize() const
{
    return m_tile->filledGeometry() ? m_tile->filledMinimumSize() : QVBoxLayout::minimumSize();
}

QSize WidgetsFieldTileLayout::maximumSize() const
{
    if(!m_tile->filledGeometry()) {
        return QVBoxLayout::maximumSize();
    }
    if(m_tile->resolvedPresentation() == WidgetsFieldTileBase::Presentation::Multiline) {
        return QSize(QLAYOUTSIZE_MAX, QLAYOUTSIZE_MAX);
    }
    return QSize(QLAYOUTSIZE_MAX, m_tile->filledHeight());
}

bool WidgetsFieldTileLayout::hasHeightForWidth() const
{
    return m_tile->filledGeometry() ? false : QVBoxLayout::hasHeightForWidth();
}

int WidgetsFieldTileLayout::heightForWidth(int width) const
{
    return m_tile->filledGeometry() ? -1 : QVBoxLayout::heightForWidth(width);
}

int WidgetsFieldTileLayout::minimumHeightForWidth(int width) const
{
    return m_tile->filledGeometry() ? -1 : QVBoxLayout::minimumHeightForWidth(width);
}

Qt::Orientations WidgetsFieldTileLayout::expandingDirections() const
{
    if(!m_tile->filledGeometry()) {
        return QVBoxLayout::expandingDirections();
    }
    if(m_tile->resolvedPresentation() == WidgetsFieldTileBase::Presentation::Multiline) {
        return Qt::Horizontal | Qt::Vertical;
    }
    return Qt::Horizontal;
}

// ---------------- WidgetsFieldTileBase ----------------

WidgetsFieldTileBase::WidgetsFieldTileBase(QWidget* parent)
    : Super(parent)
{
    setAttribute(Qt::WA_Hover); // the hover fill (enter / leave)
}

WidgetsFieldTileBase::~WidgetsFieldTileBase()
{
    if(m_popup != nullptr) {
        m_popup->removeEventFilter(this);
    }
}

QVBoxLayout* WidgetsFieldTileBase::adoptUiLayout(QLabel* caption, QWidget* editor, QWidget* stateSource)
{
    Q_ASSERT(m_layout == nullptr && caption != nullptr && editor != nullptr);
    m_caption = caption;
    m_editor = editor;
    m_stateSource = stateSource != nullptr ? stateSource : editor;

    // The .ui root: its items (the caption row and the value row, or the caption and the editor) move into the tile layout; the
    // sub-layouts keep their objects (ui->horizontalLayout... stay valid), the root is deleted.
    struct Item
    {
        QLayoutItem* LayoutItem;
        qint32 Stretch;
    };
    QVector<Item> items;
    Qt::Orientation orientation = Qt::Vertical;
    if(auto* uiLayout = qobject_cast<QBoxLayout*>(layout())) {
        m_uiSpacing = uiLayout->spacing();
        if(uiLayout->direction() == QBoxLayout::LeftToRight || uiLayout->direction() == QBoxLayout::RightToLeft) {
            orientation = Qt::Horizontal;
        }
        while(uiLayout->count() > 0) {
            const qint32 stretch = uiLayout->stretch(0);
            items.append({ uiLayout->takeAt(0), stretch });
        }
        delete uiLayout;
    } else {
        Q_ASSERT(layout() == nullptr);
    }
    m_layout = new WidgetsFieldTileLayout(this);
    m_layout->setSpacing(m_uiSpacing);
    if(orientation == Qt::Horizontal) {
        m_layout->setDirection(QBoxLayout::LeftToRight);
    }
    if(items.isEmpty()) {
        m_layout->addWidget(caption);
        m_layout->addWidget(editor);
    }
    for(const auto& item : items) {
        if(QLayout* sub = item.LayoutItem->layout()) {
            m_layout->addLayout(sub, item.Stretch);
        } else {
            m_layout->addItem(item.LayoutItem); // a widget (its alignment kept) or a spacer
            m_layout->setStretch(m_layout->count() - 1, item.Stretch);
        }
    }

    watchEditor(editor);
    watchEditor(m_stateSource);
    for(auto* inner : editor->findChildren<QLineEdit*>()) {
        watchEditor(inner); // the inner editor of a spin box / an editable combo box / a date edit takes the focus
        connect(inner, &QLineEdit::textChanged, this, [this]{ refreshState(); }); // Empty: the floating caption
    }
    // The value of the state source, also when the program sets it (a spin box updates its line edit with the signals blocked: the
    // Sigma tiles kept the empty-state caption over 2.00, R5-02)
    if(m_stateSource != nullptr) {
        const QMetaProperty user = m_stateSource->metaObject()->userProperty();
        const qint32 slot = metaObject()->indexOfSlot("onEditorValueChanged()");
        if(user.isValid() && user.hasNotifySignal() && slot >= 0) {
            connect(m_stateSource, user.notifySignal(), this, metaObject()->method(slot));
        }
    }
    if(auto* comboBox = qobject_cast<QComboBox*>(editor)) {
        connect(comboBox, &QComboBox::currentTextChanged, this, [this]{ refreshState(); });
    }
    caption->installEventFilter(this); // shown / hidden: Labelled <-> Compact
    WidgetsElideCaption(caption); // one line, elided with the tooltip (spec A 2.2.3, 2.2.7)
    if(auto* comboBox = qobject_cast<QComboBox*>(editor)) {
        m_popup = comboBox->view()->window(); // the list container (created here, as by ConnectFocus of the layouts)
        m_popup->installEventFilter(this);
        WidgetsComboBoxElideText(comboBox);
    }
    refreshState();
    return m_layout;
}

void WidgetsFieldTileBase::onEditorValueChanged()
{
    refreshState();
}

void WidgetsFieldTileBase::watchEditor(QWidget* widget)
{
    if(widget != nullptr) {
        widget->installEventFilter(this); // installed once: a second install only moves the filter to the front
    }
}

void WidgetsFieldTileBase::setSwitchButton(QAbstractButton* button)
{
    if(m_switch == button) {
        return;
    }
    m_switch = button;
    if(button != nullptr) {
        button->installEventFilter(this); // shown / hidden
    }
    refreshVariant(true);
}

Qt::Orientation WidgetsFieldTileBase::tileOrientation() const
{
    if(m_layout == nullptr) {
        return Qt::Vertical;
    }
    return m_layout->direction() == QBoxLayout::LeftToRight || m_layout->direction() == QBoxLayout::RightToLeft ? Qt::Horizontal : Qt::Vertical;
}

void WidgetsFieldTileBase::setTileOrientation(Qt::Orientation orientation)
{
    if(m_layout != nullptr && tileOrientation() != orientation) {
        m_layout->setDirection(orientation == Qt::Vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    }
}

void WidgetsFieldTileBase::setVariant(Variant variant)
{
    if(m_variant != variant) {
        m_variant = variant;
        refreshVariant(true);
    }
}

void WidgetsFieldTileBase::setPresentation(Presentation presentation)
{
    if(m_presentation != presentation) {
        m_presentation = presentation;
        refreshVariant(true);
    }
}

void WidgetsFieldTileBase::setSuffix(const QString& suffix)
{
    if(m_suffix != suffix) {
        m_suffix = suffix;
        if(m_layout != nullptr) {
            m_layout->invalidate();
        }
        update();
    }
}

void WidgetsFieldTileBase::setClearable(bool clearable)
{
    if(m_clearable != clearable) {
        m_clearable = clearable;
        if(m_layout != nullptr) {
            m_layout->invalidate();
        }
        update();
    }
}

void WidgetsFieldTileBase::setPrependWidget(QWidget* widget)
{
    Q_ASSERT(m_prepend == nullptr && widget != nullptr);
    m_prepend = widget;
    if(QWidget* owner = widget->parentWidget()) {
        m_prependHome = boxLayoutOf(owner->layout(), widget, &m_prependHomeIndex);
    }
    widget->installEventFilter(this); // shown / hidden (locked, read-only): the indent of the icon follows
    movePrepend(m_resolvedVariant == Variant::Filled);
}

void WidgetsFieldTileBase::addAppendWidget(QWidget* widget)
{
    Q_ASSERT(widget != nullptr);
    QLayoutItem* value = valueItem();
    if(auto* row = value != nullptr ? qobject_cast<QBoxLayout*>(value->layout()) : nullptr) {
        row->addWidget(widget);
    } else if(m_layout != nullptr) {
        m_layout->addWidget(widget);
    }
}

bool WidgetsFieldTileBase::isComboBox() const
{
    return qobject_cast<QComboBox*>(m_editor.data()) != nullptr;
}

bool WidgetsFieldTileBase::isMultilineEditor() const
{
    return qobject_cast<QTextEdit*>(m_editor.data()) != nullptr || qobject_cast<QPlainTextEdit*>(m_editor.data()) != nullptr;
}

bool WidgetsFieldTileBase::isLocked() const
{
    const QWidget* source = m_stateSource != nullptr ? m_stateSource.data() : m_editor.data();
    if(source == nullptr) {
        return false;
    }
    const QVariant readOnly = source->property("readOnly"); // QLineEdit, QAbstractSpinBox, QTextEdit; a combo box has none
    return source->property("ForceDisabled").toBool() || (readOnly.isValid() && readOnly.toBool());
}

bool WidgetsFieldTileBase::inDrawer() const
{
    for(const QWidget* parent = parentWidget(); parent != nullptr; parent = parent->parentWidget()) {
        if(parent->inherits("WidgetsDrawerForm") || parent->property("a_drawer").toBool()) {
            return true;
        }
        if(parent->isWindow()) {
            break;
        }
    }
    return false;
}

WidgetsFieldTileBase::Presentation WidgetsFieldTileBase::resolvedPresentation() const
{
    if(m_presentation != Presentation::Auto) {
        return m_presentation;
    }
    if(isMultilineEditor()) {
        return Presentation::Multiline;
    }
    if(m_switch != nullptr) {
        return Presentation::SwitchRow;
    }
    if(m_caption == nullptr || m_caption->isHidden() || m_caption->text().isEmpty()) {
        return Presentation::Compact;
    }
    return Presentation::Labelled;
}

WidgetsFieldTileBase::TileStates WidgetsFieldTileBase::tileState() const
{
    TileStates result;
    const QWidget* source = m_stateSource != nullptr ? m_stateSource.data() : m_editor.data();
    if(source != nullptr) {
        if(isLocked()) {
            result |= Locked;
        }
        if(!source->isEnabled()) {
            result |= Disabled;
        }
        if(source->property(WidgetProperties::Highlighted).toInt() == static_cast<qint32>(HighLightEnum::Critical)) {
            result |= Error;
        }
        if(auto* lineEdit = qobject_cast<const QLineEdit*>(source)) {
            const QString text = lineEdit->text();
            if(!m_focus && lineEdit->fontMetrics().horizontalAdvance(text) > lineEdit->width() - 4) {
                result |= Elided;
            }
            if(text.isEmpty() && lineEdit->placeholderText().isEmpty()) {
                result |= Empty;
            }
        } else if(auto* comboBox = qobject_cast<const QComboBox*>(source)) {
            if(comboBox->currentText().isEmpty()) {
                result |= Empty;
            }
        } else if(auto* spinBox = qobject_cast<const QAbstractSpinBox*>(source)) {
            // Value based (R5-02 / R5-09): an optional custom-display spin box without a value (it shows "-") is empty; a number is
            // never empty, whatever the inner line edit holds while the value is set
            bool empty = spinBox->text().trimmed().isEmpty();
            if(auto* customDouble = qobject_cast<const WidgetsDoubleSpinBoxWithCustomDisplay*>(source)) {
                empty = !customDouble->IsValid() || customDouble->property("a_blank").toBool(); // a_blank: shown empty by its owner
            } else if(auto* customInt = qobject_cast<const WidgetsSpinBoxWithCustomDisplay*>(source)) {
                empty = !customInt->IsValid();
            }
            if(empty) {
                result |= Empty;
            }
        } else if(auto* textEdit = qobject_cast<const QTextEdit*>(source)) {
            if(textEdit->document()->isEmpty() && textEdit->placeholderText().isEmpty()) {
                result |= Empty;
            }
        } else if(auto* plainTextEdit = qobject_cast<const QPlainTextEdit*>(source)) {
            if(plainTextEdit->document()->isEmpty() && plainTextEdit->placeholderText().isEmpty()) {
                result |= Empty;
            }
        }
    }
    if(!isEnabled()) {
        result |= Disabled;
    }
    if(m_focus && !(result & Disabled)) {
        result |= Focus;
    }
    if(m_hover && !(result & Disabled)) {
        result |= Hover;
    }
    return result;
}

bool WidgetsFieldTileBase::filledGeometry() const
{
    return m_layout != nullptr && m_resolvedVariant == Variant::Filled;
}

bool WidgetsFieldTileBase::prependOnTile() const
{
    return m_prepend != nullptr && m_prepend->parentWidget() == this && m_prepend->isVisibleTo(this);
}

bool WidgetsFieldTileBase::hasArrow() const
{
    // Locked: no arrow (spec A Q4: hidden everywhere, the menu does not open)
    return isComboBox() && !isLocked();
}

qint32 WidgetsFieldTileBase::appendWidth(const WidgetsTileMetrics& metrics) const
{
    qint32 result = 0;
    auto add = [&result, &metrics](qint32 width) {
        result += (result > 0 ? metrics.AppendSpacing : 0) + width;
    };
    if(hasArrow()) {
        add(metrics.IconSize);
    }
    if(m_clearable && !isLocked()) {
        add(metrics.IconSize);
    }
    if(showsSuffix()) {
        add(QFontMetrics(m_editor != nullptr ? m_editor->font() : font()).horizontalAdvance(m_suffix));
    }
    return result;
}

qint32 WidgetsFieldTileBase::editorTextInset() const
{
    // The text of every editor type starts at the caption x (R3-30): the editor is moved left by its own text inset
    if(auto* textEdit = qobject_cast<QTextEdit*>(m_editor.data())) {
        return qRound(textEdit->document()->documentMargin());
    }
    if(auto* plainTextEdit = qobject_cast<QPlainTextEdit*>(m_editor.data())) {
        return qRound(plainTextEdit->document()->documentMargin());
    }
    if(auto* comboBox = qobject_cast<QComboBox*>(m_editor.data())) {
        // A non-editable combo box draws its label at the edit field (no padding: the tile style sheet); an editable one has the
        // inner line edit there
        return comboBox->isEditable() ? 2 : 0;
    }
    return 2; // QLineEdit draws its text 2px inside (QLineEditPrivate::horizontalMargin): a line edit, the inner one of a spin box / a date
}

void WidgetsFieldTileBase::alignEditorTextLine(bool labelled)
{
    // The value line of a labelled tile as the QML tile (StringField / MeasurementField TextInput): QML puts a text line taller than
    // the value line with its bottom on the value line bottom (QQuickTextInputPrivate::updateVerticalScroll keeps the cursor line in
    // view), a shorter one centered; QLineEdit centers it on its rect (QLineEdit::paintEvent) - the 22px Titillium line in the 20px
    // editor sat 2px lower than QML. The text margins move the line inside the editor: the editor keeps its value line geometry, its
    // clip keeps the caret clear of the caption (R3-12). The line edit of a QLineEdit editor and the inner one of a spin box / a date
    // edit (the whole value line: no buttons, no padding in a tile); a combo box draws its label as QML (centered). Not labelled
    // (compact, the floating caption, not a tile): no margins.
    QList<QLineEdit*> edits;
    if(auto* lineEdit = qobject_cast<QLineEdit*>(m_editor.data())) {
        edits.append(lineEdit);
    } else if(qobject_cast<QAbstractSpinBox*>(m_editor.data()) != nullptr) {
        edits = m_editor->findChildren<QLineEdit*>(QString(), Qt::FindDirectChildrenOnly);
    }
    const auto metrics = tileMetrics(this);
    for(QLineEdit* edit : qAsConst(edits)) {
        QMargins margins = edit->textMargins();
        margins.setTop(0);
        margins.setBottom(0);
        if(labelled) {
            edit->ensurePolished(); // the style sheet font
            const qint32 line = edit->fontMetrics().height();
            const qint32 top = line > metrics.ValueLine ? metrics.ValueLine - line : (metrics.ValueLine - line) / 2;
            margins.setTop(top);
            margins.setBottom(metrics.ValueLine - line - top);
        }
        if(edit->textMargins() != margins) {
            edit->setTextMargins(margins);
        }
    }
}

QLayoutItem* WidgetsFieldTileBase::captionItem() const
{
    if(m_layout == nullptr || m_caption == nullptr) {
        return nullptr;
    }
    for(qint32 i = 0; i < m_layout->count(); ++i) {
        QLayoutItem* item = m_layout->itemAt(i);
        if(item->widget() == m_caption || layoutContains(item->layout(), m_caption)) {
            return item;
        }
    }
    return nullptr;
}

QLayoutItem* WidgetsFieldTileBase::valueItem() const
{
    if(m_layout == nullptr || m_editor == nullptr) {
        return nullptr;
    }
    for(qint32 i = 0; i < m_layout->count(); ++i) {
        QLayoutItem* item = m_layout->itemAt(i);
        if(item->widget() == m_editor || layoutContains(item->layout(), m_editor)) {
            return item;
        }
    }
    return nullptr;
}

qint32 WidgetsFieldTileBase::filledHeight() const
{
    return filledBoxHeight() + errorLineHeight();
}

QFont WidgetsFieldTileBase::errorFont() const
{
    QFont result = font();
    result.setPixelSize(ErrorFontSize);
    return result;
}

qint32 WidgetsFieldTileBase::errorLineHeight() const
{
    // The switch row centers its compact box on the switch: no line under it (its switch caption carries the row)
    if(m_errorMessage.isEmpty() || m_resolvedVariant != Variant::Filled || resolvedPresentation() == Presentation::SwitchRow) {
        return 0;
    }
    return ErrorMessageGap + QFontMetrics(errorFont()).height();
}

void WidgetsFieldTileBase::refreshErrorMessage()
{
    // The errors component (TopNotifierFrameErrorsFocusComponent) sets Highlighted = Critical and the messages as the tool tip
    // ("<li>..</li>") of the same widget: the tile shows them under the box, joined in one line
    QString message;
    const QWidget* source = m_stateSource != nullptr ? m_stateSource.data() : m_editor.data();
    if(source != nullptr && (tileState() & Error)) {
        QString tip = source->toolTip();
        if(!tip.isEmpty() && tip == source->property("w_elideToolTip").toString()) {
            tip.clear(); // the full value of an elided combo box (updateElideToolTip), not a message
        }
        if(tip.isEmpty() && m_editor != nullptr) {
            tip = m_editor->toolTip();
        }
        if(tip.isEmpty()) {
            tip = toolTip();
        }
        if(Qt::mightBeRichText(tip)) {
            tip = QTextDocumentFragment::fromHtml(tip).toPlainText();
        }
        QStringList lines;
        for(const QString& line : tip.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            const QString trimmed = line.trimmed();
            if(!trimmed.isEmpty()) {
                lines.append(trimmed);
            }
        }
        message = lines.join(QStringLiteral("; "));
    }
    if(message == m_errorMessage) {
        return;
    }
    const bool lineChanged = message.isEmpty() != m_errorMessage.isEmpty();
    m_errorMessage = message;
    if(lineChanged && m_layout != nullptr && m_resolvedVariant == Variant::Filled) {
        m_layout->invalidate(); // the tile grows / shrinks by the message line
        updateGeometry();
    }
    update();
}

qint32 WidgetsFieldTileBase::filledBoxHeight() const
{
    const auto metrics = tileMetrics(this);
    switch(resolvedPresentation()) {
    case Presentation::Compact: return metrics.CompactHeight;
    case Presentation::SwitchRow: return metrics.SwitchControl;
    case Presentation::Multiline: {
        // Cloud textarea: the raised caption, the text from 24px, 6px under it; three lines by default (two at least), scrolled after
        const qint32 line = (m_editor != nullptr ? m_editor->fontMetrics() : fontMetrics()).lineSpacing();
        return metrics.MultilineTextTop + 3 * line + 6;
    }
    default: break;
    }
    return metrics.Height;
}

QSize WidgetsFieldTileBase::filledSizeHint() const
{
    const auto metrics = tileMetrics(this);
    const auto presentation = resolvedPresentation();
    QLayoutItem* caption = captionItem();
    QLayoutItem* value = valueItem();
    const qint32 captionWidth = caption != nullptr && caption != value ? caption->sizeHint().width() : 0;
    const qint32 valueWidth = value != nullptr ? value->sizeHint().width() : 0;
    const qint32 append = appendWidth(metrics);
    if(presentation == Presentation::SwitchRow) {
        const qint32 box = 2 * metrics.TextLeft + valueWidth + (append > 0 ? append + metrics.AppendSpacing : 0);
        return QSize(qMax(2 * metrics.MinCompactWidth + 8, captionWidth + box + 8), filledHeight());
    }
    qint32 content = valueWidth;
    if(presentation != Presentation::Compact) {
        content = qMax(content, captionWidth);
    }
    const qint32 width = (prependOnTile() ? metrics.PrependTextLeft : metrics.TextLeft) + content + (append > 0 ? append + metrics.AppendSpacing : 0)
                         + metrics.TextLeft;
    return QSize(qMax(metrics.PreferredWidth, width), filledHeight());
}

QSize WidgetsFieldTileBase::filledMinimumSize() const
{
    const auto metrics = tileMetrics(this);
    switch(resolvedPresentation()) {
    case Presentation::Compact: return QSize(metrics.MinCompactWidth, metrics.CompactHeight + errorLineHeight());
    case Presentation::SwitchRow: return QSize(2 * metrics.MinCompactWidth, metrics.SwitchControl);
    case Presentation::Multiline: {
        const qint32 line = (m_editor != nullptr ? m_editor->fontMetrics() : fontMetrics()).lineSpacing();
        return QSize(metrics.MinLabelledWidth, metrics.MultilineTextTop + 2 * line + 6 + errorLineHeight());
    }
    default: break;
    }
    return QSize(metrics.MinLabelledWidth, metrics.Height + errorLineHeight());
}

WidgetsFieldTileBase::Geometry WidgetsFieldTileBase::tileGeometry(const QRect& area) const
{
    Geometry result;
    if(!filledGeometry() || area.isEmpty()) {
        return result;
    }
    const auto metrics = tileMetrics(this);
    auto presentation = resolvedPresentation();
    // The error message line lies under the box (spec A 2.2.5): the box is the area without it, a one-line box keeps its height
    // while the layout has not grown the tile yet
    QRect box = area;
    const qint32 errorLine = errorLineHeight();
    if(errorLine > 0) {
        const qint32 boxHeight = presentation == Presentation::Multiline ? area.height() - errorLine : qMin(area.height(), filledBoxHeight());
        box.setHeight(qMax(1, boxHeight));
    }
    QRect switchCaption;
    if(presentation == Presentation::SwitchRow) {
        // [switch + caption] floor(W * 0.48) | [compact tile] floor(W * 0.48) at the right edge; the tile keeps its 64px first,
        // the caption shrinks (spec A 2.3). The compact tile is centered on the switch (Cloud align-start put it 5px higher); inside
        // it the value and the append items (the unit suffix) as in a Compact tile.
        const qint32 column = qFloor(box.width() * metrics.SwitchFieldSplit);
        const qint32 tileWidth = qMin(box.width(), qMax(metrics.MinCompactWidth, column));
        const qint32 captionWidth = qMax(0, qMin(column, box.width() - tileWidth - metrics.AppendSpacing));
        QLayoutItem* caption = captionItem();
        // The switch row: at least the control box high, from the row top (the drawer margin under a switch is the QSS margin of
        // the switch: its contents stay the 40px control box)
        const qint32 captionHeight = qMax(metrics.SwitchControl, caption != nullptr ? caption->sizeHint().height() : 0);
        switchCaption = QRect(box.left(), box.top() + (box.height() - metrics.SwitchControl) / 2, captionWidth, captionHeight);
        const QRect compact(box.left() + box.width() - tileWidth, box.top() + (box.height() - metrics.CompactHeight) / 2, tileWidth, metrics.CompactHeight);
        presentation = Presentation::Compact;
        result = tileGeometry(compact, presentation);
        result.Caption = switchCaption;
        return result;
    }
    return tileGeometry(box, presentation);
}

WidgetsFieldTileBase::Geometry WidgetsFieldTileBase::tileGeometry(const QRect& box, Presentation presentation) const
{
    Geometry result;
    result.Box = box;
    const auto metrics = tileMetrics(this);
    const qint32 boxRight = box.left() + box.width(); // exclusive

    const qint32 textLeft = box.left() + (prependOnTile() ? metrics.PrependTextLeft : metrics.TextLeft);
    const qint32 textRight = boxRight - metrics.TextLeft;
    const qint32 append = appendWidth(metrics);
    const qint32 valueRight = textRight - (append > 0 ? append + metrics.AppendSpacing : 0);
    const qint32 textWidth = qMax(0, valueRight - textLeft);
    // Multi-line: the append items at the top, on the caption line (spec A 2.2.3)
    const qint32 centerY = presentation == Presentation::Multiline ? box.top() + metrics.CaptionTop + metrics.ValueLine / 2 : box.top() + box.height() / 2;

    if(append > 0) {
        result.Append = QRect(textRight - append, box.top(), append, box.height());
        qint32 x = textRight;
        if(hasArrow()) {
            result.Arrow = QRect(x - metrics.IconSize, centerY - metrics.IconSize / 2, metrics.IconSize, metrics.IconSize);
            x -= metrics.IconSize + metrics.AppendSpacing;
        }
        if(m_clearable && !isLocked()) {
            result.Clear = QRect(x - metrics.IconSize, centerY - metrics.IconSize / 2, metrics.IconSize, metrics.IconSize);
            x -= metrics.IconSize + metrics.AppendSpacing;
        }
        if(showsSuffix()) {
            const qint32 width = QFontMetrics(m_editor != nullptr ? m_editor->font() : font()).horizontalAdvance(m_suffix);
            const qint32 top = presentation == Presentation::Labelled ? box.top() + metrics.ValueTop : centerY - metrics.ValueLine / 2;
            result.Suffix = QRect(x - width, top, width, metrics.ValueLine);
        }
    }

    if(prependOnTile()) {
        const QSize size = QSize(metrics.IconSize, metrics.IconSize).expandedTo(m_prepend->minimumSize()).boundedTo(m_prepend->maximumSize());
        result.Prepend = QRect(QPoint(box.left() + metrics.PrependCenterX - size.width() / 2, box.top() + (box.height() - size.height()) / 2), size);
    }

    const qint32 captionLine = m_caption != nullptr ? qMin(m_caption->sizeHint().height(), m_caption->maximumHeight()) : 0;
    // Cloud: an empty field without the focus shows its caption as the placeholder - 14px, vertically centered, at the value x
    // (vuetify-global.scss:396-404; R3-10 / UT4-11 / DR4-03); the caption style follows a_tileCaption="floating" (updateCaptionStyle)
    if(presentation == Presentation::Labelled && m_caption != nullptr && m_caption->property("a_tileCaption").toString() == QStringLiteral("floating")) {
        result.Caption = QRect(textLeft, box.top() + (box.height() - captionLine) / 2, textWidth, captionLine);
        // The editor has no height under the placeholder caption: an empty-text marker ("-" of an optional spin box, R5-09) is not
        // drawn under it. A click on the tile focuses the editor, the caption rises and the value line comes back.
        result.Value = QRect(textLeft, box.top() + metrics.ValueTop + metrics.ValueLine / 2, textWidth, 0);
        return result;
    }
    switch(presentation) {
    case Presentation::Compact:
        result.Caption = QRect(textLeft, box.top(), 0, 0);
        result.Value = QRect(textLeft, box.top() + (box.height() - metrics.CompactValueLine) / 2, textWidth, metrics.CompactValueLine);
        break;
    case Presentation::Multiline:
        result.Caption = QRect(textLeft, box.top() + metrics.CaptionTop + 2, textWidth, captionLine);
        result.Value = QRect(textLeft, box.top() + metrics.MultilineTextTop, textWidth, qMax(0, box.height() - metrics.MultilineTextTop - 6));
        break;
    default:
        result.Caption = QRect(textLeft, box.top() + metrics.CaptionTop, textWidth, captionLine);
        result.Value = QRect(textLeft, box.top() + metrics.ValueTop, textWidth, metrics.ValueLine);
        break;
    }
    return result;
}

void WidgetsFieldTileBase::layoutFilled(const QRect& box)
{
    const auto presentation = resolvedPresentation();
    const Geometry rects = tileGeometry(box);
    QLayoutItem* caption = captionItem();
    QLayoutItem* value = valueItem();
    if(caption != nullptr && caption != value) {
        caption->setGeometry(rects.Caption);
    }
    if(value != nullptr) {
        QRect valueGeometry = rects.Value;
        const qint32 inset = editorTextInset();
        if(presentation == Presentation::Multiline) {
            valueGeometry.adjust(-inset, -inset, inset, inset);
        } else {
            valueGeometry.adjust(-inset, 0, 0, 0);
        }
        value->setGeometry(valueGeometry);
        alignEditorTextLine(presentation == Presentation::Labelled && rects.Value.height() == tileMetrics(this).ValueLine);
    }
    if(prependOnTile() && m_prepend->geometry() != rects.Prepend) {
        m_prepend->setGeometry(rects.Prepend);
    }
}

QRect WidgetsFieldTileBase::boxRect() const { return tileGeometry(contentsRect()).Box; }
QRect WidgetsFieldTileBase::captionRect() const { return tileGeometry(contentsRect()).Caption; }
QRect WidgetsFieldTileBase::valueRect() const { return tileGeometry(contentsRect()).Value; }
QRect WidgetsFieldTileBase::prependRect() const { return tileGeometry(contentsRect()).Prepend; }
QRect WidgetsFieldTileBase::appendRect() const { return tileGeometry(contentsRect()).Append; }

WidgetsFieldTileBase::Variant WidgetsFieldTileBase::computeVariant() const
{
    if(m_variant != Variant::Auto) {
        return m_variant;
    }
    for(const QWidget* parent = parentWidget(); parent != nullptr; parent = parent->parentWidget()) {
        if(qobject_cast<const QAbstractItemView*>(parent) != nullptr) {
            return Variant::Cell; // a table cell editor keeps the cell look, also inside a filled form
        }
        if(parent->property("a_filledForm").toBool()) {
            // A checkable layout is a tile only as the drawer switch row; elsewhere it keeps the underlined look (the switch and the
            // caption above the value, as before)
            return m_switch != nullptr && !inDrawer() ? Variant::Underlined : Variant::Filled;
        }
        if(parent->isWindow()) {
            break;
        }
    }
    return Variant::Underlined;
}

void WidgetsFieldTileBase::refreshVariant(bool force)
{
    if(m_layout == nullptr) {
        return; // before adoptUiLayout (the constructor of the owner)
    }
    const Variant variant = computeVariant();
    if(variant == m_resolvedVariant && !force) {
        return;
    }
    m_resolvedVariant = variant;
    applyVariant();
}

void WidgetsFieldTileBase::applyVariant()
{
    const bool filled = m_resolvedVariant == Variant::Filled;
    const auto presentation = resolvedPresentation();
    // No QSS paints the tile (web.qss has no box, padding or margin rules for the field layouts since phase 3): the box is
    // painted here, the rows of a drawer are placed by its layout.
    // Transitional (until the tile paints its caption): the caption takes the filled caption rules of web.qss (11px, the colors;
    // the disabled color keyed on the tile a_disabled), which match its ancestors. A tile that becomes Filled or stops being Filled
    // after its caption was polished (a container marked a_filledForm late: WidgetsFilledForm::Set sends no repolish) repolishes
    // the caption alone, once per change - never a subtree. A reparented tile is repolished by Qt itself.
    updateCaptionStyle();
    applyEditorStyle(filled); // also the SwitchRow: the tile paints its compact box (with the suffix)
    movePrepend(filled);
    // The caption shrinks to the caption line / the switch column and elides (WidgetsElideCaption) instead of overflowing its row
    if(m_caption != nullptr) {
        if(filled && !m_captionMinSet && m_caption->minimumWidth() == 0) {
            m_caption->setMinimumWidth(1);
            m_captionMinSet = true;
        } else if(!filled && m_captionMinSet) {
            m_caption->setMinimumWidth(0);
            m_captionMinSet = false;
        }
    }

    // A one-line tile has its height: not stretched by a grid row
    const bool fixed = filled && presentation != Presentation::Multiline;
    if(fixed != m_policyFixed) {
        QSizePolicy policy = sizePolicy();
        if(fixed) {
            m_verticalPolicy = policy.verticalPolicy();
            policy.setVerticalPolicy(QSizePolicy::Fixed);
        } else {
            policy.setVerticalPolicy(m_verticalPolicy);
        }
        m_policyFixed = fixed;
        setSizePolicy(policy);
    }

    // SwitchRow: the caption 6px after the track (Cloud .v-selection-control; the empty switch has no text spacing of its own), as
    // the text of a plain switch. The Expanding spacer of the .ui caption row (40px hint) shrank with the caption when the 48%
    // column was narrower than the hints (QBoxLayout shares the deficit by hint - minimum: "Interpolate" got 50 of its 64px): it
    // has no width in a switch row, the caption takes the column and elides only when it really does not fit.
    QLayoutItem* caption = captionItem();
    if(auto* captionRow = caption != nullptr ? qobject_cast<QBoxLayout*>(caption->layout()) : nullptr) {
        const bool switchRow = filled && presentation == Presentation::SwitchRow;
        if(switchRow && m_captionRowSpacing < 0) {
            m_captionRowSpacing = captionRow->spacing();
            // 0: the empty switch already ends 6px after its track (QSS spacing of the drawer switches) - with 6 more the caption sat
            // 6px right of the plain switch texts (UT4-15: "Interpolate" at 1367, the others at 1361)
            captionRow->setSpacing(0);
            for(qint32 i = 0; i < captionRow->count(); ++i) {
                QSpacerItem* spacer = captionRow->itemAt(i)->spacerItem();
                if(spacer != nullptr && (spacer->expandingDirections() & Qt::Horizontal)) {
                    m_captionSpacers.append({ spacer, spacer->sizeHint() });
                    spacer->changeSize(0, spacer->sizeHint().height(), spacer->sizePolicy().horizontalPolicy(), spacer->sizePolicy().verticalPolicy());
                }
            }
            captionRow->invalidate();
        } else if(!switchRow && m_captionRowSpacing >= 0) {
            captionRow->setSpacing(m_captionRowSpacing);
            m_captionRowSpacing = -1;
            for(const auto& spacer : m_captionSpacers) {
                if(captionRow->indexOf(spacer.first) >= 0) { // QLayout::indexOf(QLayoutItem*) (Qt 5.12)
                    spacer.first->changeSize(spacer.second.width(), spacer.second.height(), spacer.first->sizePolicy().horizontalPolicy(),
                                             spacer.first->sizePolicy().verticalPolicy());
                }
            }
            m_captionSpacers.clear();
            captionRow->invalidate();
        }
    }

    m_layout->invalidate();
    updateGeometry();
    update();
    refreshState();
    emit tileChanged();
}

void WidgetsFieldTileBase::applyEditorStyle(bool tilePaintsBox)
{
    // The editor is the plain value while the tile paints the box, the arrow and the icons (spec A 2.2.4): web.qss keys one rule
    // on the property (*[a_tileEditor=true]: no border, fill, padding, margin or minimum height; QComboBox[a_tileEditor=true]
    // without its drop-down), it outranks the field rules and the transitional bare-editor rules in every state - no style sheet
    // of its own on the editor. A change after the editor was polished repolishes the editor and its own children once (the date
    // edit of a picker matches the filled form rules by its ancestors); an unchanged value touches nothing.
    if(m_editor != nullptr && m_editor->property("a_tileEditor").toBool() != tilePaintsBox) {
        if(m_editor->testAttribute(Qt::WA_WState_Polished)) {
            WidgetWrapper(m_editor.data()).ApplyStyleProperty("a_tileEditor", tilePaintsBox, true);
        } else {
            m_editor->setProperty("a_tileEditor", tilePaintsBox); // polished with it
        }
    }
    if(!tilePaintsBox) {
        alignEditorTextLine(false); // the editor of an underlined field / a cell centers its text again
    }
    if(auto* spinBox = qobject_cast<QAbstractSpinBox*>(m_editor.data())) {
        if(tilePaintsBox && !m_buttonsHidden) {
            m_buttonSymbols = static_cast<qint32>(spinBox->buttonSymbols());
            spinBox->setButtonSymbols(QAbstractSpinBox::NoButtons); // the value only: the whole spin box is the value line
            m_buttonsHidden = true;
        } else if(!tilePaintsBox && m_buttonsHidden) {
            spinBox->setButtonSymbols(static_cast<QAbstractSpinBox::ButtonSymbols>(m_buttonSymbols));
            m_buttonsHidden = false;
        }
    }
}

void WidgetsFieldTileBase::movePrepend(bool onTile)
{
    if(m_prepend == nullptr) {
        return;
    }
    QWidget* owner = m_prepend->parentWidget();
    if((owner == this) == onTile) {
        return;
    }
    // setParent hides the widget: its own visibility (locked, read-only) is kept
    const bool visible = owner != nullptr ? m_prepend->isVisibleTo(owner) : !m_prepend->isHidden();
    auto* button = qobject_cast<QAbstractButton*>(m_prepend.data());
    if(onTile) {
        if(m_prependHome != nullptr) {
            m_prependHome->removeWidget(m_prepend);
        }
        m_prepend->setParent(this);
        m_prepend->setVisible(visible);
        m_prepend->raise();
        if(button != nullptr) {
            // The tile paints the Cloud calendar glyph (paintEvent): the button only takes the click (its own grid icon differed from
            // the QML field, UT4-01)
            m_prependIconSize = button->iconSize();
            button->setIconSize(QSize(0, 0));
        }
    } else {
        QWidget* home = m_prependHome != nullptr ? m_prependHome->parentWidget() : nullptr;
        m_prepend->setParent(home);
        if(m_prependHome != nullptr) {
            m_prependHome->insertWidget(qBound(0, m_prependHomeIndex, m_prependHome->count()), m_prepend);
        }
        m_prepend->setVisible(visible);
        if(button != nullptr && m_prependIconSize.isValid()) {
            button->setIconSize(m_prependIconSize);
        }
    }
}

void WidgetsFieldTileBase::updateCaptionStyle()
{
    // The caption style is keyed on properties of the caption itself (web.qss QLabel#label[a_tileCaption=...]): a state change
    // repolishes the caption alone and never depends on the state of an ancestor at its polish time - the ancestor rules
    // (WidgetsLineEditLayout:disabled / [a_disabled=true] QLabel#label) left captions in the disabled grey (#9E9E9E light / #8E8E8E
    // dark) once the form was enabled (R2-05 / UT4-01). One caption color for both stacks: textSecondaryOpaque = Theme.qml
    // filledLabelColor = ThemeEngine.tile.captionColor.
    if(m_caption == nullptr) {
        return;
    }
    QString style;
    bool disabled = false;
    bool error = false;
    if(m_resolvedVariant == Variant::Filled) {
        const TileStates state = tileState();
        error = (state & Error) && resolvedPresentation() != Presentation::SwitchRow; // Cloud v-field--error: the label in the error color
        switch(resolvedPresentation()) {
        case Presentation::SwitchRow:
            style = QStringLiteral("switch"); // the switch label: 14px, the text color (as a plain drawer switch: not accented)
            disabled = m_switch != nullptr && !m_switch->isEnabled();
            break;
        case Presentation::Labelled:
            style = (state & Empty) && !(state & Focus) ? QStringLiteral("floating") : QStringLiteral("labelled");
            disabled = state & Disabled;
            break;
        default:
            style = QStringLiteral("labelled");
            disabled = state & Disabled;
            break;
        }
    }
    if(m_caption->property("a_tileCaption").toString() == style && m_caption->property("a_tileCaptionDisabled").toBool() == disabled
       && m_caption->property("a_tileCaptionError").toBool() == error) {
        return;
    }
    m_caption->setProperty("a_tileCaption", style);
    m_caption->setProperty("a_tileCaptionDisabled", disabled);
    m_caption->setProperty("a_tileCaptionError", error);
    if(m_caption->testAttribute(Qt::WA_WState_Polished)) {
        WidgetWrapper(m_caption.data()).UpdateStyle();
    }
    m_caption->updateGeometry();
}

void WidgetsFieldTileBase::refreshState()
{
    const TileStates state = tileState();
    // Vuetify readonly: the arrow cursor over a locked editor (a read-only QLineEdit sets it itself)
    auto* lineEdit = qobject_cast<QLineEdit*>(m_stateSource.data());
    if(lineEdit == nullptr && m_stateSource != nullptr) {
        lineEdit = m_stateSource->findChild<QLineEdit*>(); // a spin box, an editable combo box: their inner editor
    }
    if(lineEdit != nullptr && !lineEdit->isReadOnly()) {
        const Qt::CursorShape shape = (state & Locked) ? Qt::ArrowCursor : Qt::IBeamCursor;
        if(lineEdit->cursor().shape() != shape) {
            lineEdit->setCursor(shape);
        }
    }
    if(state == m_state) {
        return;
    }
    const TileStates changed = state ^ m_state;
    m_state = state;
    if(changed & Error) {
        refreshErrorMessage();
    }
    if(changed & (Disabled | Empty | Focus | Error)) {
        updateCaptionStyle(); // only the caption, only on a change of its state
    }
    if((changed & (Locked | Empty | Focus)) && m_layout != nullptr && m_resolvedVariant == Variant::Filled) {
        m_layout->invalidate(); // the arrow / clear button come and go, the caption floats or rises
    }
    update();
    emit tileChanged();
}

void WidgetsFieldTileBase::updateFocus(QEvent* event)
{
    // The popup of a combo box / the calendar menu takes the focus for a while: the field stays focused
    if(event->type() == QEvent::FocusOut && static_cast<QFocusEvent*>(event)->reason() == Qt::PopupFocusReason) {
        return;
    }
    const QWidget* focused = QApplication::focusWidget();
    const bool focus = m_editor != nullptr && focused != nullptr && (focused == m_editor || m_editor->isAncestorOf(focused));
    if(focus && !m_focus) {
        // Esc restores this value (R3-39)
        m_focusValueValid = false;
        auto* comboBox = qobject_cast<QComboBox*>(m_stateSource.data());
        if(comboBox != nullptr && !comboBox->isEditable()) {
            m_focusValue = comboBox->currentIndex();
            m_focusValueValid = true;
        } else if(m_stateSource != nullptr && !isMultilineEditor()) {
            const QMetaProperty user = m_stateSource->metaObject()->userProperty();
            if(user.isValid() && user.isWritable()) {
                m_focusValue = user.read(m_stateSource);
                m_focusValueValid = true;
            }
        }
    } else if(!focus && m_focus) {
        m_focusValueValid = false;
        // A long value shows its start, not the end where the caret was (the elided look of Cloud without the focus)
        auto* lineEdit = qobject_cast<QLineEdit*>(m_stateSource.data());
        if(lineEdit != nullptr && m_resolvedVariant == Variant::Filled) {
            lineEdit->setCursorPosition(0);
        }
    }
    m_focus = focus;
    refreshState();
}

bool WidgetsFieldTileBase::showsSuffix() const
{
    // Cloud (Vuetify suffix of an inactive field): no unit while the empty field shows its caption as the centered placeholder
    // (no value, no focus); it comes with a value or the focus
    return !m_suffix.isEmpty() && !(m_caption != nullptr && m_caption->property("a_tileCaption").toString() == QStringLiteral("floating"));
}

bool WidgetsFieldTileBase::canRestoreOnEscape() const
{
    if(!m_focusValueValid || m_stateSource == nullptr || isLocked()) {
        return false;
    }
    auto* comboBox = qobject_cast<QComboBox*>(m_stateSource.data());
    if(comboBox != nullptr && !comboBox->isEditable()) {
        return comboBox->currentIndex() != m_focusValue.toInt();
    }
    const QMetaProperty user = m_stateSource->metaObject()->userProperty();
    return user.isValid() && user.read(m_stateSource) != m_focusValue;
}

bool WidgetsFieldTileBase::filterKey(QObject*, QEvent* event)
{
    auto* keyEvent = static_cast<QKeyEvent*>(event);
    if(keyEvent->key() != Qt::Key_Escape || keyEvent->modifiers() != Qt::NoModifier || !m_focusValueValid || m_stateSource == nullptr || isLocked()) {
        return false;
    }
    auto* comboBox = qobject_cast<QComboBox*>(m_stateSource.data());
    if(comboBox != nullptr && !comboBox->isEditable()) {
        if(comboBox->currentIndex() == m_focusValue.toInt()) {
            return false; // nothing to restore: Esc goes on (a dialog closes)
        }
        comboBox->setCurrentIndex(m_focusValue.toInt());
        return true;
    }
    const QMetaProperty user = m_stateSource->metaObject()->userProperty();
    if(!user.isValid() || user.read(m_stateSource) == m_focusValue) {
        return false;
    }
    user.write(m_stateSource, m_focusValue);
    return true;
}

bool WidgetsFieldTileBase::filterComboBox(QEvent* event)
{
    // A locked combo box does not open and does not change (R1-14): clicks, the wheel, Space / F4 / Alt+Down and the arrow keys
    if(!isLocked()) {
        return false;
    }
    switch(event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    case QEvent::Wheel:
        return true;
    case QEvent::KeyPress:
        switch(static_cast<QKeyEvent*>(event)->key()) {
        case Qt::Key_Space:
        case Qt::Key_F4:
        case Qt::Key_Up:
        case Qt::Key_Down:
        case Qt::Key_PageUp:
        case Qt::Key_PageDown:
        case Qt::Key_Home:
        case Qt::Key_End:
            return true;
        default: break;
        }
        break;
    default: break;
    }
    return false;
}

void WidgetsFieldTileBase::placePopup()
{
    // The list under the tile (Cloud v-menu offset 4), from the tile left edge, at least the tile width (UT2-12)
    if(m_popup == nullptr || !isVisible()) {
        return;
    }
    const QRect box = m_resolvedVariant == Variant::Filled && !boxRect().isEmpty() ? boxRect() : contentsRect();
    const QPoint below = mapToGlobal(QPoint(box.left(), box.top() + box.height() + 4));
    const QPoint above = mapToGlobal(QPoint(box.left(), box.top() - 4));
    QRect geometry = m_popup->geometry();
    geometry.setWidth(qMax(geometry.width(), box.width()));
    geometry.moveTopLeft(below);
    const QScreen* screen = this->screen();
    const QRect available = screen != nullptr ? screen->availableGeometry() : QRect();
    if(available.isValid()) {
        if(geometry.bottom() > available.bottom() && above.y() - geometry.height() >= available.top()) {
            geometry.moveTop(above.y() - geometry.height());
        }
        if(geometry.right() > available.right()) {
            geometry.moveRight(available.right());
        }
    }
    if(m_popup->geometry() != geometry) {
        m_popup->setGeometry(geometry);
    }
}

bool WidgetsFieldTileBase::event(QEvent* event)
{
    switch(event->type()) {
    case QEvent::Polish:
    case QEvent::ParentChange:
        refreshVariant();
        break;
    case QEvent::Show:
        refreshVariant();
        refreshState(); // a value set while hidden (Empty, the floating caption)
        break;
    case QEvent::StyleChange: // the theme (the colors are read on paint), the tile height switch (WidgetsTileMetrics)
        if(m_layout != nullptr && m_resolvedVariant == Variant::Filled) {
            m_layout->invalidate();
        }
        update();
        break;
    case QEvent::EnabledChange:
        refreshState();
        break;
    case QEvent::ToolTip: {
        // R1-82: a field locked by the padlock of its form (ForceDisabled of the connectors; not a field read-only for another reason,
        // not a disabled one) explains how to edit it. The tool tip event comes here from the editor and the caption when they have no
        // tip of their own (an error message, an elided value keep theirs); no tool tip property is set (the error line reads them).
        const QWidget* source = m_stateSource != nullptr ? m_stateSource.data() : m_editor.data();
        if(toolTip().isEmpty() && source != nullptr && source->isEnabled() && source->property("ForceDisabled").toBool()) {
            QToolTip::showText(static_cast<QHelpEvent*>(event)->globalPos(), tr("Locked %1 click the padlock to edit").arg(QChar(0x2014)), this);
            return true;
        }
    } break;
    default:
        if(event->type() == WidgetsFilledForm::ContainerChanged()) {
            refreshVariant();
            return true;
        }
        break;
    }
    return Super::event(event);
}

bool WidgetsFieldTileBase::eventFilter(QObject* watched, QEvent* event)
{
    if(watched == m_popup) {
        if(event->type() == QEvent::Show && m_resolvedVariant == Variant::Filled) {
            placePopup();
        }
        return false;
    }
    if(watched == m_caption || watched == m_prepend || watched == m_switch) {
        switch(event->type()) {
        case QEvent::ShowToParent:
        case QEvent::HideToParent:
            if(watched == m_switch) {
                refreshVariant(true);
            } else if(m_layout != nullptr && m_resolvedVariant == Variant::Filled) {
                m_layout->invalidate(); // Labelled <-> Compact, the indent of the calendar
                updateGeometry();
                update();
            }
            break;
        default: break;
        }
        return false;
    }
    switch(event->type()) {
    case QEvent::FocusIn:
    case QEvent::FocusOut:
        updateFocus(event);
        break;
    case QEvent::ShortcutOverride:
        // Esc restores an edited value first (filterKey): the drawer Esc shortcut must not take the key then
        if(static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape && canRestoreOnEscape()) {
            event->accept();
            return true;
        }
        break;
    case QEvent::DynamicPropertyChange: {
        const QByteArray name = static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName();
        if(name == "ForceDisabled" || name == WidgetProperties::Highlighted) {
            refreshState();
        }
    } break;
    case QEvent::ReadOnlyChange:
    case QEvent::EnabledChange:
        refreshState();
        break;
    case QEvent::ToolTipChange: // the error messages come as the tool tip, after Highlighted
        refreshErrorMessage();
        break;
    case QEvent::FontChange:
        if(watched == m_editor && m_layout != nullptr && m_resolvedVariant == Variant::Filled) {
            m_layout->invalidate(); // the value line text margins follow the font (alignEditorTextLine)
        }
        break;
    case QEvent::KeyPress:
        if(watched == m_editor && isComboBox() && filterComboBox(event)) {
            return true;
        }
        if(filterKey(watched, event)) {
            return true;
        }
        break;
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    case QEvent::Wheel:
        if(watched == m_editor && isComboBox() && filterComboBox(event)) {
            return true;
        }
        break;
    default: break;
    }
    return false;
}

void WidgetsFieldTileBase::paintEvent(QPaintEvent* event)
{
    if(m_resolvedVariant != Variant::Filled) {
        Super::paintEvent(event);
        return;
    }
    // SwitchRow: the switch and its caption paint themselves, the tile paints the compact box on the right (as Compact)
    const auto presentation = resolvedPresentation();
    const auto metrics = tileMetrics(this);
    const Geometry rects = tileGeometry(contentsRect());
    if(rects.Box.isEmpty()) {
        return;
    }
    const TileStates state = tileState();
    const bool locked = state & Locked;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    if(state & Disabled) {
        painter.setOpacity(metrics.DisabledOpacity); // one opacity for the whole tile (Cloud v-field--disabled)
    }
    // Hover 6% (not locked: Vuetify readonly as decided 18.12), the focus border only on an editable field
    const QColor fill = tileToken((state & Hover) && !locked ? "transparentBg6" : "transparentBg4");
    QColor border = tileToken("cardBorder");
    if(state & Error) {
        border = tileToken("error");
    } else if((state & Focus) && !locked) {
        border = tileToken("accent");
    }
    const QRectF box = QRectF(rects.Box).adjusted(0.5, 0.5, -0.5, -0.5);
    const bool compact = presentation == Presentation::Compact || presentation == Presentation::SwitchRow;
    const qreal radius = qMin<qreal>(compact ? metrics.RadiusCompact : metrics.RadiusControl, box.height() / 2.0);
    painter.setPen(QPen(border, metrics.Border));
    painter.setBrush(fill);
    painter.drawRoundedRect(box, radius, radius);
    if(errorLineHeight() > 0) {
        // The error message (spec A 2.2.5, Cloud v-messages): under the box from the value x, 11px in the error color, one line elided
        painter.save();
        painter.setFont(errorFont());
        painter.setPen(tileToken("error"));
        const QFontMetrics errorMetrics(painter.font());
        const QRect line(rects.Box.left() + metrics.TextLeft, rects.Box.top() + rects.Box.height() + ErrorMessageGap,
                         qMax(0, rects.Box.width() - 2 * metrics.TextLeft), errorMetrics.height());
        painter.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, errorMetrics.elidedText(m_errorMessage, Qt::ElideRight, line.width()));
        painter.restore();
    }

    const QColor icon = tileToken("textSecondary");
    if(!rects.Arrow.isEmpty()) {
        // mdi-menu-down: a 10 x 5 triangle in the icon box
        const QPointF center = QRectF(rects.Arrow).center();
        QPolygonF triangle;
        triangle << QPointF(center.x() - 5.0, center.y() - 2.5) << QPointF(center.x() + 5.0, center.y() - 2.5) << QPointF(center.x(), center.y() + 2.5);
        painter.setPen(Qt::NoPen);
        painter.setBrush(icon);
        painter.drawPolygon(triangle);
    }
    if(!rects.Clear.isEmpty()) {
        // mdi-close
        const QRectF cross = QRectF(rects.Clear).adjusted(6.0, 6.0, -6.0, -6.0);
        painter.setPen(QPen(icon, 1.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawLine(cross.topLeft(), cross.bottomRight());
        painter.drawLine(cross.topRight(), cross.bottomLeft());
    }
    if(!rects.Prepend.isEmpty() && m_prepend != nullptr && m_prepend->isVisibleTo(this)) {
        // The calendar glyph of Cloud (mdi-calendar, on-surface at .7) in both stacks; the button keeps the click, its own icon is
        // not drawn in a Filled tile (iconSize 0, movePrepend)
        painter.save();
        painter.setOpacity(painter.opacity() * metrics.CaptionOpacity);
        paintCalendarGlyph(painter, QRectF(rects.Prepend), tileToken("textDefault"));
        painter.restore();
    }
    if(!rects.Suffix.isEmpty()) {
        painter.setOpacity(painter.opacity() * metrics.CaptionOpacity);
        painter.setPen(tileToken("textDefault"));
        painter.setFont(m_editor != nullptr ? m_editor->font() : font());
        painter.drawText(rects.Suffix, Qt::AlignLeft | Qt::AlignVCenter, m_suffix);
    }
}

void WidgetsFieldTileBase::mousePressEvent(QMouseEvent* event)
{
    if(event->button() != Qt::LeftButton || m_resolvedVariant != Variant::Filled || m_editor == nullptr) {
        Super::mousePressEvent(event);
        return;
    }
    const Geometry rects = tileGeometry(contentsRect());
    if(resolvedPresentation() == Presentation::SwitchRow && !rects.Box.contains(event->pos())) {
        Super::mousePressEvent(event); // outside the compact box (the gap between the caption and the box)
        return;
    }
    if(!rects.Clear.isEmpty() && rects.Clear.contains(event->pos())) {
        if(auto* lineEdit = qobject_cast<QLineEdit*>(m_stateSource.data())) {
            lineEdit->clear();
        }
        emit clearRequested();
        event->accept();
        return;
    }
    if(!m_editor->isEnabled()) {
        Super::mousePressEvent(event);
        return;
    }
    // Cloud: the whole field is clickable - the caption, the paddings and the icons focus the editor; a combo box opens its list
    // and a date its calendar (not when locked)
    m_editor->setFocus(Qt::MouseFocusReason);
    if(!isLocked()) {
        if(auto* comboBox = qobject_cast<QComboBox*>(m_editor.data())) {
            if(!comboBox->isEditable() || rects.Arrow.contains(event->pos())) {
                comboBox->showPopup();
            }
        } else if(prependOnTile()) {
            if(auto* button = qobject_cast<QAbstractButton*>(m_prepend.data())) {
                button->click();
            }
        }
    }
    event->accept();
}

void WidgetsFieldTileBase::enterEvent(QEvent* event)
{
    m_hover = true;
    refreshState();
    Super::enterEvent(event);
}

void WidgetsFieldTileBase::leaveEvent(QEvent* event)
{
    m_hover = false;
    refreshState();
    Super::leaveEvent(event);
}
