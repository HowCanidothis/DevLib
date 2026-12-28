#include "widgetsuiautomation.h"

#include <QCoreApplication>
#include <QWidget>

// A build drops the server entirely with DEFINES += WIDGETS_NO_UI_AUTOMATION: WidgetsModule.pri sets it for release builds
// (R1-62: only debug and profile builds have it).
#if defined(QT_NETWORK_LIB) && __has_include(<qpa/qwindowsysteminterface.h>) && !defined(WIDGETS_NO_UI_AUTOMATION)
#define WIDGETS_UI_AUTOMATION_ENABLED
#endif

#ifdef WIDGETS_UI_AUTOMATION_ENABLED

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QRadioButton>
#include <QApplication>
#include <QComboBox>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QGraphicsOpacityEffect>
#include <QGroupBox>
#include <QHeaderView>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMenu>
#include <QOpenGLWidget>
#include <QPainter>
#include <QPlainTextEdit>
#include <QScreen>
#include <QSet>
#include <QTabBar>
#include <QTextDocumentFragment>
#include <QTextEdit>
#include <QTimer>
#include <QTreeView>
#include <QWidgetAction>
#include <QWindow>

#include "WidgetsModule/TableViews/widgetstablecolumnlayout.h"
#include "WidgetsModule/Widgets/Layouts/widgetsfieldtile.h"

// Acceptance-check data (text fit, column data)
#include <QAbstractScrollArea>
#include <QHash>
#include <QIcon>
#include <QMetaEnum>
#include <QMetaProperty>
#include <QPixmap>
#include <QPushButton>
#include <QScrollBar>
#include <QStyle>
#include <QStyleOption>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QTextDocument>
#include <QToolButton>
#include <QtMath>

#include <qpa/qwindowsysteminterface.h>
#include <private/qhighdpiscaling_p.h>

#ifdef QT_QUICKWIDGETS_LIB
#include <QQuickItem>
#include <QQuickWidget>
#include <QQuickWindow>
#endif

#include <algorithm>
#include <functional>
#include <iterator>
#include <memory>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace {

// ---- Windows -------------------------------------------------------------------------------------------------------

// A visible top-level of the application: a QWidget window or a QQuickWindow of its own (QML popups).
struct UiWindow
{
    QWidget* Widget = nullptr;
    QWindow* Window = nullptr;

    bool IsValid() const { return Widget != nullptr || Window != nullptr; }
    QWindow* Handle() const { return Widget != nullptr ? Widget->windowHandle() : Window; }
    QRect Geometry() const { return Widget != nullptr ? Widget->geometry() : Window->geometry(); } // global, logical
    bool IsPopup() const
    {
        const auto type = Widget != nullptr ? Widget->windowType() : Window->type();
        return type == Qt::Popup || type == Qt::ToolTip;
    }
    QString Id() const
    {
        return QStringLiteral("0x%1").arg(reinterpret_cast<quintptr>(Widget != nullptr ? static_cast<QObject*>(Widget) : Window), 0, 16);
    }
    QString ClassName() const { return QString::fromLatin1(Widget != nullptr ? Widget->metaObject()->className() : Window->metaObject()->className()); }
    QString ObjectName() const { return Widget != nullptr ? Widget->objectName() : Window->objectName(); }
    QString Title() const { return Widget != nullptr ? Widget->windowTitle() : Window->title(); }
};

QList<UiWindow> visibleWindows()
{
    QList<UiWindow> result;
    QSet<QWindow*> widgetHandles;
    for(auto* widget : QApplication::topLevelWidgets()) {
        // A minimized window stays: background automation must work while the user keeps the app minimized.
        if(widget->isVisible() && widget->windowHandle() != nullptr) {
            result.append({ widget, nullptr });
            widgetHandles.insert(widget->windowHandle());
        }
    }
#ifdef QT_QUICKWIDGETS_LIB
    for(auto* window : QGuiApplication::topLevelWindows()) {
        if(widgetHandles.contains(window) || !window->isVisible() || qobject_cast<QQuickWindow*>(window) == nullptr) {
            continue;
        }
        result.append({ nullptr, window });
    }
#endif
    return result;
}

// ---- Texts ---------------------------------------------------------------------------------------------------------

QString plainText(const QString& text)
{
    QString result = Qt::mightBeRichText(text) ? QTextDocumentFragment::fromHtml(text).toPlainText() : text;
    result.replace(QLatin1Char('\n'), QLatin1Char(' '));
    return result.trimmed();
}

QString widgetText(QWidget* widget)
{
    if(auto* button = qobject_cast<QAbstractButton*>(widget)) {
        return plainText(button->text());
    }
    if(auto* label = qobject_cast<QLabel*>(widget)) {
        return plainText(label->text());
    }
    if(auto* edit = qobject_cast<QLineEdit*>(widget)) {
        return edit->text().isEmpty() ? edit->placeholderText() : edit->text();
    }
    if(auto* combo = qobject_cast<QComboBox*>(widget)) {
        return combo->currentText();
    }
    if(auto* group = qobject_cast<QGroupBox*>(widget)) {
        return plainText(group->title());
    }
    if(auto* text = qobject_cast<QTextEdit*>(widget)) {
        return plainText(text->toPlainText().left(120));
    }
    if(auto* text = qobject_cast<QPlainTextEdit*>(widget)) {
        return plainText(text->toPlainText().left(120));
    }
    if(widget->inherits("ElidedLabel")) {
        return plainText(widget->property("text").toString()); // the full text; it paints it elided
    }
    return QString();
}

// ---- Collected nodes -----------------------------------------------------------------------------------------------

// One visible thing to show in "tree" or match in "find": a widget, an item of a view, a tab, a header section, a QML item.
struct UiNode
{
    int Depth = 0;
    QString Kind;      // widget, item, tab, section, qml
    QString ClassName;
    QString ObjectName;
    QString Text;
    QString ToolTip;
    QRect Rect;        // in the window coordinates
    QString Flags;
    QRect Visible;     // Rect clipped by the ancestors: the part that can be seen (window coordinates)
    bool HasVisible = false;
    QJsonObject Extra; // fields for the acceptance checks (props, text fit, column data), merged into the JSON of the node
};

// ---- Acceptance-check data -----------------------------------------------------------------------------------------
// The checks of the shared components (audit/spec: tile and drawer A 5.1, columns B 6.1, chart pages C 6) run on the
// JSON of "tree" (format=json, audit/tools/uicheck.py). What they need is measured here, where the widgets are, with the
// computations of the Qt paint code, instead of guessed from screenshots.

QJsonArray rectArray(const QRect& rect)
{
    return QJsonArray{ rect.x(), rect.y(), rect.width(), rect.height() };
}

QJsonValue variantJson(const QVariant& value)
{
    switch(value.userType()) {
    case QMetaType::Bool:
        return value.toBool();
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::Short:
    case QMetaType::UShort:
    case QMetaType::Long:
    case QMetaType::ULong:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
    case QMetaType::Float:
    case QMetaType::Double:
        return value.toDouble();
    case QMetaType::QStringList:
        return QJsonArray::fromStringList(value.toStringList());
    case QMetaType::QRect:
        return rectArray(value.toRect());
    case QMetaType::QRectF:
        return rectArray(value.toRectF().toAlignedRect());
    default:
        break;
    }
    if(value.canConvert<QString>()) {
        return value.toString();
    }
    return QString::fromLatin1(value.typeName());
}

QJsonValue propertyJson(const QMetaProperty& property, const QVariant& value)
{
    if(property.isEnumType()) {
        // Enum and flag properties as their keys ("Filled", "Focus|Locked"): the checks compare names, not numbers.
        bool ok = false;
        int number = value.toInt(&ok);
        if(!ok && value.isValid() && QMetaType::sizeOf(value.userType()) == int(sizeof(int))) {
            number = *static_cast<const int*>(value.constData()); // QFlags<T> of a Q_FLAG property holds an int
        }
        const QMetaEnum enumerator = property.enumerator();
        return QString::fromLatin1(property.isFlagType() ? enumerator.valueToKeys(number) : QByteArray(enumerator.valueToKey(number)));
    }
    return variantJson(value);
}

// The read-only state of the field tile (spec A 2.2) and its inputs, reported when the class has them.
const char* const TileProperties[] = { "resolvedVariant", "resolvedPresentation", "tileState", "variant", "presentation" };

// Dynamic and declared a_* properties (the style and state switches of the components) plus the tile state.
QJsonObject objectProps(const QObject* object)
{
    QJsonObject props;
    const QMetaObject* meta = object->metaObject();
    const bool tile = meta->indexOfProperty("tileState") >= 0 || meta->indexOfProperty("resolvedVariant") >= 0;
    for(int i = 0; i < meta->propertyCount(); ++i) {
        const QMetaProperty property = meta->property(i);
        const QByteArray name(property.name());
        bool wanted = name.startsWith("a_");
        if(!wanted && tile) {
            wanted = std::any_of(std::begin(TileProperties), std::end(TileProperties), [&name](const char* tileName) { return name == tileName; });
        }
        if(wanted && property.isReadable()) {
            props.insert(QString::fromLatin1(name), propertyJson(property, property.read(object)));
        }
    }
    for(const QByteArray& name : object->dynamicPropertyNames()) {
        if(name.startsWith("a_")) {
            props.insert(QString::fromLatin1(name), variantJson(object->property(name.constData())));
        }
    }
    return props;
}

// The project's classes between the class and Qt, ending with the first Qt class (WidgetsComboBoxLayout ->
// WidgetsFieldTileBase, QFrame): a check finds a component by its base class, whatever the subclass is called.
QJsonArray classBases(const QObject* object)
{
    QJsonArray bases;
    for(const QMetaObject* meta = object->metaObject()->superClass(); meta != nullptr; meta = meta->superClass()) {
        const QString name = QString::fromLatin1(meta->className()).section(QStringLiteral("_QMLTYPE_"), 0, 0).section(QStringLiteral("_QML_"), 0, 0);
        bases.append(name);
        if(name.size() > 1 && name.at(0) == QLatin1Char('Q') && name.at(1).isUpper()) {
            break;
        }
    }
    return bases;
}

QString uiStateValue(const QString& state, const QString& key)
{
    for(const QString& token : state.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        if(token.startsWith(key + QLatin1Char('='))) {
            return token.mid(key.size() + 1);
        }
    }
    return QString();
}

QString alignmentName(Qt::Alignment alignment)
{
    if(alignment & Qt::AlignRight) {
        return QStringLiteral("right");
    }
    if(alignment & Qt::AlignHCenter) {
        return QStringLiteral("center");
    }
    return QStringLiteral("left");
}

int alignedTop(const QRect& rect, int height, Qt::Alignment alignment)
{
    if(alignment & Qt::AlignTop) {
        return rect.top();
    }
    if(alignment & Qt::AlignBottom) {
        return rect.bottom() + 1 - height;
    }
    return rect.top() + (rect.height() - height) / 2;
}

// As qSmartMinSize: an explicit minimum wins, a policy that cannot shrink keeps the size hint.
int effectiveMinimumWidth(const QWidget* widget)
{
    if(widget->minimumWidth() > 0) {
        return widget->minimumWidth();
    }
    const bool shrinks = (widget->sizePolicy().horizontalPolicy() & QSizePolicy::ShrinkFlag) != 0;
    return qMax(0, shrinks ? widget->minimumSizeHint().width() : widget->sizeHint().width());
}

// Text fit of a label / button / editor: the advance of the shown text against the width the widget draws it in, and
// the baseline at the drawn position. The rectangles follow the paint code of each Qt class (QLabel::paintEvent,
// QLineEdit::paintEvent, CE_PushButtonLabel, CE_ComboBoxLabel), so a style sheet padding is taken into account.
struct TextMetrics
{
    bool Valid = false;
    int TextW = 0;    // advance of the shown text
    int Avail = 0;    // width the text is drawn in
    bool Fits = true;
    bool Elided = false;
    int Baseline = 0; // widget coordinates
};

TextMetrics widgetTextMetrics(QWidget* widget)
{
    TextMetrics result;
    const QFontMetrics fm = widget->fontMetrics();
    const QChar ellipsis(0x2026);
    if(auto* label = qobject_cast<QLabel*>(widget)) {
        const QString text = label->text();
        if(text.isEmpty()) {
            return result; // a pixmap or movie label
        }
        QRect contents = label->contentsRect();
        const int margin = label->margin();
        contents.adjust(margin, margin, -margin, -margin);
        int indent = label->indent();
        if(indent < 0) {
            indent = label->frameWidth() > 0 ? fm.horizontalAdvance(QLatin1Char('x')) / 2 - margin : 0; // QLabel's default indent
        }
        const Qt::Alignment alignment = label->alignment();
        if(indent > 0 && (alignment & Qt::AlignLeft)) {
            contents.setLeft(contents.left() + indent);
        } else if(indent > 0 && (alignment & Qt::AlignRight)) {
            contents.setRight(contents.right() - indent);
        }
        const bool rich = label->textFormat() == Qt::RichText || (label->textFormat() == Qt::AutoText && Qt::mightBeRichText(text));
        int textH = fm.height();
        int wrappedW = 0;
        if(rich) {
            QTextDocument document;
            document.setDefaultFont(label->font());
            document.setDocumentMargin(0);
            document.setHtml(text);
            result.TextW = qCeil(document.idealWidth());
            if(label->wordWrap()) {
                document.setTextWidth(qMax(1, contents.width()));
                textH = qCeil(document.size().height());
                wrappedW = qCeil(document.idealWidth());
            }
        } else {
            const QStringList lines = text.split(QLatin1Char('\n'));
            for(const QString& line : lines) {
                result.TextW = qMax(result.TextW, fm.horizontalAdvance(line));
            }
            textH = fm.height() + fm.lineSpacing() * (lines.size() - 1);
            if(label->wordWrap()) {
                const QRect bound = fm.boundingRect(QRect(0, 0, qMax(1, contents.width()), 100000), Qt::TextWordWrap | Qt::TextExpandTabs, text);
                textH = bound.height();
                wrappedW = bound.width();
            }
        }
        result.Valid = true;
        result.Avail = contents.width();
        result.Fits = label->wordWrap() ? (textH <= contents.height() && wrappedW <= contents.width()) : result.TextW <= contents.width();
        result.Elided = text.contains(ellipsis) || text.endsWith(QLatin1String("..."));
        result.Baseline = alignedTop(contents, textH, alignment) + fm.ascent();
        if(label->property("w_elideBound").toBool() && !label->wordWrap() && !rich) {
            // WidgetsElideCaption (widgetsfieldtile.cpp) paints the caption elided into contentsRect - margin while text()
            // keeps the full caption: measure the same rect, so a cut caption is reported as elided (CR4-05).
            const QRect painted = label->contentsRect().adjusted(margin, margin, -margin, -margin);
            result.Avail = painted.width();
            result.Fits = result.TextW <= painted.width();
            result.Elided = result.Elided || (!result.Fits && painted.width() > 0);
        }
        return result;
    }
    if(auto* button = qobject_cast<QAbstractButton*>(widget)) {
        QString text = button->text();
        auto* tool = qobject_cast<QToolButton*>(button);
        if(text.isEmpty() || (tool != nullptr && tool->toolButtonStyle() == Qt::ToolButtonIconOnly)) {
            return result;
        }
        text.replace(QLatin1String("&&"), QString(QChar(1))).remove(QLatin1Char('&')).replace(QChar(1), QLatin1Char('&')); // mnemonics
        result.Valid = true;
        result.TextW = fm.horizontalAdvance(text);
        if(auto* push = qobject_cast<QPushButton*>(button)) {
            QStyleOptionButton option; // QPushButton::initStyleOption is protected
            option.initFrom(push);
            option.features = push->isFlat() ? QStyleOptionButton::Flat : QStyleOptionButton::None;
            if(push->menu() != nullptr) {
                option.features |= QStyleOptionButton::HasMenu;
            }
            option.text = push->text();
            option.icon = push->icon();
            option.iconSize = push->iconSize();
            const QRect contents = push->style()->subElementRect(QStyle::SE_PushButtonContents, &option, push);
            int other = option.icon.isNull() ? 0 : option.iconSize.width() + 4; // CE_PushButtonLabel: icon, 4, text
            if(push->menu() != nullptr) {
                other += push->style()->pixelMetric(QStyle::PM_MenuButtonIndicator, &option, push);
            }
            result.Avail = contents.width() - other;
            result.Baseline = alignedTop(contents, fm.height(), Qt::AlignVCenter) + fm.ascent();
        } else {
            // Check boxes, radio and tool buttons: the size hint is indicator / icon + text + padding, without minimum widths.
            result.Avail = button->width() - (button->sizeHint().width() - result.TextW);
            result.Baseline = alignedTop(button->rect(), fm.height(), Qt::AlignVCenter) + fm.ascent();
        }
        result.Fits = result.TextW <= result.Avail;
        result.Elided = text.contains(ellipsis);
        auto* checkBox = qobject_cast<QCheckBox*>(button);
        if(button->property("w_elideBound").toBool() && (checkBox != nullptr || qobject_cast<QRadioButton*>(button) != nullptr)) {
            // WidgetsElideCaption (widgetsfieldtile.cpp) paints the switch caption elided into SE_CheckBoxContents /
            // SE_RadioButtonContents (minus the icon) while text() keeps the full caption: the same rect here (CR4-05).
            QStyleOptionButton option;
            option.initFrom(button);
            option.text = button->text();
            option.icon = button->icon();
            option.iconSize = button->iconSize();
            const auto element = checkBox != nullptr ? QStyle::SE_CheckBoxContents : QStyle::SE_RadioButtonContents;
            QRect textRect = button->style()->subElementRect(element, &option, button);
            if(!option.icon.isNull()) {
                textRect.setLeft(textRect.left() + option.iconSize.width() + 4);
            }
            result.Avail = textRect.width();
            result.Fits = option.fontMetrics.horizontalAdvance(option.text) <= textRect.width();
            result.Elided = result.Elided || (!result.Fits && textRect.width() > 0);
        }
        return result;
    }
    if(auto* edit = qobject_cast<QLineEdit*>(widget)) {
        const QString text = edit->text().isEmpty() ? edit->placeholderText() : edit->displayText();
        QStyleOptionFrame panel; // QLineEdit::initStyleOption is protected
        panel.initFrom(edit);
        panel.lineWidth = edit->hasFrame() ? edit->style()->pixelMetric(QStyle::PM_DefaultFrameWidth, &panel, edit) : 0;
        panel.midLineWidth = 0;
        panel.state |= QStyle::State_Sunken;
        if(edit->isReadOnly()) {
            panel.state |= QStyle::State_ReadOnly;
        }
        panel.features = QStyleOptionFrame::None;
        QRect contents = edit->style()->subElementRect(QStyle::SE_LineEditContents, &panel, edit);
        const QMargins margins = edit->textMargins();
        contents.adjust(margins.left(), margins.top(), -margins.right(), -margins.bottom());
        const int horizontalMargin = 2; // QLineEditPrivate::horizontalMargin
        const int verticalMargin = 1;   // QLineEditPrivate::verticalMargin
        int top = contents.y() + (contents.height() - fm.height() + 1) / 2;
        const Qt::Alignment vertical = edit->alignment() & Qt::AlignVertical_Mask;
        if(vertical == Qt::AlignBottom) {
            top = contents.y() + contents.height() - fm.height() - verticalMargin;
        } else if(vertical == Qt::AlignTop) {
            top = contents.y() + verticalMargin;
        }
        result.Valid = true;
        result.TextW = fm.horizontalAdvance(text);
        result.Avail = contents.width() - 2 * horizontalMargin;
        result.Fits = result.TextW <= result.Avail;
        result.Elided = text.contains(ellipsis);
        result.Baseline = top + fm.ascent();
        return result;
    }
    if(auto* combo = qobject_cast<QComboBox*>(widget)) {
        if(combo->isEditable()) {
            return result; // its QLineEdit child has the text
        }
        QStyleOptionComboBox option; // as WidgetsComboBoxElideText (QComboBox::initStyleOption is protected)
        option.initFrom(combo);
        option.editable = false;
        option.frame = combo->hasFrame();
        option.subControls = QStyle::SC_All;
        option.iconSize = combo->iconSize();
        option.currentIcon = combo->itemIcon(combo->currentIndex());
        option.currentText = combo->currentText();
        QRect field = combo->style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, combo);
        if(!option.currentIcon.isNull()) {
            field.setLeft(field.left() + option.iconSize.width() + 4);
        }
        result.Valid = true;
        result.TextW = fm.horizontalAdvance(option.currentText);
        result.Avail = field.width() - 2; // the label is drawn 1px inside the field
        result.Fits = result.TextW <= result.Avail;
        // WidgetsComboBoxElideText paints the value elided (w_elideBound): then it is an ellipsis, not a cut.
        result.Elided = !result.Fits && combo->property("w_elideBound").toBool();
        result.Baseline = alignedTop(field, fm.height(), Qt::AlignVCenter) + fm.ascent();
        return result;
    }
    if(widget->inherits("ElidedLabel")) {
        const QString text = widget->property("text").toString();
        if(text.isEmpty()) {
            return result;
        }
        const QRect contents = widget->contentsRect();
        result.Valid = true;
        result.TextW = fm.horizontalAdvance(text);
        result.Avail = contents.width();
        result.Fits = result.TextW <= result.Avail;
        result.Elided = !result.Fits; // it always paints the text elided to its width
        result.Baseline = alignedTop(contents, fm.height(), Qt::AlignVCenter) + fm.ascent();
        return result;
    }
    if(auto* area = qobject_cast<QAbstractScrollArea*>(widget)) {
        QTextDocument* document = nullptr;
        if(auto* text = qobject_cast<QTextEdit*>(widget)) {
            document = text->document();
        } else if(auto* plain = qobject_cast<QPlainTextEdit*>(widget)) {
            document = plain->document();
        }
        if(document != nullptr) {
            result.Valid = true;
            result.TextW = qCeil(document->idealWidth());
            result.Avail = area->viewport()->width();
            result.Fits = area->verticalScrollBar()->maximum() == 0 && area->horizontalScrollBar()->maximum() == 0;
            result.Baseline = area->viewport()->geometry().top() + qRound(document->documentMargin()) - area->verticalScrollBar()->value() + fm.ascent();
        }
    }
    return result;
}

QHeaderView* horizontalHeaderOf(QAbstractItemView* view)
{
    if(auto* table = qobject_cast<QTableView*>(view)) {
        return table->horizontalHeader();
    }
    if(auto* tree = qobject_cast<QTreeView*>(view)) {
        return tree->header();
    }
    return nullptr;
}

// Values the column layout (spec B) publishes for a section on the horizontal header, dynamic property a_sections: a list
// by logical index (or a map "logical" -> value); a value is "kind=Number need1=120 need2=84 lines=1 user=0 want=130"
// or a map with the same keys. They replace the estimates below (the layout knows its own paddings and sort room).
QJsonObject publishedSection(const QHeaderView* header, int logical)
{
    const QVariant sections = header->property("a_sections");
    QVariant value;
    if(sections.userType() == QMetaType::QVariantMap) {
        value = sections.toMap().value(QString::number(logical));
    } else if(sections.isValid()) {
        const QVariantList list = sections.toList();
        if(logical < list.size()) {
            value = list.at(logical);
        }
    }
    QJsonObject result;
    if(value.userType() == QMetaType::QVariantMap) {
        const QVariantMap map = value.toMap();
        for(auto it = map.cbegin(); it != map.cend(); ++it) {
            result.insert(it.key(), variantJson(it.value()));
        }
        return result;
    }
    for(const QString& token : value.toString().split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        const int equal = token.indexOf(QLatin1Char('='));
        if(equal <= 0) {
            continue;
        }
        bool number = false;
        const double numeric = token.mid(equal + 1).toDouble(&number);
        result.insert(token.left(equal), number ? QJsonValue(numeric) : QJsonValue(token.mid(equal + 1)));
    }
    return result;
}

// The kind of a column (spec B 2.1): from the model (ColumnKindRole / ColumnControlRole found by their role names
// "columnKind" / "columnControl", so the automation does not depend on role numbers), else guessed like the code before
// the column layout: no title = control, right aligned header or a numeric first value = number.
QString columnKind(const QHeaderView* header, int logical, const QString& title, Qt::Alignment alignment, QString* source)
{
    const QAbstractItemModel* model = header->model();
    const auto roles = model->roleNames();
    const int kindRole = roles.key("columnKind", -1);
    if(kindRole >= 0) {
        QString kind = model->headerData(logical, Qt::Horizontal, kindRole).toString();
        const int controlRole = roles.key("columnControl", -1);
        if(kind == QLatin1String("Control") && controlRole >= 0) {
            const QString control = model->headerData(logical, Qt::Horizontal, controlRole).toString();
            if(!control.isEmpty()) {
                kind += QLatin1Char('/') + control;
            }
        }
        if(!kind.isEmpty()) {
            *source = QStringLiteral("model");
            return kind;
        }
    }
    *source = QStringLiteral("guess");
    if(title.isEmpty()) {
        return QStringLiteral("Control");
    }
    if(alignment & Qt::AlignRight) {
        return QStringLiteral("Number");
    }
    const QModelIndex root = header->rootIndex();
    if(model->rowCount(root) > 0) {
        switch(model->index(0, logical, root).data(Qt::DisplayRole).userType()) {
        case QMetaType::Int:
        case QMetaType::UInt:
        case QMetaType::LongLong:
        case QMetaType::ULongLong:
        case QMetaType::Float:
        case QMetaType::Double:
            return QStringLiteral("Number");
        case QMetaType::QDate:
        case QMetaType::QDateTime:
        case QMetaType::QTime:
            return QStringLiteral("Date");
        default:
            break;
        }
    }
    return QStringLiteral("Text");
}

struct SectionInfo
{
    int Logical = 0;
    QString Title;
    QRect Rect;            // header viewport coordinates, unclipped
    QRect Label;           // where the title is drawn (SE_HeaderLabel)
    QString Kind;
    QString KindSource;    // layout, model or guess
    Qt::Alignment Alignment;
    int TextW = 0;
    int Need1 = 0;         // width for the title in one line (spec B 2.2 T1)
    int Need2 = 0;         // in two lines (T2)
    int Lines = 1;         // lines the title takes at the current width
    bool Elided = false;
    QString NeedSource;    // layout or estimate
    QJsonObject Published; // a_sections of the column layout
};

// All non-hidden sections. Note: the title advance uses the header widget font; until the header font moves from the
// ::section sub-control to the widget (spec B step 2) it can differ from the painted font.
QList<SectionInfo> sectionInfos(QHeaderView* header)
{
    QList<SectionInfo> result;
    auto* model = header->model();
    if(model == nullptr) {
        return result;
    }
    const QFontMetrics fm = header->fontMetrics();
    const bool horizontal = header->orientation() == Qt::Horizontal;
    const int thickness = horizontal ? header->viewport()->height() : header->viewport()->width();
    const bool sortable = header->isSortIndicatorShown() && header->sectionsClickable();
    const int sortRoom = 16 + 4; // spec B 2.2: the sort arrow is reserved on every sortable column
    for(int logical = 0; logical < header->count(); ++logical) {
        if(header->isSectionHidden(logical)) {
            continue;
        }
        SectionInfo info;
        info.Logical = logical;
        info.Title = plainText(model->headerData(logical, header->orientation(), Qt::DisplayRole).toString());
        const int position = header->sectionViewportPosition(logical);
        const int size = header->sectionSize(logical);
        info.Rect = horizontal ? QRect(position, 0, size, thickness) : QRect(0, position, thickness, size);
        const QVariant alignment = model->headerData(logical, header->orientation(), Qt::TextAlignmentRole);
        info.Alignment = alignment.isValid() ? Qt::Alignment(alignment.toInt()) : header->defaultAlignment();
        info.Published = publishedSection(header, logical);
        if(info.Published.contains(QStringLiteral("kind"))) {
            info.Kind = info.Published.value(QStringLiteral("kind")).toString();
            info.KindSource = QStringLiteral("layout");
        } else if(horizontal) {
            info.Kind = columnKind(header, logical, info.Title, info.Alignment, &info.KindSource);
        }
        QStyleOptionHeader option; // QHeaderView::initStyleOption is protected
        option.initFrom(header);
        option.rect = info.Rect;
        option.section = logical;
        option.orientation = header->orientation();
        option.text = info.Title;
        option.textAlignment = info.Alignment;
        option.iconAlignment = Qt::AlignVCenter;
        const bool sorted = header->isSortIndicatorShown() && header->sortIndicatorSection() == logical;
        if(sorted) {
            option.sortIndicator = header->sortIndicatorOrder() == Qt::AscendingOrder ? QStyleOptionHeader::SortDown : QStyleOptionHeader::SortUp;
        }
        info.Label = header->style()->subElementRect(QStyle::SE_HeaderLabel, &option, header);
        info.TextW = fm.horizontalAdvance(info.Title);
        const int padding = size - info.Label.width() + (sortable && !sorted ? sortRoom : 0);
        info.Need1 = info.TextW + padding;
        info.Need2 = info.Need1;
        const QStringList words = info.Title.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for(int i = 1; i < words.size(); ++i) {
            const int first = fm.horizontalAdvance(words.mid(0, i).join(QLatin1Char(' ')));
            const int second = fm.horizontalAdvance(words.mid(i).join(QLatin1Char(' ')));
            info.Need2 = qMin(info.Need2, qMax(first, second) + padding);
        }
        if(!info.Title.isEmpty()) {
            if((int(info.Alignment) & Qt::TextWordWrap) != 0 && words.size() > 1) {
                const QRect bound = fm.boundingRect(QRect(0, 0, qMax(1, info.Label.width()), 100000), Qt::TextWordWrap, info.Title);
                const int line = qMax(1, fm.lineSpacing());
                info.Lines = qMax(1, (bound.height() + fm.leading()) / line);
                const int room = qMax(1, (info.Label.height() + fm.leading()) / line);
                info.Elided = info.Lines > room || bound.width() > info.Label.width();
            } else {
                info.Elided = info.TextW > info.Label.width();
            }
        }
        info.NeedSource = QStringLiteral("estimate");
        if(info.Published.contains(QStringLiteral("need1"))) {
            info.Need1 = info.Published.value(QStringLiteral("need1")).toInt();
            info.Need2 = info.Published.value(QStringLiteral("need2")).toInt(info.Need1);
            info.NeedSource = QStringLiteral("layout");
        }
        if(info.Published.contains(QStringLiteral("lines"))) {
            info.Lines = info.Published.value(QStringLiteral("lines")).toInt();
        }
        result.append(info);
    }
    return result;
}

// Spec B 6.1 summary of a table, in the flags and as "table" in the JSON: viewport width, header length, scroll ranges,
// header lines, the row action pane reserve (pane= of the table's a_uiState, published by the column layout).
void addTableSummary(QAbstractItemView* view, UiNode& node, QStringList& flags)
{
    QHeaderView* header = horizontalHeaderOf(view);
    if(header == nullptr || view->model() == nullptr) {
        return;
    }
    int lines = 0;
    if(header->isVisible()) {
        lines = 1;
        for(const auto& info : sectionInfos(header)) {
            lines = qMax(lines, info.Lines);
        }
    }
    const int pane = uiStateValue(view->property("a_uiState").toString(), QStringLiteral("pane")).toInt();
    const int vw = view->viewport()->width();
    const int length = header->length();
    const int hscroll = view->horizontalScrollBar()->maximum();
    const int vscroll = view->verticalScrollBar()->maximum() > 0 ? 1 : 0;
    node.Extra.insert(QStringLiteral("table"), QJsonObject{
        { QStringLiteral("vw"), vw }, { QStringLiteral("len"), length }, { QStringLiteral("hscroll"), hscroll },
        { QStringLiteral("vscroll"), vscroll }, { QStringLiteral("hdrLines"), lines }, { QStringLiteral("pane"), pane },
        { QStringLiteral("rows"), view->model()->rowCount(view->rootIndex()) },
    });
    flags.append(QStringLiteral("vw=%1 len=%2 hscroll=%3 vscroll=%4 hdrLines=%5 pane=%6").arg(vw).arg(length).arg(hscroll).arg(vscroll).arg(lines).arg(pane));
}

void addWidgetExtras(QWidget* widget, UiNode& node, QStringList& flags)
{
    const QJsonObject props = objectProps(widget);
    if(!props.isEmpty()) {
        node.Extra.insert(QStringLiteral("props"), props);
    }
    const QJsonArray bases = classBases(widget);
    if(!bases.isEmpty()) {
        node.Extra.insert(QStringLiteral("bases"), bases);
    }
    node.Extra.insert(QStringLiteral("minW"), effectiveMinimumWidth(widget));
    // r5 (A1): the painted box of a Filled field tile (a Compact tile sits centred in a taller row: 30 in 32)
    if(auto* tile = qobject_cast<WidgetsFieldTileBase*>(widget)) {
        const QRect box = tile->boxRect();
        if(box.isValid()) {
            node.Extra.insert(QStringLiteral("boxRect"), rectArray(box.translated(node.Rect.topLeft())));
        }
    }
    node.Extra.insert(QStringLiteral("hintW"), widget->sizeHint().width());
    const TextMetrics metrics = widgetTextMetrics(widget);
    // a_elided: the widget's own state (ElidedLabel of the card header, spec C 2.3) wins over the measurement.
    const QVariant elidedState = widget->property("a_elided");
    const bool elided = elidedState.isValid() ? elidedState.toBool() : metrics.Elided;
    if(metrics.Valid) {
        node.Extra.insert(QStringLiteral("textW"), metrics.TextW);
        node.Extra.insert(QStringLiteral("textAvail"), metrics.Avail);
        node.Extra.insert(QStringLiteral("textFits"), metrics.Fits);
        node.Extra.insert(QStringLiteral("baseline"), node.Rect.y() + metrics.Baseline);
    }
    if(metrics.Valid || elidedState.isValid()) {
        node.Extra.insert(QStringLiteral("elided"), elided);
    }
    // Spec C 6: the header and chart state in the flags (compact=N, elided=0|1, a_uiState as published).
    const QVariant compact = widget->property("a_compact");
    if(compact.isValid()) {
        flags.append(QStringLiteral("compact=%1").arg(compact.toInt()));
    }
    if(elidedState.isValid()) {
        flags.append(elided ? QStringLiteral("elided=1") : QStringLiteral("elided=0"));
    } else if(elided) {
        flags.append(QStringLiteral("elided"));
    }
    const QString uiState = widget->property("a_uiState").toString();
    if(!uiState.isEmpty()) {
        flags.append(uiState);
    }
    if(auto* view = qobject_cast<QAbstractItemView*>(widget); view != nullptr && qobject_cast<QHeaderView*>(widget) == nullptr) {
        addTableSummary(view, node, flags);
    }
}

bool hasDecoration(const QVariant& decoration)
{
    if(!decoration.isValid() || decoration.isNull()) {
        return false;
    }
    switch(decoration.userType()) {
    case QMetaType::QIcon:
        return !qvariant_cast<QIcon>(decoration).isNull();
    case QMetaType::QPixmap:
        return !qvariant_cast<QPixmap>(decoration).isNull();
    case QMetaType::QImage:
        return !qvariant_cast<QImage>(decoration).isNull();
    default:
        return true; // a color
    }
}

// QStyledItemDelegate::initStyleOption is protected: its member pointer through a using-declaration (a pointer to the base
// member, called with virtual dispatch on the real delegate), no object of this type is ever made.
struct DelegateOptionAccess : QStyledItemDelegate
{
    using QStyledItemDelegate::initStyleOption;
};

// The option a QStyledItemDelegate paints the cell with (QAbstractItemView::viewOptions and initStyleOption are protected).
QStyleOptionViewItem itemOption(QAbstractItemView* view, const QModelIndex& index, const QRect& rect)
{
    QStyleOptionViewItem option;
    option.initFrom(view);
    option.widget = view;
    option.rect = rect;
    option.index = index;
    const QVariant font = index.data(Qt::FontRole);
    option.font = font.isValid() ? qvariant_cast<QFont>(font).resolve(view->font()) : view->font();
    option.fontMetrics = QFontMetrics(option.font);
    const QVariant alignment = index.data(Qt::TextAlignmentRole);
    // the same rule as the delegate (delegates.cpp): an explicit model alignment wins, otherwise the column kind decides
    option.displayAlignment = alignment.isValid() ? Qt::Alignment(alignment.toInt())
                                                  : WidgetsColumnKinds::Alignment(WidgetsColumnKinds::ForIndex(view, index).Kind);
    option.textElideMode = view->textElideMode();
    option.decorationPosition = QStyleOptionViewItem::Left;
    option.decorationAlignment = Qt::AlignCenter;
    const int icon = view->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, view);
    option.decorationSize = view->iconSize().isValid() ? view->iconSize() : QSize(icon, icon);
    if(auto* table = qobject_cast<QTableView*>(view); table != nullptr && table->wordWrap()) {
        option.features |= QStyleOptionViewItem::WrapText;
    }
    const QVariant value = index.data(Qt::DisplayRole);
    if(value.isValid() && !value.isNull()) {
        option.features |= QStyleOptionViewItem::HasDisplay;
        auto* delegate = qobject_cast<QStyledItemDelegate*>(view->itemDelegate(index));
        option.text = delegate != nullptr ? delegate->displayText(value, view->locale()) : value.toString();
    }
    const QVariant decoration = index.data(Qt::DecorationRole);
    if(hasDecoration(decoration)) {
        option.features |= QStyleOptionViewItem::HasDecoration;
        if(decoration.userType() == QMetaType::QIcon) {
            option.icon = qvariant_cast<QIcon>(decoration);
            option.decorationSize = option.icon.actualSize(option.decorationSize, QIcon::Normal, QIcon::Off);
        } else if(decoration.userType() == QMetaType::QPixmap) {
            const QPixmap pixmap = qvariant_cast<QPixmap>(decoration);
            option.decorationSize = pixmap.size() / pixmap.devicePixelRatio();
        } else if(decoration.userType() == QMetaType::QImage) {
            const QImage image = qvariant_cast<QImage>(decoration);
            option.decorationSize = image.size() / image.devicePixelRatio();
        }
    }
    const QVariant check = index.data(Qt::CheckStateRole);
    if(check.isValid()) {
        option.features |= QStyleOptionViewItem::HasCheckIndicator;
        option.checkState = static_cast<Qt::CheckState>(check.toInt());
    }
    // r5 (B-A8): finish with the delegate's own initStyleOption, as its paint does. QStyledItemDelegateBase adds the Number
    // right padding there (an empty decoration at the right, delegates.cpp: the number ends 16 px before the cell edge);
    // without it the dumped text rect ended 8 px from the edge. The roles read above stay as the base of the option.
    if(auto* delegate = qobject_cast<QStyledItemDelegate*>(view->itemDelegate(index))) {
        void (QStyledItemDelegate::*init)(QStyleOptionViewItem*, const QModelIndex&) const = &DelegateOptionAccess::initStyleOption;
        (delegate->*init)(&option, index);
    }
    return option;
}

// Spec B 6.1 cell data: the drawn text rectangle and its fit (elided), the text edges (alignment checks A8), and "clip"
// when the decoration or the check box does not fit the content rect of the cell (control columns, A6).
void addItemMetrics(QAbstractItemView* view, const QModelIndex& index, const QRect& rect, const QString& kind, const QPoint& offset,
                    bool detail, UiNode& node, QStringList& flags)
{
    const QStyleOptionViewItem option = itemOption(view, index, rect);
    QStyle* style = view->style();
    node.Extra.insert(QStringLiteral("cellRect"), rectArray(rect.translated(offset)));
    if(!kind.isEmpty()) {
        node.Extra.insert(QStringLiteral("colKind"), kind);
    }
    node.Extra.insert(QStringLiteral("align"), alignmentName(option.displayAlignment));
    int textW = 0;
    int avail = 0;
    if((option.features & QStyleOptionViewItem::HasDisplay) && !option.text.isEmpty()) {
        const QRect textRect = style->subElementRect(QStyle::SE_ItemViewItemText, &option, view);
        const int margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, view) + 1; // QCommonStyle::viewItemDrawText
        const QRect drawn = textRect.adjusted(margin, 0, -margin, 0);
        textW = option.fontMetrics.horizontalAdvance(option.text);
        avail = drawn.width();
        const int shown = qMin(textW, avail);
        int left = drawn.left();
        if(option.displayAlignment & Qt::AlignRight) {
            left = drawn.right() + 1 - shown;
        } else if(option.displayAlignment & Qt::AlignHCenter) {
            left = drawn.left() + (avail - shown) / 2;
        }
        const bool elided = textW > avail;
        node.Extra.insert(QStringLiteral("textW"), textW);
        node.Extra.insert(QStringLiteral("textAvail"), avail);
        node.Extra.insert(QStringLiteral("textRect"), rectArray(drawn.translated(offset)));
        node.Extra.insert(QStringLiteral("textLeft"), left + offset.x());
        node.Extra.insert(QStringLiteral("textRight"), left + shown + offset.x());
        node.Extra.insert(QStringLiteral("elided"), elided);
        if(elided) {
            flags.append(QStringLiteral("elided"));
        }
    }
    // The content rect: the text rect of the same cell without decoration and check box (the ::item padding removed).
    QStyleOptionViewItem bare = option;
    bare.features = QStyleOptionViewItem::HasDisplay;
    bare.text.clear();
    bare.icon = QIcon();
    QRect content = style->subElementRect(QStyle::SE_ItemViewItemText, &bare, view);
    if(!content.isValid()) {
        content = rect.adjusted(1, 0, -1, 0);
    }
    bool clip = false;
    if(option.features & QStyleOptionViewItem::HasDecoration) {
        const QRect decoration = style->subElementRect(QStyle::SE_ItemViewItemDecoration, &option, view);
        node.Extra.insert(QStringLiteral("decorationRect"), rectArray(decoration.translated(offset)));
        clip = clip || !content.contains(decoration) || decoration.width() < option.decorationSize.width();
    }
    if(option.features & QStyleOptionViewItem::HasCheckIndicator) {
        const QRect check = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &option, view);
        node.Extra.insert(QStringLiteral("checkRect"), rectArray(check.translated(offset)));
        clip = clip || !content.contains(check);
    }
    node.Extra.insert(QStringLiteral("clip"), clip);
    if(clip) {
        flags.append(QStringLiteral("clip"));
    }
    if(detail) {
        flags.append(QStringLiteral("kind=%1 textW=%2 textRect=%3").arg(kind.isEmpty() ? QStringLiteral("-") : kind).arg(textW).arg(avail));
    }
}

void collectQuickItems(QObject* object, const QPoint& offset, int depth, QList<UiNode>& nodes, int& budget, const QRect& clip)
{
#ifdef QT_QUICKWIDGETS_LIB
    auto* item = qobject_cast<QQuickItem*>(object);
    if(item == nullptr || budget <= 0) {
        return;
    }
    if(!item->isVisible() || item->opacity() <= 0.0) {
        return;
    }
    const QString text = plainText(item->property("text").toString());
    if(item->width() > 0 && item->height() > 0 && (!text.isEmpty() || !item->objectName().isEmpty())) {
        QString className = QString::fromLatin1(item->metaObject()->className());
        className = className.section(QStringLiteral("_QMLTYPE_"), 0, 0).section(QStringLiteral("_QML_"), 0, 0);
        if(className.startsWith(QStringLiteral("QQuick"))) {
            className = className.mid(6);
        }
        const QRectF scene = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
        UiNode node;
        node.Depth = depth;
        node.Kind = QStringLiteral("qml");
        node.ClassName = className;
        node.ObjectName = item->objectName();
        node.Text = text;
        node.Rect = scene.toAlignedRect().translated(offset);
        node.Visible = node.Rect.intersected(clip);
        node.HasVisible = true;
        const QJsonObject props = objectProps(item);
        if(!props.isEmpty()) {
            node.Extra.insert(QStringLiteral("props"), props);
        }
        const QJsonArray bases = classBases(item);
        if(!bases.isEmpty()) {
            node.Extra.insert(QStringLiteral("bases"), bases);
        }
        if(item->baselineOffset() != 0.0) {
            node.Extra.insert(QStringLiteral("baseline"), qRound(item->mapToScene(QPointF(0, item->baselineOffset())).y()) + offset.y());
        }
        // QML TextInput / TextField (StringField, MeasurementField): the item spans the whole tile and holds the value, so
        // export where the value text is drawn: the cursor rectangle at position 0 (padding, alignment and scroll applied)
        // and the content size (spec A 5.1 item 9, CR4-05).
        if(item->inherits("QQuickTextInput")) {
            QRectF cursor;
            if(QMetaObject::invokeMethod(item, "positionToRectangle", Qt::DirectConnection, Q_RETURN_ARG(QRectF, cursor), Q_ARG(int, 0))) {
                const qreal contentW = item->property("contentWidth").toReal();
                const qreal contentH = qMax(item->property("contentHeight").toReal(), cursor.height());
                // r5: positionToRectangle does not include the padding here (textLeft came out as the item x): add leftPadding /
                // topPadding of the TextInput / TextField explicitly
                const qreal padX = item->property("leftPadding").toReal();
                const qreal padY = item->property("topPadding").toReal();
                const QRect textRect = item->mapRectToScene(QRectF(padX + cursor.x(), padY + cursor.y(), contentW, contentH)).toAlignedRect().translated(offset);
                node.Extra.insert(QStringLiteral("textRect"), QJsonArray{ textRect.x(), textRect.y(), textRect.width(), textRect.height() });
                node.Extra.insert(QStringLiteral("textLeft"), textRect.x());
                node.Extra.insert(QStringLiteral("textW"), qCeil(contentW));
            }
        }
        // QML Text: truncated = elided by its elide mode (the QML tiles of spec A 5.1 item 9).
        const QVariant truncated = item->property("truncated");
        if(truncated.isValid()) {
            const QVariant contentWidth = item->property("contentWidth");
            node.Extra.insert(QStringLiteral("elided"), truncated.toBool());
            if(contentWidth.isValid()) {
                node.Extra.insert(QStringLiteral("textW"), qCeil(contentWidth.toDouble()));
                node.Extra.insert(QStringLiteral("textFits"), !truncated.toBool() && contentWidth.toDouble() <= item->width() + 0.5);
            }
            if(truncated.toBool()) {
                node.Flags = QStringLiteral("elided");
            }
        }
        nodes.append(node);
        --budget;
    }
    for(auto* child : item->childItems()) {
        collectQuickItems(child, offset, depth + 1, nodes, budget, clip);
    }
#else
    Q_UNUSED(object) Q_UNUSED(offset) Q_UNUSED(depth) Q_UNUSED(nodes) Q_UNUSED(budget) Q_UNUSED(clip)
#endif
}

void collectViewItems(QAbstractItemView* view, QWidget* top, int depth, QList<UiNode>& nodes, int maxItems, const QRect& clip, bool detail)
{
    auto* model = view->model();
    if(model == nullptr) {
        return;
    }
    QWidget* viewport = view->viewport();
    const QRect visible = viewport->rect();
    const QPoint offset = viewport->mapTo(top, QPoint(0, 0));
    QHash<int, QString> kinds;
    if(QHeaderView* header = horizontalHeaderOf(view)) {
        for(const auto& info : sectionInfos(header)) {
            kinds.insert(info.Logical, info.Kind);
        }
    }
    int count = 0;
    auto add = [&](const QModelIndex& index) {
        const QRect rect = view->visualRect(index);
        if(!rect.isValid() || !rect.intersects(visible)) {
            return;
        }
        QString text = plainText(index.data(Qt::DisplayRole).toString());
        if(text.isEmpty()) {
            text = plainText(index.data(Qt::ToolTipRole).toString());
        }
        // A cell with only a decoration or a check box (drag handle, color, default flag) only for the column checks.
        if(text.isEmpty() && (!detail || (!hasDecoration(index.data(Qt::DecorationRole)) && !index.data(Qt::CheckStateRole).isValid()))) {
            return;
        }
        UiNode node;
        node.Depth = depth;
        node.Kind = QStringLiteral("item");
        node.ClassName = QStringLiteral("r%1c%2").arg(index.row()).arg(index.column());
        node.Text = text;
        node.Rect = QRect(offset + rect.intersected(visible).topLeft(), rect.intersected(visible).size());
        node.Visible = node.Rect.intersected(clip);
        node.HasVisible = true;
        QStringList flags;
        if(view->selectionModel() != nullptr && view->selectionModel()->isSelected(index)) {
            flags.append(QStringLiteral("selected"));
        }
        addItemMetrics(view, index, rect, kinds.value(index.column()), offset, detail, node, flags);
        node.Flags = flags.join(QLatin1Char(' '));
        nodes.append(node);
        ++count;
    };
    const int maxColumns = 40;
    if(auto* tree = qobject_cast<QTreeView*>(view)) {
        QModelIndex index = tree->indexAt(QPoint(visible.left() + 1, visible.top() + 1));
        index = index.sibling(index.row(), 0);
        while(index.isValid() && count < maxItems) {
            if(tree->visualRect(index).top() > visible.bottom()) {
                break;
            }
            const int columns = qMin(model->columnCount(index.parent()), maxColumns);
            for(int column = 0; column < columns; ++column) {
                if(!tree->isColumnHidden(column)) {
                    add(index.sibling(index.row(), column));
                }
            }
            index = tree->indexBelow(index);
        }
        return;
    }
    const QModelIndex root = view->rootIndex();
    const int rows = model->rowCount(root);
    const int columns = qMin(model->columnCount(root), maxColumns);
    const QModelIndex first = view->indexAt(QPoint(visible.left() + 1, visible.top() + 1));
    for(int row = first.isValid() ? first.row() : 0; row < rows && count < maxItems; ++row) {
        bool below = true;
        for(int column = 0; column < columns; ++column) {
            const QModelIndex index = model->index(row, column, root);
            const QRect rect = view->visualRect(index);
            if(rect.isValid() && rect.top() <= visible.bottom()) {
                below = false;
            }
            add(index);
        }
        if(below && row > (first.isValid() ? first.row() : 0) + 1) {
            break;
        }
    }
}

void collectHeader(QHeaderView* header, QWidget* top, int depth, QList<UiNode>& nodes, const QRect& clip, bool detail)
{
    QWidget* viewport = header->viewport();
    const QRect visible = viewport->rect();
    const QPoint offset = viewport->mapTo(top, QPoint(0, 0));
    for(const auto& info : sectionInfos(header)) {
        if(!info.Rect.intersects(visible)) {
            continue;
        }
        // Sections without a title (control columns: drag handle, check, color) only for the column checks (spec B 6.1).
        if(info.Title.isEmpty() && (!detail || header->orientation() != Qt::Horizontal)) {
            continue;
        }
        UiNode node;
        node.Depth = depth;
        node.Kind = QStringLiteral("section");
        node.ClassName = QString::number(info.Logical);
        node.Text = info.Title;
        node.Rect = QRect(offset + info.Rect.intersected(visible).topLeft(), info.Rect.intersected(visible).size());
        node.Visible = node.Rect.intersected(clip);
        node.HasVisible = true;
        for(auto it = info.Published.constBegin(); it != info.Published.constEnd(); ++it) {
            node.Extra.insert(it.key(), it.value()); // user=, want= ... of the column layout
        }
        node.Extra.insert(QStringLiteral("logical"), info.Logical);
        node.Extra.insert(QStringLiteral("sectionRect"), rectArray(info.Rect.translated(offset)));
        node.Extra.insert(QStringLiteral("labelRect"), rectArray(info.Label.translated(offset)));
        node.Extra.insert(QStringLiteral("align"), alignmentName(info.Alignment));
        node.Extra.insert(QStringLiteral("textW"), info.TextW);
        node.Extra.insert(QStringLiteral("textAvail"), info.Label.width());
        node.Extra.insert(QStringLiteral("textFits"), !info.Elided);
        node.Extra.insert(QStringLiteral("elided"), info.Elided);
        node.Extra.insert(QStringLiteral("need1"), info.Need1);
        node.Extra.insert(QStringLiteral("need2"), info.Need2);
        node.Extra.insert(QStringLiteral("needSource"), info.NeedSource);
        node.Extra.insert(QStringLiteral("lines"), info.Lines);
        QStringList flags;
        if(!info.Kind.isEmpty()) {
            node.Extra.insert(QStringLiteral("colKind"), info.Kind);
            node.Extra.insert(QStringLiteral("kindSource"), info.KindSource);
        }
        if(info.Elided) {
            flags.append(QStringLiteral("elided"));
        }
        if(detail && header->orientation() == Qt::Horizontal) {
            flags.append(QStringLiteral("kind=%1 need1=%2 need2=%3 lines=%4").arg(info.Kind).arg(info.Need1).arg(info.Need2).arg(info.Lines));
            if(info.Published.contains(QStringLiteral("user"))) {
                flags.append(QStringLiteral("user=%1").arg(info.Published.value(QStringLiteral("user")).toInt()));
            }
        }
        node.Flags = flags.join(QLatin1Char(' '));
        nodes.append(node);
    }
}

void collectWidget(QWidget* widget, QWidget* top, int depth, int maxDepth, QList<UiNode>& nodes, int maxItems, const QRect& clip, bool detail)
{
    if(!widget->isVisible() || widget->width() <= 0 || widget->height() <= 0) {
        return;
    }
    UiNode node;
    node.Depth = depth;
    node.Kind = QStringLiteral("widget");
    node.ClassName = QString::fromLatin1(widget->metaObject()->className());
    node.ObjectName = widget->objectName();
    node.Text = widgetText(widget);
    if(node.Text.isEmpty() && !widget->windowTitle().isEmpty()
       && (widget == top || widget->parentWidget() == nullptr || widget->parentWidget()->windowTitle() != widget->windowTitle())) {
        node.Text = widget->windowTitle();
    }
    node.ToolTip = plainText(widget->toolTip());
    node.Rect = QRect(widget->mapTo(top, QPoint(0, 0)), widget->size());
    node.Visible = node.Rect.intersected(clip);
    node.HasVisible = true;
    QStringList flags;
    if(auto* button = qobject_cast<QAbstractButton*>(widget); button != nullptr && button->isCheckable()) {
        flags.append(button->isChecked() ? QStringLiteral("checked") : QStringLiteral("unchecked"));
    }
    if(!widget->isEnabled()) {
        flags.append(QStringLiteral("disabled"));
    }
    if(widget->hasFocus()) {
        flags.append(QStringLiteral("focus"));
    }
    if(qobject_cast<QAbstractButton*>(widget) != nullptr && widget->testAttribute(Qt::WA_UnderMouse)) {
        flags.append(QStringLiteral("hover"));
    }
    addWidgetExtras(widget, node, flags);
    node.Flags = flags.join(QLatin1Char(' '));
    nodes.append(node);

    if(auto* tabBar = qobject_cast<QTabBar*>(widget)) {
        for(int i = 0; i < tabBar->count(); ++i) {
            if(!tabBar->isTabVisible(i)) {
                continue;
            }
            UiNode tab;
            tab.Depth = depth + 1;
            tab.Kind = QStringLiteral("tab");
            tab.ClassName = QString::number(i);
            tab.Text = plainText(tabBar->tabText(i));
            tab.ToolTip = plainText(tabBar->tabToolTip(i));
            tab.Rect = QRect(tabBar->mapTo(top, tabBar->tabRect(i).topLeft()), tabBar->tabRect(i).size());
            tab.Flags = i == tabBar->currentIndex() ? QStringLiteral("current") : QString();
            tab.Visible = tab.Rect.intersected(node.Visible);
            tab.HasVisible = true;
            nodes.append(tab);
        }
    }
    if(auto* menu = qobject_cast<QMenu*>(widget)) {
        // Menu items are actions, not widgets (QWidgetAction widgets are children and come below).
        for(auto* action : menu->actions()) {
            if(!action->isVisible() || action->isSeparator() || qobject_cast<QWidgetAction*>(action) != nullptr) {
                continue;
            }
            const QRect geometry = menu->actionGeometry(action);
            if(geometry.isEmpty()) {
                continue;
            }
            UiNode item;
            item.Depth = depth + 1;
            item.Kind = QStringLiteral("action");
            item.ClassName = action->menu() != nullptr ? QStringLiteral("submenu") : QStringLiteral("QAction");
            item.ObjectName = action->objectName();
            item.Text = plainText(action->text()).remove(QLatin1Char('&'));
            item.ToolTip = action->toolTip() != action->text() ? plainText(action->toolTip()) : QString();
            item.Rect = QRect(menu->mapTo(top, geometry.topLeft()), geometry.size());
            QStringList itemFlags;
            if(action->isCheckable()) {
                itemFlags.append(action->isChecked() ? QStringLiteral("checked") : QStringLiteral("unchecked"));
            }
            if(!action->isEnabled()) {
                itemFlags.append(QStringLiteral("disabled"));
            }
            if(menu->activeAction() == action) {
                itemFlags.append(QStringLiteral("active"));
            }
            item.Flags = itemFlags.join(QLatin1Char(' '));
            item.Visible = item.Rect.intersected(node.Visible);
            item.HasVisible = true;
            nodes.append(item);
        }
    }
    if(auto* header = qobject_cast<QHeaderView*>(widget)) {
        collectHeader(header, top, depth + 1, nodes, node.Visible, detail);
    } else if(auto* view = qobject_cast<QAbstractItemView*>(widget)) {
        collectViewItems(view, top, depth + 1, nodes, maxItems, node.Visible, detail);
    }
#ifdef QT_QUICKWIDGETS_LIB
    if(auto* quick = qobject_cast<QQuickWidget*>(widget); quick != nullptr && quick->rootObject() != nullptr) {
        int budget = maxItems;
        collectQuickItems(quick->rootObject(), quick->mapTo(top, QPoint(0, 0)), depth + 1, nodes, budget, node.Visible);
    }
#endif
    if(depth >= maxDepth) {
        return;
    }
    for(auto* child : widget->children()) {
        auto* childWidget = qobject_cast<QWidget*>(child);
        if(childWidget != nullptr && !childWidget->isWindow()) {
            collectWidget(childWidget, top, depth + 1, maxDepth, nodes, maxItems, node.Visible, detail);
        }
    }
}

// detail: also the cells without text and the header sections without a title (the column checks of spec B).
QList<UiNode> collectWindow(const UiWindow& window, int maxDepth, int maxItems, bool detail = false)
{
    QList<UiNode> nodes;
    if(window.Widget != nullptr) {
        collectWidget(window.Widget, window.Widget, 0, maxDepth, nodes, maxItems, window.Widget->rect(), detail);
    }
#ifdef QT_QUICKWIDGETS_LIB
    else if(auto* quick = qobject_cast<QQuickWindow*>(window.Window)) {
        int budget = maxItems * 4;
        collectQuickItems(quick->contentItem(), QPoint(0, 0), 0, nodes, budget, QRect(QPoint(0, 0), quick->size()));
    }
#endif
    return nodes;
}

QString rectString(const QRect& rect)
{
    return QStringLiteral("[%1,%2 %3x%4]").arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
}

// New fields only (the protocol stays compatible): visibleRect [x, y, w, h] always, and per node kind the Extra fields:
// props, bases, minW, hintW, textW, textAvail, textFits, elided, baseline (widgets); table (views); logical, colKind,
// kindSource, need1, need2, needSource, lines, sectionRect, labelRect, align (header sections); cellRect, colKind, align,
// textRect, textLeft, textRight, decorationRect, checkRect, clip (view items).
QJsonObject nodeJson(const UiNode& node, const UiWindow& window)
{
    QJsonObject json{
        { QStringLiteral("window"), window.Id() },
        { QStringLiteral("kind"), node.Kind },
        { QStringLiteral("class"), node.ClassName },
        { QStringLiteral("objectName"), node.ObjectName },
        { QStringLiteral("text"), node.Text },
        { QStringLiteral("toolTip"), node.ToolTip },
        { QStringLiteral("x"), node.Rect.x() },
        { QStringLiteral("y"), node.Rect.y() },
        { QStringLiteral("w"), node.Rect.width() },
        { QStringLiteral("h"), node.Rect.height() },
        { QStringLiteral("cx"), node.Rect.center().x() },
        { QStringLiteral("cy"), node.Rect.center().y() },
        { QStringLiteral("flags"), node.Flags },
    };
    json.insert(QStringLiteral("visibleRect"), rectArray(node.HasVisible ? node.Visible : node.Rect));
    for(auto it = node.Extra.constBegin(); it != node.Extra.constEnd(); ++it) {
        json.insert(it.key(), it.value());
    }
    return json;
}

// ---- Screenshots ---------------------------------------------------------------------------------------------------

// Texture-based widgets (QQuickWidget, QOpenGLWidget) keep text antialiased per color channel in their framebuffer:
// color channels above alpha, which GL blending clamps on the screen, but the raster SourceOver of QWidget::grab wraps
// (yellow / cyan fringes around the secondary texts). Clamped to a valid premultiplied image here.
QImage clampedFramebuffer(QImage image)
{
    image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    for(int y = 0; y < image.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for(int x = 0; x < image.width(); ++x) {
            const QRgb pixel = line[x];
            const int alpha = qAlpha(pixel);
            line[x] = qRgba(qMin(qRed(pixel), alpha), qMin(qGreen(pixel), alpha), qMin(qBlue(pixel), alpha), alpha);
        }
    }
    return image;
}

QImage textureWidgetImage(QWidget* widget)
{
#ifdef QT_QUICKWIDGETS_LIB
    if(auto* quick = qobject_cast<QQuickWidget*>(widget)) {
        return clampedFramebuffer(quick->grabFramebuffer());
    }
#endif
    if(auto* gl = qobject_cast<QOpenGLWidget*>(widget)) {
        return clampedFramebuffer(gl->grabFramebuffer());
    }
    return QImage();
}

// QWidget::grab, but each widget painted on its own (children in stacking order, clipped to the ancestors) so that the
// texture-based ones are drawn from their clamped framebuffers.
void paintWidgetTree(QPainter& painter, QWidget* widget, const QPoint& position, const QRect& clip, qreal opacity)
{
    const QRect rect(position, widget->size());
    const QRect visible = clip.intersected(rect);
    if(visible.isEmpty()) {
        return;
    }
    if(auto* effect = qobject_cast<QGraphicsOpacityEffect*>(widget->graphicsEffect()); effect != nullptr && effect->isEnabled()) {
        opacity *= effect->opacity();
    }
    if(opacity <= 0.0) {
        return;
    }
    const QImage texture = textureWidgetImage(widget);
    painter.save();
    painter.setClipRect(visible);
    painter.setOpacity(opacity);
    if(!texture.isNull()) {
        painter.drawImage(rect, texture);
    } else {
        // The window background only for the window: DrawWindowBackground fills any widget with the palette color.
        // QWidget::render puts the top-left of sourceRegion at targetOffset (QWidgetPrivate::render: offset = targetOffset -
        // region.boundingRect().topLeft()): a widget partly above its clip (a chart card scrolled up) was drawn shifted up by its hidden
        // part, its legend and the cards below in place (smoke test p3, Deviation Analysis). The target is the visible part's corner.
        widget->render(&painter, visible.topLeft(), QRegion(visible.translated(-position)),
                       widget->isWindow() ? QWidget::DrawWindowBackground : QWidget::RenderFlags());
    }
    painter.restore();
    for(auto* child : widget->children()) {
        auto* childWidget = qobject_cast<QWidget*>(child);
        if(childWidget == nullptr || childWidget->isWindow() || childWidget->isHidden()) {
            continue;
        }
        paintWidgetTree(painter, childWidget, position + childWidget->pos(), visible, opacity);
    }
}

QImage grabWindow(const UiWindow& window)
{
    if(window.Widget != nullptr) {
        QImage image(window.Widget->size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        paintWidgetTree(painter, window.Widget, QPoint(0, 0), image.rect(), 1.0);
        return image;
    }
#ifdef QT_QUICKWIDGETS_LIB
    if(auto* quick = qobject_cast<QQuickWindow*>(window.Window)) {
        return quick->grabWindow();
    }
#endif
    return QImage();
}

} // namespace

// ---- Server --------------------------------------------------------------------------------------------------------

class WidgetsUiAutomationServer : public QObject
{
public:
    WidgetsUiAutomationServer(QPointer<QWidget>* mainWindow, QObject* parent)
        : QObject(parent)
        , m_mainWindow(mainWindow)
        , m_server(new QLocalServer(this))
    {
        m_server->setSocketOptions(QLocalServer::UserAccessOption);
        QLocalServer::removeServer(WidgetsUiAutomation::ServerName());
        if(!m_server->listen(WidgetsUiAutomation::ServerName())) {
            qWarning() << "WidgetsUiAutomation: cannot listen" << WidgetsUiAutomation::ServerName() << m_server->errorString();
            return;
        }
#ifdef Q_OS_WIN
        // QLocalSocket (Qt 5.15, Windows) completes its reads in APCs, which run only in an alertable wait. A native modal
        // dialog (QFileDialog, QMessageBox::critical from WinAPI) pumps its own non-alertable loop: the pipe would stop
        // answering until the dialog closes and the client would hang. Qt timers still fire inside that loop (WM_TIMER).
        auto* apcPump = new QTimer(this);
        apcPump->setInterval(50);
        QObject::connect(apcPump, &QTimer::timeout, this, []{ SleepEx(0, TRUE); });
        apcPump->start();
#endif
        QObject::connect(m_server, &QLocalServer::newConnection, this, [this]{
            while(auto* socket = m_server->nextPendingConnection()) {
                QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
                QObject::connect(socket, &QLocalSocket::readyRead, this, [this, socket]{ processSocket(socket); });
            }
        });
    }

private:
    void processSocket(QLocalSocket* socket)
    {
        if(m_busy) {
            return; // a nested event loop (wait) is running: the line is read when the current request ends
        }
        m_busy = true;
        QPointer<QLocalSocket> guard(socket);
        while(!guard.isNull() && guard->canReadLine()) {
            const QByteArray line = guard->readLine().trimmed();
            if(line.isEmpty()) {
                continue;
            }
            QJsonParseError error;
            const QJsonDocument document = QJsonDocument::fromJson(line, &error);
            QJsonObject response;
            if(!document.isObject()) {
                response = fail(QStringLiteral("invalid JSON: %1").arg(error.errorString()));
            } else {
                const QJsonObject request = document.object();
                response = handle(request);
                if(request.contains(QStringLiteral("id"))) {
                    response.insert(QStringLiteral("id"), request.value(QStringLiteral("id")));
                }
            }
            if(!guard.isNull()) {
                guard->write(QJsonDocument(response).toJson(QJsonDocument::Compact) + '\n');
                guard->flush();
            }
            runPending();
        }
        m_busy = false;
    }

    // The queued input of the request, from the event loop: a modal dialog opened by it runs its own loop there, and the
    // socket of the client is served inside it (m_busy is already clear then).
    void runPending()
    {
        if(m_pending.isEmpty()) {
            return;
        }
        auto actions = std::move(m_pending);
        m_pending.clear();
        QTimer::singleShot(0, this, [actions]{
            for(const auto& action : actions) {
                action();
            }
        });
    }

    static QJsonObject fail(const QString& message)
    {
        return QJsonObject{ { QStringLiteral("ok"), false }, { QStringLiteral("error"), message } };
    }

    static QJsonObject done(const QJsonValue& result = QJsonValue())
    {
        return QJsonObject{ { QStringLiteral("ok"), true }, { QStringLiteral("result"), result } };
    }

    QWidget* mainWindow() const
    {
        if(!m_mainWindow->isNull()) {
            return m_mainWindow->data();
        }
        QWidget* result = nullptr;
        for(const auto& window : visibleWindows()) {
            if(window.Widget != nullptr && !window.IsPopup()
               && (result == nullptr || window.Widget->width() * window.Widget->height() > result->width() * result->height())) {
                result = window.Widget;
            }
        }
        return result;
    }

    // "main" (default), "active" (popup > modal dialog > active window > main) or an id from "windows".
    UiWindow findWindow(const QJsonObject& request, QString* error) const
    {
        const QString id = request.value(QStringLiteral("window")).toString(QStringLiteral("main"));
        if(id == QLatin1String("main")) {
            return { mainWindow(), nullptr };
        }
        const auto windows = visibleWindows();
        if(id == QLatin1String("active")) {
            if(auto* popup = QApplication::activePopupWidget()) {
                return { popup, nullptr };
            }
            if(auto* modal = QApplication::activeModalWidget()) {
                return { modal, nullptr };
            }
            for(const auto& window : windows) {
                if(window.Window != nullptr && window.IsPopup()) {
                    return window;
                }
            }
            if(auto* active = QApplication::activeWindow()) {
                return { active, nullptr };
            }
            return { mainWindow(), nullptr };
        }
        for(const auto& window : windows) {
            if(window.Id() == id) {
                return window;
            }
        }
        *error = QStringLiteral("window %1 is not visible (see \"windows\")").arg(id);
        return {};
    }

    // A point of the main window can lie on a popup or a dialog over it: the event goes to the window on top, as from a
    // real mouse. Popups first, then the other windows (dialogs), then the given one.
    UiWindow routePoint(const UiWindow& window, QPoint& point) const
    {
        if(window.Widget == nullptr || window.Widget != mainWindow()) {
            return window;
        }
        const QPoint global = window.Geometry().topLeft() + point;
        const auto windows = visibleWindows();
        for(int pass = 0; pass < 2; ++pass) {
            for(const auto& candidate : windows) {
                if(candidate.Widget == window.Widget || candidate.IsPopup() != (pass == 0)) {
                    continue;
                }
                if(candidate.Geometry().contains(global)) {
                    point = global - candidate.Geometry().topLeft();
                    return candidate;
                }
            }
        }
        return window;
    }

    static Qt::MouseButton parseButton(const QString& name)
    {
        if(name == QLatin1String("right")) {
            return Qt::RightButton;
        }
        if(name == QLatin1String("middle")) {
            return Qt::MiddleButton;
        }
        return Qt::LeftButton;
    }

    // "ctrl", "shift", "alt", "meta", combined with + , | or space ("ctrl+shift"), or a JSON array of names.
    static Qt::KeyboardModifiers parseModifiers(const QJsonValue& value)
    {
        QStringList names;
        if(value.isArray()) {
            for(const auto& item : value.toArray()) {
                names.append(item.toString());
            }
        } else {
            QString text = value.toString();
            text.replace(QLatin1Char('+'), QLatin1Char(' ')).replace(QLatin1Char(','), QLatin1Char(' ')).replace(QLatin1Char('|'), QLatin1Char(' '));
            names = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        }
        Qt::KeyboardModifiers modifiers = Qt::NoModifier;
        for(const QString& name : names) {
            const QString lower = name.trimmed().toLower();
            if(lower == QLatin1String("ctrl") || lower == QLatin1String("control")) {
                modifiers |= Qt::ControlModifier;
            } else if(lower == QLatin1String("shift")) {
                modifiers |= Qt::ShiftModifier;
            } else if(lower == QLatin1String("alt")) {
                modifiers |= Qt::AltModifier;
            } else if(lower == QLatin1String("meta") || lower == QLatin1String("win")) {
                modifiers |= Qt::MetaModifier;
            }
        }
        return modifiers;
    }

    // QWindowSystemInterface takes native pixels: with a scale of the screen or of the application (150%) a point of the window
    // was divided by it and the click hit another control.
    static QPointF nativeLocal(const QPoint& local, const QWindow* handle) { return QHighDpi::toNativeLocalPosition(QPointF(local), handle); }
    static QPointF nativeGlobal(const QPoint& global, const QWindow* handle) { return QHighDpi::toNativePixels(QPointF(global), handle); }

    // The modifiers are explicit: QGuiApplication::keyboardModifiers() follows the last input event, so taking it here would
    // repeat the Ctrl of an earlier modified request.
    static void mouse(QWindow* handle, const QPoint& local, const QPoint& global, Qt::MouseButtons state, Qt::MouseButton button, QEvent::Type type,
                      Qt::KeyboardModifiers modifiers)
    {
        QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(handle, nativeLocal(local, handle), nativeGlobal(global, handle), state, button, type, modifiers);
    }

    // Input is queued and delivered after the answer is written: a click may open a modal dialog (QDialog::exec), whose
    // event loop would otherwise hold the request open; the next requests are served inside that loop.
    QJsonObject pointerAction(const QJsonObject& request, const QString& action)
    {
        QString error;
        UiWindow window = findWindow(request, &error);
        if(!window.IsValid()) {
            return fail(error);
        }
        QPoint point(request.value(QStringLiteral("x")).toInt(), request.value(QStringLiteral("y")).toInt());
        if(request.value(QStringLiteral("route")).toBool(true)) {
            window = routePoint(window, point);
        }
        QPointer<QWindow> handle = window.Handle();
        if(handle.isNull()) {
            return fail(QStringLiteral("the window has no native handle"));
        }
        const QPoint global = window.Geometry().topLeft() + point;
        const Qt::MouseButton button = parseButton(request.value(QStringLiteral("button")).toString());
        const int clicks = request.value(QStringLiteral("double")).toBool() ? 2 : 1;
        const int dy = request.value(QStringLiteral("dy")).toInt(-120);
        const int dx = request.value(QStringLiteral("dx")).toInt(0);
        // Ctrl + wheel = zoom of a chart on a scrollable page (spec C 2.2): the modifiers go with the events themselves.
        const Qt::KeyboardModifiers modifiers = parseModifiers(request.value(QStringLiteral("modifiers")));
        m_pending.append([this, handle, point, global, action, button, clicks, dx, dy, modifiers]{
            if(handle.isNull()) {
                return;
            }
            // A real pointer leaves the previous window (e.g. the main window when a popup opens): without it the widget clicked
            // last keeps its hover look in later screenshots.
            leavePointerWindow(handle);
            m_pointerWindow = handle;
            QWindowSystemInterface::handleEnterEvent<QWindowSystemInterface::SynchronousDelivery>(handle, nativeLocal(point, handle), nativeGlobal(global, handle));
            mouse(handle, point, global, Qt::NoButton, Qt::NoButton, QEvent::MouseMove, modifiers);
            if(action == QLatin1String("click")) {
                for(int i = 0; i < clicks && !handle.isNull(); ++i) {
                    mouse(handle, point, global, button, button, QEvent::MouseButtonPress, modifiers);
                    if(handle.isNull()) {
                        break; // the window closed on the press
                    }
                    mouse(handle, point, global, Qt::NoButton, button, QEvent::MouseButtonRelease, modifiers);
                }
            } else if(action == QLatin1String("scroll")) {
                QWindowSystemInterface::handleWheelEvent(handle, nativeLocal(point, handle), nativeGlobal(global, handle), QPoint(), QPoint(dx, dy), modifiers);
                QWindowSystemInterface::flushWindowSystemEvents();
            }
            if(modifiers != Qt::NoModifier && !handle.isNull()) {
                // The keys are released, as on a real keyboard: the application modifier state follows this last event.
                mouse(handle, point, global, Qt::NoButton, Qt::NoButton, QEvent::MouseMove, Qt::NoModifier);
            }
        });
        return done(QJsonObject{ { QStringLiteral("window"), window.Id() }, { QStringLiteral("x"), point.x() }, { QStringLiteral("y"), point.y() } });
    }

    // A drag in progress: press, the moves, the release, one event per timer tick (see dragAction).
    struct DragState
    {
        QPointer<QWindow> Handle;
        QPoint Origin; // the window's top-left, global
        QList<QPoint> Path; // window coordinates: Path[0] is the press, the last one the release
        Qt::MouseButton Button = Qt::LeftButton;
        Qt::KeyboardModifiers Modifiers = Qt::NoModifier;
        int Hold = 0;
        int Interval = 0;
        int Next = 0;
    };

    // drag: press at (x1, y1), "steps" moves along the line to (x2, y2) with the button held, release there - a splitter, a
    // resize handle (drawer, spec D 3.5), a slider. The events are spread in time like a real mouse: "hold" ms after the
    // press and before the release, "interval" ms between the moves, so a live resize that coalesces its relayout sees
    // separate moves. The press point is routed like a click (popups / dialogs over the main window); the moves and the
    // release go to the same window (the pressed widget keeps the implicit mouse grab, also outside the window). The answer
    // comes first, with "ms" = the duration of the drag: the client waits it out before the next request.
    QJsonObject dragAction(const QJsonObject& request)
    {
        for(const char* name : { "x1", "y1", "x2", "y2" }) {
            if(!request.value(QLatin1String(name)).isDouble()) {
                return fail(QStringLiteral("drag needs x1, y1, x2, y2 (window coordinates)"));
            }
        }
        QString error;
        UiWindow window = findWindow(request, &error);
        if(!window.IsValid()) {
            return fail(error);
        }
        QPoint start(request.value(QStringLiteral("x1")).toInt(), request.value(QStringLiteral("y1")).toInt());
        const QPoint offset = QPoint(request.value(QStringLiteral("x2")).toInt(), request.value(QStringLiteral("y2")).toInt()) - start;
        if(request.value(QStringLiteral("route")).toBool(true)) {
            window = routePoint(window, start);
        }
        auto state = std::make_shared<DragState>();
        state->Handle = window.Handle();
        if(state->Handle.isNull()) {
            return fail(QStringLiteral("the window has no native handle"));
        }
        state->Origin = window.Geometry().topLeft();
        state->Button = parseButton(request.value(QStringLiteral("button")).toString());
        state->Modifiers = parseModifiers(request.value(QStringLiteral("modifiers")));
        state->Hold = qBound(0, request.value(QStringLiteral("hold")).toInt(50), 2000);
        state->Interval = qBound(0, request.value(QStringLiteral("interval")).toInt(16), 1000);
        const int steps = qBound(1, request.value(QStringLiteral("steps")).toInt(10), 500);
        state->Path.append(start);
        for(int i = 1; i <= steps; ++i) {
            state->Path.append(start + QPoint(qRound(offset.x() * qreal(i) / steps), qRound(offset.y() * qreal(i) / steps)));
        }
        const QPoint end = state->Path.constLast();
        m_pending.append([this, state]{
            if(state->Handle.isNull()) {
                return;
            }
            leavePointerWindow(state->Handle);
            m_pointerWindow = state->Handle;
            const QPoint point = state->Path.constFirst();
            QWindowSystemInterface::handleEnterEvent<QWindowSystemInterface::SynchronousDelivery>(state->Handle, nativeLocal(point, state->Handle), nativeGlobal(state->Origin + point, state->Handle));
            mouse(state->Handle, point, state->Origin + point, Qt::NoButton, Qt::NoButton, QEvent::MouseMove, state->Modifiers);
            if(state->Handle.isNull()) {
                return;
            }
            mouse(state->Handle, point, state->Origin + point, state->Button, state->Button, QEvent::MouseButtonPress, state->Modifiers);
            state->Next = 1;
            QTimer::singleShot(state->Hold, this, [this, state]{ dragStep(state); });
        });
        const int duration = state->Hold + (steps - 1) * state->Interval + state->Hold;
        return done(QJsonObject{ { QStringLiteral("window"), window.Id() },
                                 { QStringLiteral("x1"), start.x() }, { QStringLiteral("y1"), start.y() },
                                 { QStringLiteral("x2"), end.x() }, { QStringLiteral("y2"), end.y() },
                                 { QStringLiteral("steps"), steps }, { QStringLiteral("ms"), duration } });
    }

    // One move of a drag, the release after the last one (after "hold"); stops when the window closed.
    void dragStep(const std::shared_ptr<DragState>& state)
    {
        if(state->Handle.isNull()) {
            return;
        }
        const int last = state->Path.size() - 1;
        if(state->Next > last) {
            const QPoint point = state->Path.constLast();
            mouse(state->Handle, point, state->Origin + point, Qt::NoButton, state->Button, QEvent::MouseButtonRelease, state->Modifiers);
            if(state->Modifiers != Qt::NoModifier && !state->Handle.isNull()) {
                // The keys are released, as on a real keyboard (see pointerAction).
                mouse(state->Handle, point, state->Origin + point, Qt::NoButton, Qt::NoButton, QEvent::MouseMove, Qt::NoModifier);
            }
            return;
        }
        const QPoint point = state->Path.at(state->Next);
        mouse(state->Handle, point, state->Origin + point, state->Button, Qt::NoButton, QEvent::MouseMove, state->Modifiers);
        ++state->Next;
        QTimer::singleShot(state->Next > last ? state->Hold : state->Interval, this, [this, state]{ dragStep(state); });
    }

    void leavePointerWindow(QWindow* next)
    {
        if(!m_pointerWindow.isNull() && m_pointerWindow.data() != next) {
            QWindowSystemInterface::handleLeaveEvent<QWindowSystemInterface::SynchronousDelivery>(m_pointerWindow.data());
        }
        if(next == nullptr) {
            m_pointerWindow.clear();
        }
    }

    QWindow* keyTarget() const
    {
        if(auto* popup = QApplication::activePopupWidget()) {
            return popup->windowHandle();
        }
        if(auto* modal = QApplication::activeModalWidget()) {
            return modal->windowHandle();
        }
        if(auto* focus = QGuiApplication::focusWindow()) {
            return focus;
        }
        auto* main = mainWindow();
        return main != nullptr ? main->windowHandle() : nullptr;
    }

    static void key(QWindow* handle, int key, Qt::KeyboardModifiers modifiers, const QString& text)
    {
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(handle, QEvent::KeyPress, key, modifiers, text);
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(handle, QEvent::KeyRelease, key, modifiers, text);
    }

    QJsonObject keyAction(const QJsonObject& request)
    {
        if(keyTarget() == nullptr) {
            return fail(QStringLiteral("no window for key events"));
        }
        if(request.contains(QStringLiteral("text"))) {
            const QString text = request.value(QStringLiteral("text")).toString();
            m_pending.append([this, text]{
                for(const QChar ch : text) {
                    if(auto* handle = keyTarget()) {
                        key(handle, ch.toUpper().unicode(), ch.isUpper() ? Qt::ShiftModifier : Qt::NoModifier, QString(ch));
                    }
                }
            });
            return done();
        }
        const QKeySequence sequence(request.value(QStringLiteral("keys")).toString());
        if(sequence.isEmpty()) {
            return fail(QStringLiteral("\"keys\" is not a key sequence (e.g. Esc, Return, Ctrl+A, Down)"));
        }
        for(int i = 0; i < sequence.count(); ++i) {
            const int combined = sequence[i];
            const int code = combined & ~int(Qt::KeyboardModifierMask);
            const auto modifiers = Qt::KeyboardModifiers(combined & int(Qt::KeyboardModifierMask));
            QString text;
            if(!(modifiers & (Qt::ControlModifier | Qt::AltModifier)) && code >= 0x20 && code < 0x7f) {
                text = (modifiers & Qt::ShiftModifier) ? QString(QChar(code)) : QString(QChar(code)).toLower();
            } else if(code == Qt::Key_Return || code == Qt::Key_Enter) {
                text = QStringLiteral("\r");
            } else if(code == Qt::Key_Escape) {
                text = QString(QChar(0x1b));
            }
            m_pending.append([this, code, modifiers, text]{
                if(auto* handle = keyTarget()) { // the target of each key anew: Esc may close the popup of the previous one
                    key(handle, code, modifiers, text);
                }
            });
        }
        return done();
    }

    QJsonObject grab(const QJsonObject& request)
    {
        QString error;
        const UiWindow window = findWindow(request, &error);
        if(!window.IsValid()) {
            return fail(error);
        }
        QString file = request.value(QStringLiteral("file")).toString();
        if(file.isEmpty()) {
            return fail(QStringLiteral("\"file\" is required"));
        }
        if(QFileInfo(file).isRelative()) {
            file = QDir::temp().absoluteFilePath(file);
        }
        QCoreApplication::processEvents();
        const QRect base = window.Geometry();
        QImage image(base.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QStringList included;
        {
            QPainter painter(&image);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            auto draw = [&](const UiWindow& source) {
                const QImage shot = grabWindow(source);
                if(shot.isNull()) {
                    return;
                }
                const QRect target(source.Geometry().topLeft() - base.topLeft(), source.Geometry().size());
                // A dimming overlay of a modal dialog is a window with an opacity (QWidget::render ignores it).
                painter.setOpacity(source.Widget != nullptr ? source.Widget->windowOpacity() : source.Window->opacity());
                painter.drawImage(target, shot);
                painter.setOpacity(1.0);
                included.append(source.Id());
            };
            draw(window);
            // Composite: the popups and dialogs of the application over the window, as on the screen. The z-order of top-levels
            // is not known: the larger windows (overlays) first, the popups last.
            if(request.value(QStringLiteral("composite")).toBool(true)) {
                auto windows = visibleWindows();
                windows.erase(std::remove_if(windows.begin(), windows.end(), [&](const UiWindow& other) {
                    return other.Id() == window.Id() || !other.Geometry().intersects(base);
                }), windows.end());
                // Translucent windows (the dimming overlay of a modal dialog) first, then the other windows, the larger first,
                // the popups last.
                const auto rank = [](const UiWindow& w) {
                    const qreal opacity = w.Widget != nullptr ? w.Widget->windowOpacity() : w.Window->opacity();
                    return w.IsPopup() ? 2 : (opacity < 1.0 ? 0 : 1);
                };
                std::stable_sort(windows.begin(), windows.end(), [&rank](const UiWindow& a, const UiWindow& b) {
                    if(rank(a) != rank(b)) {
                        return rank(a) < rank(b);
                    }
                    const auto area = [](const QRect& r) { return qint64(r.width()) * r.height(); };
                    return area(a.Geometry()) > area(b.Geometry());
                });
                for(const auto& other : windows) {
                    draw(other);
                }
            }
        }
        QDir().mkpath(QFileInfo(file).absolutePath());
        if(!image.save(file)) {
            return fail(QStringLiteral("cannot save %1").arg(file));
        }
        return done(QJsonObject{
            { QStringLiteral("file"), QDir::toNativeSeparators(file) },
            { QStringLiteral("width"), image.width() },
            { QStringLiteral("height"), image.height() },
            { QStringLiteral("windows"), QJsonArray::fromStringList(included) },
        });
    }

    // Requests: {"cmd": ..., "id": any (echoed)}. click / click_text / hover / scroll / drag / key are queued: the answer comes first,
    // the input is delivered right after it from the event loop (the client waits for its effect, see "wait" in ui_client).
    //   ping                                   -> pid, server name
    //   windows                                -> visible top-levels: id, class, objectName, title, x, y, w, h (global), popup, main
    //   tree    [window] [depth=40] [items=60] [max_lines=2000] [format=text|json] [detail] [max_nodes=20000]
    //                                          -> text: one visible widget / view item / tab / header section / menu action /
    //                                             QML item a line,
    //                                             "Class#objectName "text" (tooltip) [x,y wxh] flags", window coordinates;
    //                                             flags add elided / clip, compact=N, a_uiState and the table summary
    //                                          -> json: {window, nodes: [the "find" fields + depth + acceptance fields
    //                                             (see nodeJson)], truncated}
    //   find    text [exact=false] [class] [objectName] [kind] [window] [all_windows=true]
    //                                          -> matches (window, kind, class, text, x, y, w, h, cx, cy)
    //   click   x y [window] [button=left|right|middle] [double] [route=true] [modifiers="ctrl+shift"]
    //   click_text text ... (find arguments) [index=0] [button] [double]
    //   hover   x y [window]
    //   scroll  x y [dy=-120] [dx=0] [window] [modifiers="ctrl"]
    //   drag    x1 y1 x2 y2 [steps=10] [interval=16] [hold=50] [window] [button=left] [route=true] [modifiers]
    //                                          -> press at x1,y1, steps moves to x2,y2, release; answer first with
    //                                             window, x1, y1, x2, y2, steps, ms (the duration: wait it out)
    //   key     keys ("Esc", "Return", "Ctrl+A", "Down")  |  text (types the characters)
    //   grab    file [window] [composite=true]  -> PNG of the window with its popups/dialogs over it (logical pixels)
    //   resize  w h                            -> the main window size (the same screenshots on every machine)
    QJsonObject handle(const QJsonObject& request)
    {
        const QString command = request.value(QStringLiteral("cmd")).toString();
        QJsonObject result;
        if(command == QLatin1String("ping")) {
            result = done(QJsonObject{ { QStringLiteral("pid"), QCoreApplication::applicationPid() },
                                      { QStringLiteral("server"), WidgetsUiAutomation::ServerName() } });
        } else if(command == QLatin1String("windows")) {
            QJsonArray list;
            auto* main = mainWindow();
            for(const auto& window : visibleWindows()) {
                const QRect geometry = window.Geometry();
                list.append(QJsonObject{
                    { QStringLiteral("id"), window.Id() },
                    { QStringLiteral("class"), window.ClassName() },
                    { QStringLiteral("objectName"), window.ObjectName() },
                    { QStringLiteral("title"), window.Title() },
                    { QStringLiteral("x"), geometry.x() }, { QStringLiteral("y"), geometry.y() },
                    { QStringLiteral("w"), geometry.width() }, { QStringLiteral("h"), geometry.height() },
                    { QStringLiteral("popup"), window.IsPopup() },
                    { QStringLiteral("minimized"), window.Widget != nullptr && window.Widget->isMinimized() },
                    { QStringLiteral("main"), window.Widget != nullptr && window.Widget == main },
                });
            }
            result = done(list);
        } else if(command == QLatin1String("native")) {
            // Native (non-Qt) dialogs of this process, e.g. the Windows file dialog: input injection cannot reach them.
            QJsonArray list;
            for(const auto& dialog : nativeDialogs()) {
                list.append(dialog);
            }
            result = done(list);
        } else if(command == QLatin1String("dismiss")) {
            // Cancels the native dialogs (all, or the one with "hwnd"): IDCANCEL as if Cancel / Esc was pressed.
            int count = 0;
#ifdef Q_OS_WIN
            const qulonglong only = request.value(QStringLiteral("hwnd")).toString().toULongLong(nullptr, 0);
            for(const auto& dialog : nativeDialogs()) {
                const qulonglong hwnd = dialog.value(QStringLiteral("hwnd")).toString().toULongLong(nullptr, 0);
                if(only == 0 || only == hwnd) {
                    PostMessageW(reinterpret_cast<HWND>(hwnd), WM_COMMAND, IDCANCEL, 0);
                    ++count;
                }
            }
#endif
            result = done(count);
        } else if(command == QLatin1String("tree")) {
            QString error;
            const UiWindow window = findWindow(request, &error);
            if(!window.IsValid()) {
                return fail(error);
            }
            // format=json: the nodes with all their fields for the acceptance checker (audit/tools/uicheck.py, dump by
            // autotests ui_dump.py). detail (default: on for json) adds the cells without text, the untitled header sections
            // and the column data in the text flags.
            const bool json = request.value(QStringLiteral("format")).toString() == QLatin1String("json");
            const bool detail = request.value(QStringLiteral("detail")).toBool(json);
            const auto nodes = collectWindow(window, request.value(QStringLiteral("depth")).toInt(40), request.value(QStringLiteral("items")).toInt(60), detail);
            if(json) {
                const int maxNodes = request.value(QStringLiteral("max_nodes")).toInt(20000);
                QJsonArray list;
                for(const auto& node : nodes) {
                    if(list.size() >= maxNodes) {
                        break;
                    }
                    QJsonObject object = nodeJson(node, window);
                    object.insert(QStringLiteral("depth"), node.Depth);
                    list.append(object);
                }
                const QRect geometry = window.Geometry();
                return done(QJsonObject{
                    { QStringLiteral("window"), QJsonObject{
                        { QStringLiteral("id"), window.Id() },
                        { QStringLiteral("class"), window.ClassName() },
                        { QStringLiteral("objectName"), window.ObjectName() },
                        { QStringLiteral("title"), window.Title() },
                        { QStringLiteral("x"), geometry.x() }, { QStringLiteral("y"), geometry.y() },
                        { QStringLiteral("w"), geometry.width() }, { QStringLiteral("h"), geometry.height() },
                        { QStringLiteral("popup"), window.IsPopup() },
                        { QStringLiteral("main"), window.Widget != nullptr && window.Widget == mainWindow() },
                    } },
                    { QStringLiteral("nodes"), list },
                    { QStringLiteral("truncated"), list.size() < nodes.size() },
                });
            }
            const int maxLines = request.value(QStringLiteral("max_lines")).toInt(2000);
            QStringList lines;
            for(const auto& node : nodes) {
                if(lines.size() >= maxLines) {
                    lines.append(QStringLiteral("... truncated at %1 lines").arg(maxLines));
                    break;
                }
                QString line = QString(node.Depth, QLatin1Char(' '));
                if(node.Kind == QLatin1String("widget") || node.Kind == QLatin1String("qml")) {
                    line += node.Kind == QLatin1String("qml") ? QStringLiteral("qml:") + node.ClassName : node.ClassName;
                    if(!node.ObjectName.isEmpty()) {
                        line += QLatin1Char('#') + node.ObjectName;
                    }
                } else {
                    line += QStringLiteral("- %1 %2").arg(node.Kind, node.ClassName);
                }
                if(!node.Text.isEmpty()) {
                    line += QStringLiteral(" \"%1\"").arg(node.Text.left(80));
                } else if(node.Kind == QLatin1String("section")) {
                    line += QStringLiteral(" \"(control:%1)\"").arg(node.Extra.value(QStringLiteral("colKind")).toString());
                }
                if(!node.ToolTip.isEmpty()) {
                    line += QStringLiteral(" (%1)").arg(node.ToolTip.left(60));
                }
                line += QLatin1Char(' ') + rectString(node.Rect);
                if(!node.Flags.isEmpty()) {
                    line += QLatin1Char(' ') + node.Flags;
                }
                lines.append(line);
            }
            result = done(QStringLiteral("window %1 %2 %3\n").arg(window.Id(), window.ClassName(), rectString(window.Geometry())) + lines.join(QLatin1Char('\n')));
        } else if(command == QLatin1String("find") || command == QLatin1String("click_text")) {
            const QString text = request.value(QStringLiteral("text")).toString();
            const bool exact = request.value(QStringLiteral("exact")).toBool();
            const QString className = request.value(QStringLiteral("class")).toString();
            const QString objectName = request.value(QStringLiteral("objectName")).toString();
            const QString kind = request.value(QStringLiteral("kind")).toString();
            QList<UiWindow> windows;
            if(request.contains(QStringLiteral("window")) || !request.value(QStringLiteral("all_windows")).toBool(true)) {
                QString error;
                const UiWindow window = findWindow(request, &error);
                if(!window.IsValid()) {
                    return fail(error);
                }
                windows.append(window);
            } else {
                // Popups first: a menu item is matched before the text under the menu.
                const auto visible = visibleWindows();
                for(const auto& window : visible) {
                    if(window.IsPopup()) {
                        windows.append(window);
                    }
                }
                for(const auto& window : visible) {
                    if(!window.IsPopup()) {
                        windows.append(window);
                    }
                }
            }
            QJsonArray matches;
            QList<QPair<UiWindow, UiNode>> found;
            for(const auto& window : windows) {
                for(const auto& node : collectWindow(window, 60, 200)) {
                    if(!text.isEmpty()) {
                        const bool hit = exact ? (node.Text.compare(text, Qt::CaseInsensitive) == 0 || node.ToolTip.compare(text, Qt::CaseInsensitive) == 0)
                                               : (node.Text.contains(text, Qt::CaseInsensitive) || node.ToolTip.contains(text, Qt::CaseInsensitive));
                        if(!hit) {
                            continue;
                        }
                    }
                    if((!className.isEmpty() && !node.ClassName.contains(className, Qt::CaseInsensitive))
                       || (!objectName.isEmpty() && node.ObjectName != objectName) || (!kind.isEmpty() && node.Kind != kind)) {
                        continue;
                    }
                    if(text.isEmpty() && className.isEmpty() && objectName.isEmpty() && kind.isEmpty()) {
                        continue;
                    }
                    found.append({ window, node });
                    matches.append(nodeJson(node, window));
                }
            }
            if(command == QLatin1String("find")) {
                result = done(matches);
            } else {
                const int index = request.value(QStringLiteral("index")).toInt(0);
                if(index < 0 || index >= found.size()) {
                    return fail(QStringLiteral("%1 matches for \"%2\", index %3").arg(found.size()).arg(text).arg(index));
                }
                QJsonObject click = request;
                click.insert(QStringLiteral("window"), found[index].first.Id());
                click.insert(QStringLiteral("x"), found[index].second.Rect.center().x());
                click.insert(QStringLiteral("y"), found[index].second.Rect.center().y());
                click.insert(QStringLiteral("route"), false);
                result = pointerAction(click, QStringLiteral("click"));
                if(result.value(QStringLiteral("ok")).toBool()) {
                    result.insert(QStringLiteral("result"), nodeJson(found[index].second, found[index].first));
                    result.insert(QStringLiteral("matches"), found.size());
                }
            }
        } else if(command == QLatin1String("click") || command == QLatin1String("hover") || command == QLatin1String("scroll")) {
            result = pointerAction(request, command);
        } else if(command == QLatin1String("drag")) {
            result = dragAction(request);
        } else if(command == QLatin1String("leave")) {
            // Moves the pointer out of the app: clears hover before a screenshot.
            m_pending.append([this]{ leavePointerWindow(nullptr); });
            result = done(QJsonObject());
        } else if(command == QLatin1String("key")) {
            result = keyAction(request);
        } else if(command == QLatin1String("grab")) {
            result = grab(request);
        } else if(command == QLatin1String("resize")) {
            auto* main = mainWindow();
            if(main == nullptr) {
                return fail(QStringLiteral("no main window"));
            }
            if(main->isMaximized()) {
                main->showNormal();
            }
            main->resize(request.value(QStringLiteral("w")).toInt(main->width()), request.value(QStringLiteral("h")).toInt(main->height()));
            // Keep the window inside the screen: popups are clamped to the screen, so a window sticking out past the edge
            // shows menus shifted away from their buttons in screenshots.
            QRect area;
            if(auto* screen = main->windowHandle() != nullptr ? main->windowHandle()->screen() : QGuiApplication::primaryScreen()) {
                area = screen->availableGeometry();
            }
            QRect frame = main->frameGeometry();
            QPoint topLeft(request.value(QStringLiteral("x")).toInt(frame.x()), request.value(QStringLiteral("y")).toInt(frame.y()));
            if(area.isValid()) {
                topLeft.setX(qBound(area.left(), topLeft.x(), qMax(area.left(), area.right() + 1 - frame.width())));
                topLeft.setY(qBound(area.top(), topLeft.y(), qMax(area.top(), area.bottom() + 1 - frame.height())));
            }
            main->move(topLeft);
            frame = main->frameGeometry();
            result = done(QJsonObject{ { QStringLiteral("w"), main->width() }, { QStringLiteral("h"), main->height() },
                                       { QStringLiteral("x"), frame.x() }, { QStringLiteral("y"), frame.y() },
                                       { QStringLiteral("fits"), !area.isValid() || area.contains(frame) },
                                       { QStringLiteral("screen"), QJsonObject{ { QStringLiteral("x"), area.x() }, { QStringLiteral("y"), area.y() },
                                                                                { QStringLiteral("w"), area.width() }, { QStringLiteral("h"), area.height() } } } });
        } else {
            return fail(QStringLiteral("unknown cmd \"%1\"").arg(command));
        }
        return result; // "wait" is the client's: input is delivered after the answer
    }

    static QList<QJsonObject> nativeDialogs()
    {
        QList<QJsonObject> result;
#ifdef Q_OS_WIN
        EnumWindows([](HWND hwnd, LPARAM data) -> BOOL {
            DWORD pid = 0;
            GetWindowThreadProcessId(hwnd, &pid);
            if(pid != GetCurrentProcessId() || !IsWindowVisible(hwnd)) {
                return TRUE;
            }
            wchar_t className[64] = {};
            GetClassNameW(hwnd, className, 64);
            if(wcscmp(className, L"#32770") != 0) { // the standard dialog class (file dialogs, message boxes)
                return TRUE;
            }
            wchar_t title[256] = {};
            GetWindowTextW(hwnd, title, 256);
            RECT rect = {};
            GetWindowRect(hwnd, &rect);
            reinterpret_cast<QList<QJsonObject>*>(data)->append(QJsonObject{
                { QStringLiteral("hwnd"), QStringLiteral("0x%1").arg(reinterpret_cast<quintptr>(hwnd), 0, 16) },
                { QStringLiteral("title"), QString::fromWCharArray(title) },
                { QStringLiteral("x"), int(rect.left) }, { QStringLiteral("y"), int(rect.top) },
                { QStringLiteral("w"), int(rect.right - rect.left) }, { QStringLiteral("h"), int(rect.bottom - rect.top) },
            });
            return TRUE;
        }, reinterpret_cast<LPARAM>(&result));
#endif
        return result;
    }

    QPointer<QWidget>* m_mainWindow;
    QLocalServer* m_server;
    QList<std::function<void()>> m_pending;
    QPointer<QWindow> m_pointerWindow;
    bool m_busy = false;
};

#endif // WIDGETS_UI_AUTOMATION_ENABLED

WidgetsUiAutomation::WidgetsUiAutomation(QWidget* mainWindow, QObject* parent)
    : QObject(parent)
    , m_mainWindow(mainWindow)
{
#ifdef WIDGETS_UI_AUTOMATION_ENABLED
    new WidgetsUiAutomationServer(&m_mainWindow, this);
#endif
}

WidgetsUiAutomation* WidgetsUiAutomation::StartIfEnabled(QWidget* mainWindow, QObject* parent)
{
#ifdef WIDGETS_UI_AUTOMATION_ENABLED
    // Only on the explicit switch: the pipe lets a local client drive the app and read its texts.
    if(qEnvironmentVariableIsSet("AISPACES_UI_AUTOMATION")) {
        return new WidgetsUiAutomation(mainWindow, parent);
    }
#else
    Q_UNUSED(mainWindow) Q_UNUSED(parent)
#endif
    return nullptr;
}

QString WidgetsUiAutomation::ServerName()
{
    return QStringLiteral("aispaces-ui-%1").arg(QCoreApplication::applicationPid());
}
