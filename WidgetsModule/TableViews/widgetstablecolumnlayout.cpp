#include "widgetstablecolumnlayout.h"

#include <QHeaderView>
#include <QAbstractProxyModel>
#include <QAbstractItemDelegate>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QStyle>
#include <QTimer>
#include <QVariantMap>
#include <QRegularExpression>
#include <QLocale>
#include <QDateTime>
#include <QStandardItemModel>
#include <algorithm>
#include <limits>

#include <QLoggingCategory>

#include "WidgetsModule/TableViews/widgetstableviewbase.h"
#include "WidgetsModule/TableViews/Header/widgetsresizableheaderattachment.h"
#include "WidgetsModule/Delegates/delegates.h"

// Diagnostics of the column layout (foreign resizes G6, Qt resize modes G5, the self-test) in every build, profile included:
// QT_LOGGING_RULES="wps.columnlayout.debug=true" or the environment variable WPS_COLUMN_LOG=1
Q_LOGGING_CATEGORY(WidgetsColumnLayoutLogCategory, "wps.columnlayout", QtWarningMsg)

static const QLoggingCategory& columnLayoutLog()
{
    static const bool initialized = []{
        if(qEnvironmentVariableIsSet("WPS_COLUMN_LOG")) {
            const_cast<QLoggingCategory&>(WidgetsColumnLayoutLogCategory()).setEnabled(QtDebugMsg, true);
        }
        return true;
    }();
    Q_UNUSED(initialized);
    return WidgetsColumnLayoutLogCategory();
}

// ---------------------------------------------------------------------------------------------------------------------------
// WidgetsColumnKinds
// ---------------------------------------------------------------------------------------------------------------------------

bool WidgetsColumnKinds::IsNumberType(int userType)
{
    switch(userType) {
    case QMetaType::Double:
    case QMetaType::Float:
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
    case QMetaType::Short:
    case QMetaType::UShort:
        return true;
    default:
        return false;
    }
}

bool WidgetsColumnKinds::IsDateType(int userType)
{
    return userType == QMetaType::QDate || userType == QMetaType::QDateTime || userType == QMetaType::QTime;
}

QString WidgetsColumnKinds::KindName(WidgetsColumnKind kind)
{
    switch(kind) {
    case WidgetsColumnKind::Auto: return QStringLiteral("Auto");
    case WidgetsColumnKind::Text: return QStringLiteral("Text");
    case WidgetsColumnKind::Number: return QStringLiteral("Number");
    case WidgetsColumnKind::Date: return QStringLiteral("Date");
    case WidgetsColumnKind::Control: return QStringLiteral("Control");
    case WidgetsColumnKind::Record: return QStringLiteral("Record");
    }
    return QString();
}

QString WidgetsColumnKinds::ControlName(WidgetsColumnControl control)
{
    switch(control) {
    case WidgetsColumnControl::None: return QStringLiteral("None");
    case WidgetsColumnControl::DragHandle: return QStringLiteral("DragHandle");
    case WidgetsColumnControl::Check: return QStringLiteral("Check");
    case WidgetsColumnControl::Color: return QStringLiteral("Color");
    case WidgetsColumnControl::Icon: return QStringLiteral("Icon");
    case WidgetsColumnControl::Actions: return QStringLiteral("Actions");
    case WidgetsColumnControl::Index: return QStringLiteral("Index");
    }
    return QString();
}

Qt::Alignment WidgetsColumnKinds::Alignment(WidgetsColumnKind kind)
{
    switch(kind) {
    case WidgetsColumnKind::Number: return Qt::AlignRight | Qt::AlignVCenter;
    case WidgetsColumnKind::Control: return Qt::AlignHCenter | Qt::AlignVCenter;
    default: return Qt::AlignLeft | Qt::AlignVCenter;
    }
}

qint32 WidgetsColumnKinds::ControlWidth(WidgetsColumnControl control, qint32 contentWidth)
{
    // B_columns.md 2.1: the control + the cell paddings 8 / 8
    qint32 content = 16;
    switch(control) {
    case WidgetsColumnControl::DragHandle: content = 16; break;      // the drag icon
    case WidgetsColumnControl::Check: content = 18; break;           // the check box indicator
    case WidgetsColumnControl::Color: content = 12 + 4 + 16; break;  // dot, gap, the picker arrow
    case WidgetsColumnControl::Icon: content = 20; break;            // @cControl.iconSize
    case WidgetsColumnControl::Actions: content = 28; break;         // one 28 px button (Cloud ActionsCell)
    case WidgetsColumnControl::Index: content = 24; break;
    case WidgetsColumnControl::None: content = 16; break;
    }
    if(contentWidth > 0) {
        content = contentWidth;
    }
    const qint32 width = content + ControlPadding;
    return control == WidgetsColumnControl::Index ? qMax(40, width) : width;
}

WidgetsColumnKinds::Resolved WidgetsColumnKinds::Resolve(const QAbstractItemModel* model, qint32 logical, const DescTableViewParams::ColumnParam* spec,
                                                         const QAbstractItemDelegate* delegate, qint32 sampleRows)
{
    Resolved result;
    auto modelControl = [&](Resolved& target) {
        if(model == nullptr) {
            return false;
        }
        const QVariant control = model->headerData(logical, Qt::Horizontal, ColumnControlRole);
        if(!control.isValid() || control.toInt() == qint32(WidgetsColumnControl::None)) {
            return false;
        }
        target.Kind = WidgetsColumnKind::Control;
        target.Control = WidgetsColumnControl(control.toInt());
        const QVariant width = model->headerData(logical, Qt::Horizontal, ColumnControlWidthRole);
        target.ControlContentWidth = width.isValid() ? width.toInt() : -1;
        return true;
    };

    // 1. The view: explicit declarations win
    if(spec != nullptr) {
        if(spec->Control != WidgetsColumnControl::None) {
            result.Kind = WidgetsColumnKind::Control;
            result.Control = spec->Control;
            result.ControlContentWidth = spec->ControlContentWidth;
            return result;
        }
        if(spec->Kind != WidgetsColumnKind::Auto && spec->Kind != WidgetsColumnKind::Control) {
            result.Kind = spec->Kind;
            return result;
        }
        if(spec->Kind == WidgetsColumnKind::Control) {
            // A generic control (SetKind(Control)): the control the model declares, if any
            if(!modelControl(result)) {
                result.Kind = WidgetsColumnKind::Control;
                result.Control = WidgetsColumnControl::None;
            }
            return result;
        }
    }
    if(model == nullptr) {
        return result;
    }
    // 2. The model
    if(modelControl(result)) {
        return result;
    }
    const QVariant kind = model->headerData(logical, Qt::Horizontal, ColumnKindRole);
    if(kind.isValid() && kind.toInt() != qint32(WidgetsColumnKind::Auto)) {
        result.Kind = WidgetsColumnKind(kind.toInt());
        return result;
    }
    // 3. The delegate of the column: a check box, a color dot or a date editor tell the kind
    if(delegate != nullptr) {
        if(dynamic_cast<const DelegatesCheckBox*>(delegate) != nullptr) {
            result.Kind = WidgetsColumnKind::Control;
            result.Control = WidgetsColumnControl::Check;
            return result;
        }
        if(dynamic_cast<const DelegatesColor*>(delegate) != nullptr) {
            result.Kind = WidgetsColumnKind::Control;
            result.Control = WidgetsColumnControl::Color;
            return result;
        }
        if(dynamic_cast<const DelegatesDateTime*>(delegate) != nullptr) {
            result.Kind = WidgetsColumnKind::Date;
            return result;
        }
    }
    // 4. A measurement
    if(model->headerData(logical, Qt::Horizontal, UnitRole).isValid()) {
        result.Kind = WidgetsColumnKind::Number;
        return result;
    }
    // 5. The first values (the append row, empty values and the "-" placeholder skipped). Many models hand numbers and dates
    // as formatted strings ("5136.0000", "04/15/2021 07:34 PM": Targets TVD, Grid Settings, Geo Datums Date - WP4-01), so a
    // string that parses as a number or a date counts as one: all numbers - Number, all dates - Date (Cloud aligns by the value
    // type, useNumericAlignment.ts). A string number needs a decimal separator or a unit in the title ("... (usft)"): a column of
    // plain integers as text ("1", "2") may be names or ids.
    const bool unitTitle = TitleHasUnit(model->headerData(logical, Qt::Horizontal, Qt::DisplayRole).toString());
    const qint32 rows = model->rowCount();
    qint32 sampled = 0;
    qint32 numbers = 0;
    qint32 dates = 0;
    for(qint32 row = 0; row < rows && sampled < sampleRows; ++row) {
        const QModelIndex index = model->index(row, logical);
        if(index.data(LastEditRowRole).toBool()) {
            continue;
        }
        const QVariant value = index.data(Qt::DisplayRole);
        const int type = value.userType();
        if(!value.isValid()) {
            continue;
        }
        if(type == QMetaType::QString) {
            const QString text = value.toString().trimmed();
            if(text.isEmpty() || text == QStringLiteral("-") || text == QString(QChar(0x2014)) || text == QString(QChar(0x2013))) {
                continue;
            }
            ++sampled;
            bool decimal = false;
            if(IsNumberText(text, &decimal) && (decimal || unitTitle)) {
                ++numbers;
            } else if(IsDateText(text)) {
                ++dates;
            }
            continue;
        }
        ++sampled;
        if(IsNumberType(type)) {
            ++numbers;
        } else if(IsDateType(type)) {
            ++dates;
        }
    }
    result.Provisional = sampled == 0;
    if(sampled > 0 && numbers == sampled) {
        result.Kind = WidgetsColumnKind::Number;
    } else if(sampled > 0 && dates == sampled) {
        result.Kind = WidgetsColumnKind::Date;
    } else if(sampled == 0 && unitTitle) {
        // An empty table (Grid Settings before slots exist): a title with a unit is a measurement - right-aligned from the
        // start; resolved again from the values once rows come (Provisional)
        result.Kind = WidgetsColumnKind::Number;
    }
    return result;
}

bool WidgetsColumnKinds::TitleHasUnit(const QString& title)
{
    // "TVD (usft)", "Inc (deg)", "DLS (deg/100usft)", "Well Timezone (UTC, hr)": a short bracket at the end of the title
    static const QRegularExpression unit(QStringLiteral("\\(([^()]{1,16})\\)\\s*$"));
    const auto match = unit.match(title.simplified());
    if(!match.hasMatch()) {
        return false;
    }
    // Not a word in brackets ("Name (optional)", "Offset (Plan)"): a unit is short or has a symbol / digit / slash
    const QString inner = match.captured(1).trimmed();
    if(inner.isEmpty()) {
        return false;
    }
    for(const QChar c : inner) {
        if(!c.isLetter() || c.isUpper()) {
            return true; // a symbol (deg, %, /), a digit or a capital (UTC, MPa)
        }
    }
    return inner.size() <= 5; // usft, ft, m, deg, psi, klbs
}

bool WidgetsColumnKinds::IsNumberText(const QString& text, bool* hasDecimal)
{
    const QLocale locale;
    QString value = text;
    value.remove(locale.groupSeparator());
    if(locale.language() != QLocale::C) {
        value.remove(QLatin1Char(','));
    }
    bool ok = false;
    locale.toDouble(value, &ok);
    if(!ok) {
        QLocale::c().toDouble(value, &ok);
    }
    if(hasDecimal != nullptr) {
        *hasDecimal = ok && (value.contains(locale.decimalPoint()) || value.contains(QLatin1Char('.')) || value.contains(QLatin1Char('e'), Qt::CaseInsensitive));
    }
    return ok;
}

bool WidgetsColumnKinds::IsDateText(const QString& text)
{
    // Only strings that look like a date at all (digits and a date separator) are parsed
    if(text.size() < 6 || text.size() > 32 || !text.at(0).isDigit()) {
        return false;
    }
    const QLocale locale;
    static const QStringList formats{
        QStringLiteral("MM/dd/yyyy hh:mm AP"), QStringLiteral("MM/dd/yyyy h:mm AP"), QStringLiteral("MM/dd/yyyy hh:mm"),
        QStringLiteral("MM/dd/yyyy"), QStringLiteral("M/d/yyyy"), QStringLiteral("dd.MM.yyyy hh:mm"), QStringLiteral("dd.MM.yyyy"),
        QStringLiteral("yyyy-MM-dd hh:mm:ss"), QStringLiteral("yyyy-MM-dd hh:mm"), QStringLiteral("yyyy-MM-dd"),
        QStringLiteral("MMM yyyy"), QStringLiteral("hh:mm AP"), QStringLiteral("hh:mm")
    };
    for(const auto& format : formats) {
        if(QDateTime::fromString(text, format).isValid() || QDate::fromString(text, format).isValid()) {
            return true;
        }
    }
    return locale.toDateTime(text, QLocale::ShortFormat).isValid() || locale.toDate(text, QLocale::ShortFormat).isValid()
           || QDateTime::fromString(text, Qt::ISODate).isValid();
}

WidgetsColumnKinds::Resolved WidgetsColumnKinds::ForIndex(const QWidget* view, const QModelIndex& index)
{
    if(const auto* table = qobject_cast<const WidgetsTableViewBase*>(view)) {
        if(table->model() == index.model()) {
            return table->ResolvedColumnKind(index.column());
        }
    }
    // Another view (a tree, a list): the cheap part only, no sampling per painted item
    Resolved result;
    const auto* model = index.model();
    if(model == nullptr) {
        return result;
    }
    const QVariant control = model->headerData(index.column(), Qt::Horizontal, ColumnControlRole);
    if(control.isValid() && control.toInt() != qint32(WidgetsColumnControl::None)) {
        result.Kind = WidgetsColumnKind::Control;
        result.Control = WidgetsColumnControl(control.toInt());
        return result;
    }
    const QVariant kind = model->headerData(index.column(), Qt::Horizontal, ColumnKindRole);
    if(kind.isValid() && kind.toInt() != qint32(WidgetsColumnKind::Auto)) {
        result.Kind = WidgetsColumnKind(kind.toInt());
        return result;
    }
    if(model->headerData(index.column(), Qt::Horizontal, UnitRole).isValid()) {
        result.Kind = WidgetsColumnKind::Number;
        return result;
    }
    // DR3-15 as before: a decimal value is a number (an int of a tree may be a count or an id: left as text)
    const int type = index.data(Qt::DisplayRole).userType();
    if(type == QMetaType::Double || type == QMetaType::Float) {
        result.Kind = WidgetsColumnKind::Number;
    }
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------------
// The header watcher: the user resize (G7), the double click on a handle, font / style changes of the header
// ---------------------------------------------------------------------------------------------------------------------------

class WidgetsColumnLayoutHeaderWatcher : public QObject
{
    using Super = QObject;
public:
    WidgetsColumnLayoutHeaderWatcher(QHeaderView* header, WidgetsTableViewBase* table)
        : Super(header)
        , m_header(header)
        , m_table(table)
    {
        header->installEventFilter(this);
        header->viewport()->installEventFilter(this);
    }

    std::function<void ()> OnHandlePressed;
    std::function<void ()> OnReleased;
    std::function<void ()> OnStyleChanged;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if(watched == m_header) {
            if(event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
                OnStyleChanged();
            }
        } else if(watched == m_header->viewport()) {
            if(event->type() == QEvent::MouseButtonPress) {
                auto* mouseEvent = static_cast<QMouseEvent*>(event);
                if(mouseEvent->button() == Qt::LeftButton && isOnHandle(mouseEvent->pos())) {
                    OnHandlePressed();
                }
            } else if(event->type() == QEvent::MouseButtonRelease) {
                OnReleased();
            }
        }
        return Super::eventFilter(watched, event);
    }

private:
    // As QHeaderViewPrivate::sectionHandleAt: within PM_HeaderGripMargin of a section edge, an Interactive section
    bool isOnHandle(const QPoint& pos) const
    {
        const qint32 grip = m_header->style()->pixelMetric(QStyle::PM_HeaderGripMargin, nullptr, m_header);
        const qint32 visual = m_header->visualIndexAt(pos.x());
        if(visual < 0) {
            return false;
        }
        const qint32 logical = m_header->logicalIndex(visual);
        const qint32 left = m_header->sectionViewportPosition(logical);
        const qint32 right = left + m_header->sectionSize(logical);
        const bool rightToLeft = m_header->isRightToLeft();
        qint32 handle = -1;
        if((!rightToLeft && pos.x() > right - grip) || (rightToLeft && pos.x() < left + grip)) {
            handle = logical;
        } else if((!rightToLeft && pos.x() < left + grip) || (rightToLeft && pos.x() > right - grip)) {
            for(qint32 previous = visual - 1; previous >= 0; --previous) {
                if(!m_header->isSectionHidden(m_header->logicalIndex(previous))) {
                    handle = m_header->logicalIndex(previous);
                    break;
                }
            }
        }
        return handle >= 0 && m_header->sectionResizeMode(handle) == QHeaderView::Interactive;
    }

    QHeaderView* m_header;
    WidgetsTableViewBase* m_table;
};

// ---------------------------------------------------------------------------------------------------------------------------
// The pure layout
// ---------------------------------------------------------------------------------------------------------------------------

qint32 WidgetsColumnLayout::TwoLineAdvance(const QString& text, const std::function<qint32 (const QString&)>& advance)
{
    if(text.contains(QLatin1Char('\n'))) {
        qint32 width = 0;
        for(const auto& line : text.split(QLatin1Char('\n'))) {
            width = qMax(width, advance(line));
        }
        return width;
    }
    qint32 width = advance(text);
    const QStringList words = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for(qint32 i = 1; i < words.size(); ++i) {
        const qint32 split = qMax(advance(words.mid(0, i).join(QLatin1Char(' '))), advance(words.mid(i).join(QLatin1Char(' '))));
        width = qMin(width, split);
    }
    return width;
}

WidgetsColumnLayoutResult WidgetsColumnLayout::ComputeWidths(const QVector<WidgetsColumnLayoutInput>& columns, qint32 available, qint32 rowPane,
                                                             bool noRecords, WidgetsColumnLayoutMode mode)
{
    WidgetsColumnLayoutResult result;
    const qint32 count = columns.size();
    result.Widths.resize(count);
    if(count == 0) {
        return result;
    }
    auto& widths = result.Widths;
    // The last column on screen: the rightmost visual index (the input is normally in visual order)
    qint32 last = 0;
    for(qint32 i = 1; i < count; ++i) {
        if(columns.at(i).Visual >= columns.at(last).Visual) {
            last = i;
        }
    }
    // The fixed traversal order: by visual index, ties by the input order
    QVector<qint32> visualOrder(count);
    for(qint32 i = 0; i < count; ++i) {
        visualOrder[i] = i;
    }
    std::stable_sort(visualOrder.begin(), visualOrder.end(), [&](qint32 a, qint32 b) { return columns.at(a).Visual < columns.at(b).Visual; });

    if(mode == WidgetsColumnLayoutMode::Transposed) {
        // Every record the same width: the widest, at most RecordCap (B_columns.md 2.1 Record); no shrinking, the table scrolls
        qint32 record = 0;
        for(const auto& column : columns) {
            if(!column.Fixed) {
                record = qMax(record, column.Want);
            }
        }
        record = qMin(record, RecordCap);
        qint64 total = 0;
        for(qint32 i = 0; i < count; ++i) {
            widths[i] = columns.at(i).Fixed ? columns.at(i).Want : record;
            total += widths.at(i);
        }
        result.Overflow = total > available;
        if(result.Overflow) {
            widths[last] += rowPane;
        }
        return result;
    }

    qint64 total = 0;
    for(qint32 i = 0; i < count; ++i) {
        widths[i] = columns.at(i).Want;
        total += widths.at(i);
    }

    // 5. The free width
    auto spreadFree = [&](qint64 freeWidth) {
        if(freeWidth <= 0) {
            return;
        }
        if(noRecords || mode == WidgetsColumnLayoutMode::Fill) {
            // c) Titles only (DR3-07) or Fill: evenly over every non-control column, the rounding remainder to the first
            QVector<qint32> receivers;
            for(const qint32 i : visualOrder) {
                if(!columns.at(i).Fixed && columns.at(i).Kind != WidgetsColumnKind::Control) {
                    receivers.append(i);
                }
            }
            if(receivers.isEmpty()) {
                return;
            }
            const qint64 share = freeWidth / receivers.size();
            for(const qint32 i : receivers) {
                widths[i] += qint32(share);
            }
            widths[receivers.first()] += qint32(freeWidth - share * receivers.size());
            return;
        }
        // a) The text columns in equal shares (Cloud flex: 1; Primary x2), each up to its Max (600): a long combo column no
        // longer takes most of the room (19.12 smoke, AC Warning Levels Type)
        QVector<qint32> receivers;
        for(const qint32 i : visualOrder) {
            if(!columns.at(i).Fixed && columns.at(i).Kind == WidgetsColumnKind::Text && widths.at(i) < columns.at(i).Max) {
                receivers.append(i);
            }
        }
        qint64 remaining = freeWidth;
        for(qint32 round = 0; round < 64 && remaining > 0; ++round) {
            QVector<qint32> active;
            qint64 weight = 0;
            for(const qint32 i : receivers) {
                if(widths.at(i) < columns.at(i).Max) {
                    active.append(i);
                    weight += columns.at(i).Primary ? 2 : 1;
                }
            }
            if(active.isEmpty()) {
                break;
            }
            qint64 given = 0;
            for(const qint32 i : active) {
                const qint64 w = columns.at(i).Primary ? 2 : 1; // equal shares (Cloud flex: 1), Primary double
                const qint64 share = qMin<qint64>(remaining * w / weight, columns.at(i).Max - widths.at(i));
                widths[i] += qint32(share);
                given += share;
            }
            if(given == 0) {
                // d) The rounding remainder: to the first receiver with room, so the row ends exactly at the viewport edge
                for(const qint32 i : active) {
                    const qint64 room = columns.at(i).Max - widths.at(i);
                    if(room > 0) {
                        const qint64 add = qMin(room, remaining);
                        widths[i] += qint32(add);
                        given = add;
                        break;
                    }
                }
                if(given == 0) {
                    break;
                }
            }
            remaining -= given;
        }
        if(remaining <= 0) {
            return;
        }
        // b) The text columns are at their Max (or there is none): the numbers / dates grow a little (at most
        // min(Want / 2, 96)) so a number does not end far from its neighbours
        QVector<qint32> numbers;
        for(const qint32 i : visualOrder) {
            const auto kind = columns.at(i).Kind;
            if(!columns.at(i).Fixed && (kind == WidgetsColumnKind::Number || kind == WidgetsColumnKind::Date || kind == WidgetsColumnKind::Record)) {
                numbers.append(i);
            }
        }
        if(!numbers.isEmpty()) {
            const qint64 share = remaining / numbers.size();
            for(const qint32 i : numbers) {
                const qint32 grow = qMax(0, qint32(qMin<qint64>(share, qMin(columns.at(i).Want / 2, NumberGrowMax))));
                widths[i] += grow;
                remaining -= grow;
            }
        }
        QVector<qint32> texts;
        for(const qint32 i : visualOrder) {
            if(!columns.at(i).Fixed && columns.at(i).Kind == WidgetsColumnKind::Text) {
                texts.append(i);
            }
        }
        if(remaining <= 0) {
            return;
        }
        if(texts.isEmpty()) {
            // No text column to take the rest (EOU Report): the last column is stretched, so the table fills its card
            for(qint32 k = count - 1; k >= 0; --k) {
                const auto& column = columns.at(visualOrder.at(k));
                if(!column.Fixed && column.Kind != WidgetsColumnKind::Control) {
                    widths[visualOrder.at(k)] += qint32(remaining);
                    break;
                }
            }
            return;
        }
        // c) Still free width and text columns: the Max of a text column is a soft cap - the rest goes to them in equal shares,
        // so the table keeps filling its card (UT5-05: after Autosize of one text column the other one stopped at 600 px and
        // ~150 px stayed empty)
        const qint64 share = remaining / texts.size();
        for(const qint32 i : texts) {
            widths[i] += qint32(share);
        }
        widths[texts.first()] += qint32(remaining - share * texts.size());
    };

    // The row pane strip (B_columns.md 2.5): cases 1-3 lay out in A = viewport - Rpane and leave the strip empty at the right
    // (the pane never covers a value, the last column keeps its own width - WP4-04); only a scrolled table (case 4) widens its
    // last column by Rpane so it can be scrolled from under the pane. The strip exists only where the rows show a pane
    // (WidgetsAbstractViewRowAttachment reports it only then).
    auto finish = [&]() -> WidgetsColumnLayoutResult& {
        if(result.Overflow) {
            widths[last] += rowPane;
        }
        return result;
    };

    // 1. Everything fits
    if(total <= available) {
        spreadFree(available - total);
        return finish();
    }

    qint64 overflow = total - available;
    auto headerLines = [&]{
        for(qint32 i = 0; i < count; ++i) {
            if(widths.at(i) < columns.at(i).TitleWidth) {
                return 2;
            }
        }
        return 1;
    };
    // 2. Titles wrap to two lines first, the values stay whole: every column from its width towards WrapWhole, the largest gain
    // first (ties: visual order). Before any value is elided (19.12 smoke: "DEMO WELL ..." was cut in AC Summary while the
    // number titles could take two lines).
    {
        QVector<qint32> order;
        for(const qint32 i : visualOrder) {
            const auto& column = columns.at(i);
            if(!column.Fixed && column.Kind != WidgetsColumnKind::Control && widths.at(i) > column.WrapWhole) {
                order.append(i);
            }
        }
        std::stable_sort(order.begin(), order.end(), [&](qint32 a, qint32 b) {
            return widths.at(a) - columns.at(a).WrapWhole > widths.at(b) - columns.at(b).WrapWhole;
        });
        for(const qint32 i : order) {
            if(overflow <= 0) {
                break;
            }
            const qint64 cut = qMin<qint64>(widths.at(i) - columns.at(i).WrapWhole, overflow);
            widths[i] -= qint32(cut);
            overflow -= cut;
        }
        if(overflow <= 0) {
            result.HeaderLines = headerLines();
            return finish();
        }
    }

    // 3. Text columns narrowed towards WrapMin (values elided down to 120): by priority (Primary last), water-filling inside a
    // priority - the widest column is cut to the level of the next one first
    {
        QVector<qint32> priorities;
        for(qint32 i = 0; i < count; ++i) {
            const auto& column = columns.at(i);
            if(!column.Fixed && column.Kind == WidgetsColumnKind::Text && widths.at(i) > column.WrapMin) {
                const qint32 priority = column.Primary ? std::numeric_limits<qint32>::max() : column.Priority;
                if(!priorities.contains(priority)) {
                    priorities.append(priority);
                }
            }
        }
        std::sort(priorities.begin(), priorities.end());
        QVector<qint32> narrowed = widths;
        qint64 left = overflow;
        for(const qint32 priority : priorities) {
            if(left <= 0) {
                break;
            }
            QVector<qint32> group;
            for(const qint32 i : visualOrder) {
                const auto& column = columns.at(i);
                const qint32 columnPriority = column.Primary ? std::numeric_limits<qint32>::max() : column.Priority;
                if(!column.Fixed && column.Kind == WidgetsColumnKind::Text && columnPriority == priority) {
                    group.append(i);
                }
            }
            while(left > 0) {
                QVector<qint32> candidates;
                for(const qint32 i : group) {
                    if(narrowed.at(i) > columns.at(i).WrapMin) {
                        candidates.append(i);
                    }
                }
                if(candidates.isEmpty()) {
                    break;
                }
                qint32 widest = 0;
                for(const qint32 i : candidates) {
                    widest = qMax(widest, narrowed.at(i));
                }
                qint32 next = std::numeric_limits<qint32>::min();
                QVector<qint32> top;
                for(const qint32 i : candidates) {
                    if(narrowed.at(i) == widest) {
                        top.append(i); // visual order kept
                    } else {
                        next = qMax(next, narrowed.at(i));
                    }
                }
                qint64 step = next == std::numeric_limits<qint32>::min() ? std::numeric_limits<qint32>::max() : widest - next;
                for(const qint32 i : top) {
                    step = qMin<qint64>(step, narrowed.at(i) - columns.at(i).WrapMin);
                }
                if(step * top.size() <= left) {
                    for(const qint32 i : top) {
                        narrowed[i] -= qint32(step);
                    }
                    left -= step * top.size();
                } else {
                    const qint64 each = left / top.size();
                    qint64 rest = left - each * top.size();
                    for(const qint32 i : top) {
                        const qint64 extra = rest > 0 ? 1 : 0;
                        narrowed[i] -= qint32(each + extra);
                        rest -= extra;
                    }
                    left = 0;
                }
            }
        }
        widths = narrowed;
        overflow = left;
        if(left <= 0) {
            result.HeaderLines = headerLines();
            return finish();
        }
    }

    // 3b. A table without records (titles only, R4-17: the empty Rig Inventory scrolled by 22 px): there are no values to keep
    // whole, so every column narrows towards TextMin (its title elided on two lines) instead of scrolling - widest first
    if(noRecords) {
        while(overflow > 0) {
            QVector<qint32> candidates;
            for(const qint32 i : visualOrder) {
                if(!columns.at(i).Fixed && columns.at(i).Kind != WidgetsColumnKind::Control && widths.at(i) > TextMin) {
                    candidates.append(i);
                }
            }
            if(candidates.isEmpty()) {
                break;
            }
            qint32 widest = 0;
            for(const qint32 i : candidates) {
                widest = qMax(widest, widths.at(i));
            }
            qint32 next = TextMin;
            QVector<qint32> top;
            for(const qint32 i : candidates) {
                if(widths.at(i) == widest) {
                    top.append(i);
                } else {
                    next = qMax(next, widths.at(i));
                }
            }
            const qint64 step = widest - next;
            if(step * top.size() <= overflow) {
                for(const qint32 i : top) {
                    widths[i] -= qint32(step);
                }
                overflow -= step * top.size();
            } else {
                const qint64 each = overflow / top.size();
                qint64 rest = overflow - each * top.size();
                for(const qint32 i : top) {
                    const qint64 extra = rest > 0 ? 1 : 0;
                    widths[i] -= qint32(each + extra);
                    rest -= extra;
                }
                overflow = 0;
            }
        }
        if(overflow <= 0) {
            result.HeaderLines = headerLines();
            return finish();
        }
    }

    // 4. Overflow (even the wrapped titles and the elided text do not fit): the table scrolls with one-line titles (spec B Q5)
    // and every number / date whole (Want); a text column stays at its Floor - a one-line title and the values elided down to
    // 120 - instead of going back to its full Want (R5-04 / R4-10: "Offset Well" kept 211 px in a scrolling table); the last
    // column is wider by the row pane so it can be scrolled from under the pane
    for(qint32 i = 0; i < count; ++i) {
        const auto& column = columns.at(i);
        widths[i] = !column.Fixed && column.Kind == WidgetsColumnKind::Text ? column.Floor : column.Want;
    }
    result.HeaderLines = headerLines();
    result.Overflow = true;
    return finish();
}

QStringList WidgetsColumnLayout::SelfTest()
{
    QStringList failures;
    auto text = [](qint32 visual, qint32 want, qint32 floor, qint32 wrapMin, qint32 title) {
        WidgetsColumnLayoutInput column;
        column.Logical = visual; column.Visual = visual; column.Kind = WidgetsColumnKind::Text;
        column.Want = want; column.Floor = floor; column.WrapWhole = want; column.WrapMin = wrapMin; column.Max = TextMax; column.TitleWidth = title;
        return column;
    };
    auto number = [](qint32 visual, qint32 want, qint32 wrapMin, qint32 title) {
        WidgetsColumnLayoutInput column;
        column.Logical = visual; column.Visual = visual; column.Kind = WidgetsColumnKind::Number;
        column.Want = want; column.Floor = want; column.WrapWhole = wrapMin; column.WrapMin = wrapMin; column.Max = 10000; column.TitleWidth = title;
        return column;
    };
    auto control = [](qint32 visual, qint32 width) {
        WidgetsColumnLayoutInput column;
        column.Logical = visual; column.Visual = visual; column.Kind = WidgetsColumnKind::Control; column.Fixed = true;
        column.Want = column.Floor = column.WrapWhole = column.WrapMin = column.Max = width;
        return column;
    };
    auto sum = [](const QVector<qint32>& widths) { qint64 s = 0; for(auto w : widths) s += w; return s; };
    auto check = [&](bool condition, const QString& what) {
        if(!condition) {
            failures.append(what);
        }
    };

    // 1. Room: Want everywhere, the free width to the text columns (Primary x2), the row ends at the viewport edge
    {
        QVector<WidgetsColumnLayoutInput> columns{ control(0, 32), text(1, 100, 100, 80, 60), number(2, 80, 60, 80), text(3, 100, 100, 80, 60) };
        columns[3].Primary = true;
        const auto r = ComputeWidths(columns, 612, 0, false);
        check(r.Widths.at(0) == 32, "1: control column changed");
        check(r.Widths.at(2) == 80, "1: number grew while text columns take the room");
        check(sum(r.Widths) == 612, QString("1: row does not end at the edge (%1)").arg(sum(r.Widths)));
        check(r.Widths.at(3) - 100 == 2 * (r.Widths.at(1) - 100) || qAbs((r.Widths.at(3) - 100) - 2 * (r.Widths.at(1) - 100)) <= 2, "1: Primary not x2");
        check(r.HeaderLines == 1 && !r.Overflow, "1: lines / overflow");
        check(r == ComputeWidths(columns, 612, 0, false), "1: not deterministic");
    }
    // 1b. Equal shares: the free width does not follow the widths (a wide column does not take more)
    {
        QVector<WidgetsColumnLayoutInput> columns{ text(0, 60, 60, 60, 40), text(1, 150, 120, 90, 60) };
        const auto r = ComputeWidths(columns, 510, 0, false);
        check(r.Widths.at(0) == 210 && r.Widths.at(1) == 300, QString("1b: equal shares %1 %2").arg(r.Widths.at(0)).arg(r.Widths.at(1)));
    }
    // 2. Narrower: titles wrap first (values whole), then the text columns are narrowed (water-filling); controls kept
    {
        QVector<WidgetsColumnLayoutInput> columns{ control(0, 32), text(1, 300, 120, 90, 60), number(2, 80, 60, 80), text(3, 200, 120, 90, 60) };
        const auto r = ComputeWidths(columns, 532, 0, false); // want 612: 80 over; the number title wraps (20), the text gives 60
        check(r.Widths.at(0) == 32 && r.Widths.at(2) == 60, QString("2: fixed / number %1").arg(r.Widths.at(2)));
        check(r.Widths.at(1) == 240 && r.Widths.at(3) == 200, QString("2: water-filling %1 %2").arg(r.Widths.at(1)).arg(r.Widths.at(3)));
        check(sum(r.Widths) == 532 && r.HeaderLines == 2, "2: sum / lines");
    }
    // 2c. A title wrap is enough: the text values stay whole
    {
        QVector<WidgetsColumnLayoutInput> columns{ text(0, 130, 120, 90, 60), number(1, 150, 90, 150), number(2, 150, 90, 150) };
        const auto r = ComputeWidths(columns, 330, 0, false);
        check(r.Widths.at(0) == 130 && sum(r.Widths) == 330 && r.HeaderLines == 2, QString("2c: text elided before titles wrapped %1").arg(r.Widths.at(0)));
    }
    // 2d. The row pane: a table that fits is laid out in the viewport without the strip and leaves it empty (WP4-04)
    {
        QVector<WidgetsColumnLayoutInput> columns{ text(0, 100, 100, 80, 60), control(1, 34) };
        const auto r = ComputeWidths(columns, 400, 30, false); // available = viewport 430 - pane 30
        check(r.Widths.at(0) == 366 && r.Widths.at(1) == 34 && sum(r.Widths) == 400, QString("2d: pane strip %1 %2").arg(r.Widths.at(0)).arg(r.Widths.at(1)));
    }
    // 2e. The row pane with wrapped titles (case 3) stays an empty strip too
    {
        QVector<WidgetsColumnLayoutInput> columns{ text(0, 200, 150, 100, 150), number(1, 120, 80, 120) };
        const auto r = ComputeWidths(columns, 220, 40, false);
        check(sum(r.Widths) == 220 && !r.Overflow, QString("2e: pane added without overflow (%1)").arg(sum(r.Widths)));
    }
    // 2b. Priority: the lower priority narrowed first, Primary last
    {
        QVector<WidgetsColumnLayoutInput> columns{ text(0, 200, 120, 90, 60), text(1, 200, 120, 90, 60) };
        columns[0].Primary = true;
        const auto r = ComputeWidths(columns, 350, 0, false);
        check(r.Widths.at(0) == 200 && r.Widths.at(1) == 150, "2b: Primary narrowed before the other column");
    }
    // 3. Titles wrap when the floors do not fit
    {
        QVector<WidgetsColumnLayoutInput> columns{ text(0, 200, 150, 100, 150), number(1, 120, 80, 120) };
        const auto r = ComputeWidths(columns, 220, 0, false); // floors 270, wrap mins 180
        check(sum(r.Widths) == 220, "3: sum");
        check(r.HeaderLines == 2 && !r.Overflow, "3: titles not wrapped");
        check(r.Widths.at(0) >= 100 && r.Widths.at(1) >= 80, "3: below WrapMin");
    }
    // 4. Overflow: Want everywhere, one line, the row pane added to the last column
    {
        QVector<WidgetsColumnLayoutInput> columns{ text(0, 200, 150, 100, 150), number(1, 120, 80, 120) };
        const auto r = ComputeWidths(columns, 150, 60, false);
        check(r.Overflow && r.HeaderLines == 1, "4: no overflow / titles not in one line");
        check(r.Widths.at(0) == 150 && r.Widths.at(1) == 180, QString("4: widths not Floor / Want (+ pane on the last) %1 %2").arg(r.Widths.at(0)).arg(r.Widths.at(1)));
    }
    // 4b. No records and the wrapped titles still too wide (R4-17): the columns narrow to fit, no scroll
    {
        QVector<WidgetsColumnLayoutInput> columns{ control(0, 32), number(1, 100, 90, 100), number(2, 120, 90, 120) };
        const auto r = ComputeWidths(columns, 182, 0, true); // wrapped 212: 30 over
        check(!r.Overflow && sum(r.Widths) == 182 && r.Widths.at(0) == 32 && r.Widths.at(1) == 75 && r.Widths.at(2) == 75,
              QString("4b: empty table %1 %2 %3").arg(r.Widths.at(0)).arg(r.Widths.at(1)).arg(r.Widths.at(2)));
    }
    // 7b. A user-fixed text column: the free width still fills the table through the other text column (UT5-05)
    {
        QVector<WidgetsColumnLayoutInput> columns{ text(0, 100, 100, 80, 60), text(1, 70, 70, 60, 50), number(2, 100, 60, 80) };
        columns[0].Max = 600;
        columns[1].Fixed = true;
        const auto r = ComputeWidths(columns, 1000, 0, false);
        check(sum(r.Widths) == 1000 && r.Widths.at(1) == 70, QString("7b: table not filled (%1)").arg(sum(r.Widths)));
    }
    // 5. No records: the free width evenly over the non-control columns
    {
        QVector<WidgetsColumnLayoutInput> columns{ control(0, 32), number(1, 80, 60, 80), text(2, 60, 60, 60, 60) };
        const auto r = ComputeWidths(columns, 272, 0, true);
        check(r.Widths.at(0) == 32 && r.Widths.at(1) == 130 && r.Widths.at(2) == 110, "5: even spread");
    }
    // 6. No text column: the numbers grow at most min(Want / 2, 96), the rest goes to the last column
    {
        QVector<WidgetsColumnLayoutInput> columns{ number(0, 80, 60, 80), number(1, 300, 60, 80) };
        const auto r = ComputeWidths(columns, 1000, 0, false);
        check(r.Widths.at(0) == 120 && r.Widths.at(1) == 880, QString("6: number growth %1 %2").arg(r.Widths.at(0)).arg(r.Widths.at(1)));
        const auto fill = ComputeWidths(columns, 1000, 0, false, WidgetsColumnLayoutMode::Fill);
        check(fill.Widths.at(0) == 390 && fill.Widths.at(1) == 610, QString("6: fill %1 %2").arg(fill.Widths.at(0)).arg(fill.Widths.at(1)));
    }
    // 6b. No text column, a control or a user width at the end: the last free column takes the rest
    {
        QVector<WidgetsColumnLayoutInput> columns{ number(0, 80, 60, 80), number(1, 100, 60, 80), number(2, 90, 60, 80), control(3, 34) };
        columns[2].Fixed = true;
        const auto r = ComputeWidths(columns, 1000, 0, false);
        check(r.Widths.at(0) == 120 && r.Widths.at(2) == 90 && r.Widths.at(3) == 34 && sum(r.Widths) == 1000, QString("6b: last free column %1").arg(r.Widths.at(1)));
    }
    // 7. Text growth stops at Max, the rest goes to the numbers
    {
        QVector<WidgetsColumnLayoutInput> columns{ text(0, 100, 100, 80, 60), number(1, 100, 60, 80) };
        columns[0].Max = 150;
        const auto r = ComputeWidths(columns, 400, 0, false);
        // the text grows to its Max (150), the number by min(Want / 2, 96) = 50, the rest (100) to the text again (soft cap)
        check(r.Widths.at(0) == 250 && r.Widths.at(1) == 150 && sum(r.Widths) == 400, QString("7: max %1 %2").arg(r.Widths.at(0)).arg(r.Widths.at(1)));
    }
    // 8. Transposed: one width for every record, at most RecordCap
    {
        QVector<WidgetsColumnLayoutInput> columns{ number(0, 100, 60, 80), number(1, 300, 60, 80), number(2, 150, 60, 80) };
        const auto r = ComputeWidths(columns, 2000, 0, false, WidgetsColumnLayoutMode::Transposed);
        check(r.Widths.at(0) == RecordCap && r.Widths.at(1) == RecordCap && r.Widths.at(2) == RecordCap, "8: transposed widths");
    }
    // 9. Formatted values (WP4-01): number strings, date strings, unit titles
    check(WidgetsColumnKinds::IsNumberText(QStringLiteral("5136.0000")) && WidgetsColumnKinds::IsNumberText(QStringLiteral("-123776.8818")), "9: number strings");
    {
        bool decimal = true;
        check(WidgetsColumnKinds::IsNumberText(QStringLiteral("12"), &decimal) && !decimal, "9: integer string decimal flag");
    }
    check(!WidgetsColumnKinds::IsNumberText(QStringLiteral("DEMO WELL #35")) && !WidgetsColumnKinds::IsNumberText(QStringLiteral("Level 1")), "9: text taken as a number");
    check(WidgetsColumnKinds::IsDateText(QStringLiteral("04/15/2021 07:34 PM")) && WidgetsColumnKinds::IsDateText(QStringLiteral("2021-04-15")), "9: date strings");
    check(!WidgetsColumnKinds::IsDateText(QStringLiteral("5136.0000")) && !WidgetsColumnKinds::IsDateText(QStringLiteral("RKB=2869+25")), "9: text taken as a date");
    check(WidgetsColumnKinds::TitleHasUnit(QStringLiteral("TVD (usft)")) && WidgetsColumnKinds::TitleHasUnit(QStringLiteral("N(+)/S(-) (usft)")) && WidgetsColumnKinds::TitleHasUnit(QStringLiteral("Well Timezone (UTC, hr)")),
          "9: unit titles");
    check(!WidgetsColumnKinds::TitleHasUnit(QStringLiteral("Offset Well")) && !WidgetsColumnKinds::TitleHasUnit(QStringLiteral("Name (optional)")), "9: titles without unit");
    // 10. "Table actions: On hover" reserves no strip (user decision 19.12, UT4-07): the table fills the viewport
    {
        QVector<WidgetsColumnLayoutInput> columns{ text(0, 100, 100, 80, 60), control(1, 34) };
        const auto r = ComputeWidths(columns, 430, 0, false);
        check(sum(r.Widths) == 430 && r.HeaderLines == 1, QString("10: hover mode strip (%1)").arg(sum(r.Widths)));
    }
    // 11. Column keys without ColumnKeyRole (CR4-06): the title without its unit, repeats numbered, empty titles by index
    {
        QStandardItemModel model(0, 4);
        model.setHorizontalHeaderLabels({ QStringLiteral("TVD (usft)"), QStringLiteral("Name"), QStringLiteral("Name"), QString() });
        check(ColumnKey(&model, 0) == "t:TVD" && ColumnKey(&model, 1) == "t:Name" && ColumnKey(&model, 2) == "t:Name~1" && ColumnKey(&model, 3) == "#3",
              QString("11: keys %1 %2 %3 %4").arg(QString(ColumnKey(&model, 0)), QString(ColumnKey(&model, 1)), QString(ColumnKey(&model, 2)), QString(ColumnKey(&model, 3))));
        model.setHorizontalHeaderLabels({ QStringLiteral("TVD (m)") });
        check(ColumnKey(&model, 0) == "t:TVD", "11: the key follows a unit switch");
    }
    return failures;
}

// ---------------------------------------------------------------------------------------------------------------------------
// WidgetsColumnLayout
// ---------------------------------------------------------------------------------------------------------------------------

WidgetsColumnLayout::WidgetsColumnLayout(WidgetsTableViewBase* table)
    : m_table(table)
{
}

WidgetsColumnLayout::~WidgetsColumnLayout()
{
    delete m_headerWatcher.data();
}

void WidgetsColumnLayout::SetParams(const DescTableViewParams& params)
{
    m_params = params;
    m_cache.clear();
    Request(Measure::Remeasure);
}

void WidgetsColumnLayout::SetMode(WidgetsColumnLayoutMode mode)
{
    if(m_modeSet && m_mode == mode) {
        return;
    }
    m_modeSet = true;
    m_mode = mode;
    Request(Measure::Layout);
}

WidgetsColumnLayoutMode WidgetsColumnLayout::GetMode() const
{
    if(m_modeSet) {
        return m_mode;
    }
    if(m_params.LayoutMode == WidgetsColumnLayoutMode::Transposed) {
        return WidgetsColumnLayoutMode::Transposed;
    }
    // A transposed model (Run Summary: records are columns) is laid out as records without a declaration
    const auto* model = m_table->model();
    if(model != nullptr && model->property(WidgetProperties::InvertedModel).toBool()) {
        return WidgetsColumnLayoutMode::Transposed;
    }
    return m_params.LayoutMode;
}

void WidgetsColumnLayout::SetRowPaneReserve(qint32 reserve)
{
    reserve = qMax(0, reserve);
    if(reserve == m_rowPane) {
        return;
    }
    m_rowPane = reserve;
    Request(Measure::Layout);
}

void WidgetsColumnLayout::SetRowPaneHover(qint32 width)
{
    width = qMax(0, width);
    if(width == m_rowPaneHover) {
        return;
    }
    m_rowPaneHover = width;
    Request(Measure::Layout);
}

void WidgetsColumnLayout::Request(Measure measure)
{
    switch(measure) {
    case Measure::Remeasure: m_remeasure = true; break;
    case Measure::Grow: m_growAll = true; break;
    case Measure::Layout: break;
    case Measure::Titles: m_checkTitles = true; break;
    }
    schedule();
}

void WidgetsColumnLayout::RequestRows(qint32 first, qint32 last)
{
    if(m_growRanges.size() < GrowRangesMax) {
        m_growRanges.append(std::make_pair(first, last));
    } else {
        m_growAll = true;
    }
    schedule();
}

void WidgetsColumnLayout::schedule()
{
    if(m_queued) {
        return;
    }
    m_queued = true;
    // Deferred and coalesced: a load emits many rowsInserted; the header may be replaced and its state restored right after
    // setModel. One pass per event loop turn at most.
    QTimer::singleShot(0, m_table, [this]{
        m_queued = false;
        runPass();
    });
}

void WidgetsColumnLayout::OnShown()
{
    if(m_pending) {
        schedule();
    }
}

void WidgetsColumnLayout::OnTableResized()
{
    // An external resize (window, drawer, splitter): the oscillation lock is released and the next viewport resize is not ours
    m_lockedAvailable = -1;
    m_availableHistory.clear();
    m_viewportPassUsed = false;
    m_lastApply.invalidate();
}

void WidgetsColumnLayout::OnViewportResized()
{
    const qint32 width = m_table->viewport()->width();
    m_availableHistory.append(width);
    while(m_availableHistory.size() > 3) {
        m_availableHistory.removeFirst();
    }
    // G3: a viewport resize right after our own pass is our scroll bar appearing / disappearing: one pass per 300 ms. A width
    // going back and forth (a, b, a) is locked to min(a, b) until the next external resize.
    const bool selfCaused = m_lastApply.isValid() && m_lastApply.elapsed() < 300;
    if(selfCaused) {
        if(m_viewportPassUsed) {
            const auto& h = m_availableHistory;
            if(h.size() == 3 && h.at(2) == h.at(0) && h.at(1) != h.at(0)) {
                m_lockedAvailable = qMin(h.at(0), h.at(1));
            }
            if(!m_delayedPassQueued) {
                m_delayedPassQueued = true;
                QTimer::singleShot(300, m_table, [this]{
                    m_delayedPassQueued = false;
                    Request(Measure::Layout);
                });
            }
            return;
        }
        m_viewportPassUsed = true;
    } else {
        m_viewportPassUsed = false;
    }
    Request(Measure::Layout);
}

void WidgetsColumnLayout::OnEditorClosed()
{
    if(m_growDeferred || m_growAll || !m_growRanges.isEmpty()) {
        schedule();
    }
}

void WidgetsColumnLayout::OnModelChanged()
{
    m_cache.clear();
    m_lastWidths.clear();
    m_lastHashValid = false;
    m_growRanges.clear();
    m_growAll = false;
    Request(Measure::Remeasure);
}

const DescTableViewParams::ColumnParam* WidgetsColumnLayout::spec(qint32 logical) const
{
    auto foundIt = m_params.ColumnsParams.constFind(logical);
    return foundIt == m_params.ColumnsParams.cend() ? nullptr : &foundIt.value();
}

WidgetsColumnKinds::Resolved WidgetsColumnLayout::resolveKind(qint32 logical) const
{
    const QAbstractItemDelegate* delegate = m_table->itemDelegateForColumn(logical);
    if(delegate == nullptr) {
        delegate = m_table->itemDelegate();
    }
    return WidgetsColumnKinds::Resolve(m_table->model(), logical, spec(logical), delegate);
}

WidgetsColumnKinds::Resolved WidgetsColumnLayout::ColumnKind(qint32 logical) const
{
    auto foundIt = m_cache.constFind(logical);
    if(foundIt != m_cache.cend() && foundIt.value().KindValid) {
        return foundIt.value().Kind;
    }
    const auto resolved = resolveKind(logical);
    auto& cache = m_cache[logical];
    cache.Kind = resolved;
    cache.KindValid = true;
    return resolved;
}

qint32 WidgetsColumnLayout::ColumnElide(qint32 logical) const
{
    const auto* columnSpec = spec(logical);
    return columnSpec != nullptr ? columnSpec->ElideMode : -1;
}

QByteArray WidgetsColumnLayout::ColumnKey(const QAbstractItemModel* model, qint32 logical)
{
    if(model == nullptr) {
        return QByteArray::number(logical);
    }
    const QVariant key = model->headerData(logical, Qt::Horizontal, ColumnKeyRole);
    if(key.isValid()) {
        const QByteArray bytes = key.toByteArray();
        if(!bytes.isEmpty()) {
            return bytes;
        }
    }
    // No declared key (CR4-06): the title without its unit ("TVD (usft)" and "TVD (m)" are one column), so a saved state matches
    // its columns by name and a different column set is told apart (R3-18); a repeated title gets "~n" by its occurrence, an
    // empty title (controls) "#logical"
    auto normalized = [model](qint32 section) {
        QString title = model->headerData(section, Qt::Horizontal, Qt::DisplayRole).toString().simplified();
        if(WidgetsColumnKinds::TitleHasUnit(title)) {
            title = title.left(title.lastIndexOf(QLatin1Char('('))).trimmed();
        }
        return title;
    };
    const QString title = normalized(logical);
    if(title.isEmpty()) {
        return "#" + QByteArray::number(logical);
    }
    qint32 occurrence = 0;
    for(qint32 section = 0; section < logical; ++section) {
        if(normalized(section) == title) {
            ++occurrence;
        }
    }
    QByteArray result = "t:" + title.toUtf8();
    if(occurrence > 0) {
        result += "~" + QByteArray::number(occurrence);
    }
    return result;
}

QByteArray WidgetsColumnLayout::ColumnKey(qint32 logical) const
{
    auto foundIt = m_cache.constFind(logical);
    if(foundIt != m_cache.cend() && foundIt.value().TitleValid && !foundIt.value().Key.isEmpty()) {
        return foundIt.value().Key;
    }
    return ColumnKey(m_table->model(), logical);
}

void WidgetsColumnLayout::SetUserWidths(const QHash<QByteArray, qint32>& widths)
{
    if(widths == m_userWidths) {
        return;
    }
    m_userWidths = widths;
    Request(Measure::Layout);
}

bool WidgetsColumnLayout::AutosizeColumn(qint32 logical)
{
    if(!IsResizable(logical)) {
        return false;
    }
    // Cloud autoSizeThis: the column fits its content and keeps that width (a user width). The values are measured again
    // (they may have become narrower); the next pass sets the user width to the content width (Want) and reports the user
    // action after it (UT4-08: removing a user width only gave the column back to the free-width rule - no visible change).
    m_userWidths.remove(ColumnKey(logical));
    m_autosizeKeys.insert(ColumnKey(logical));
    auto foundIt = m_cache.find(logical);
    if(foundIt != m_cache.end()) {
        foundIt.value().Values = -1;
    }
    Request(Measure::Layout);
    return true;
}

void WidgetsColumnLayout::ResetUserWidths()
{
    m_userWidths.clear();
    Request(Measure::Remeasure);
}

bool WidgetsColumnLayout::IsResizable(qint32 logical) const
{
    const auto* columnSpec = spec(logical);
    if(columnSpec != nullptr && !columnSpec->Resizable) {
        return false;
    }
    return ColumnKind(logical).Kind != WidgetsColumnKind::Control;
}

bool WidgetsColumnLayout::CommitUserResize()
{
    bool changed = false;
    for(auto it = m_userResized.cbegin(); it != m_userResized.cend(); ++it) {
        if(it.value() <= 0 || !IsResizable(it.key())) {
            continue;
        }
        const QByteArray key = ColumnKey(it.key());
        if(m_userWidths.value(key, -1) != it.value()) {
            m_userWidths.insert(key, it.value());
            changed = true;
        }
    }
    m_userResized.clear();
    Request(Measure::Layout);
    return changed;
}

void WidgetsColumnLayout::watchHeader(QHeaderView* header)
{
    if(m_header == header) {
        return;
    }
    delete m_headerWatcher.data();
    m_header = header;
    m_lastWidths.clear();
    m_lastHashValid = false;
    m_headerLines = 1;
    m_lastSections.clear();
    // QTableView resizes a column to its contents on a double click on its handle: a second owner of the width. The double click
    // is "Autosize column" of the layout instead (a user action).
    QObject::disconnect(header, SIGNAL(sectionHandleDoubleClicked(int)), m_table, SLOT(resizeColumnToContents(int)));
    auto* watcher = new WidgetsColumnLayoutHeaderWatcher(header, m_table);
    m_headerWatcher = watcher;
    watcher->OnHandlePressed = [this]{
        m_userResizing = true;
        m_userResized.clear();
    };
    watcher->OnReleased = [this]{
        if(!m_userResizing) {
            return;
        }
        m_userResizing = false;
        // After the header handled the release (its last sectionResized): the width the user left is committed (G7)
        QTimer::singleShot(0, m_table, [this]{
            m_table->commitUserColumnResize();
        });
    };
    watcher->OnStyleChanged = [this]{
        Request(Measure::Remeasure);
    };
    QObject::connect(header, &QHeaderView::sectionResized, watcher, [this](int logical, int oldSize, int newSize){
        onSectionResized(logical, oldSize, newSize);
    });
    QObject::connect(header, &QHeaderView::sectionHandleDoubleClicked, watcher, [this](int logical){
        m_table->AutosizeColumn(logical);
    });
    QObject::connect(header, &QHeaderView::sectionCountChanged, watcher, [this](int, int){
        Request(Measure::Remeasure);
    });
}

void WidgetsColumnLayout::onSectionResized(qint32 logical, qint32 oldSize, qint32 newSize)
{
    if(m_applying) {
        return; // G1: our own resize
    }
    if(m_userResizing) {
        m_userResized.insert(logical, newSize); // G7: committed on the release
        return;
    }
    if(oldSize == 0 || newSize == 0) {
        Request(Measure::Layout); // a column shown or hidden (the column menu, a restored state)
        return;
    }
    // G6: another code set the width; it goes back to the rule
    if(m_lastWidths.value(logical, -1) != newSize) {
        qCDebug(columnLayoutLog, "WidgetsTableViewBase %s: column %d resized outside WidgetsColumnLayout (%d -> %d)",
                qPrintable(m_table->objectName()), logical, oldSize, newSize);
    }
    Request(Measure::Layout);
}

qint32 WidgetsColumnLayout::headerPadding(QHeaderView* header, const char* name, qint32 defaultValue) const
{
    const QVariant value = header->property(name);
    return value.isValid() && value.toInt() >= 0 ? value.toInt() : defaultValue;
}

void WidgetsColumnLayout::measureTitle(QHeaderView* header, qint32 logical, ColumnCache& cache) const
{
    cache.Title = m_table->model()->headerData(logical, Qt::Horizontal, Qt::DisplayRole).toString();
    // G4: the font of the header itself (web.qss sets the 12px / 500 title font on the header widget), never sectionSizeHint
    const QFontMetrics metrics(header->font());
    auto advance = [&metrics](const QString& text) { return metrics.horizontalAdvance(text); };
    const QStringList lines = cache.Title.split(QLatin1Char('\n'));
    qint32 oneLine = 0;
    for(const auto& line : lines) {
        oneLine = qMax(oneLine, advance(line));
    }
    cache.TitleHasBreak = lines.size() > 1;
    // + 1: the advance is rounded, the painted text must not be elided by a fraction
    cache.TitleAdvance1 = oneLine + (cache.Title.isEmpty() ? 0 : 1);
    cache.TitleAdvance2 = qMin(cache.TitleAdvance1, TwoLineAdvance(cache.Title, advance) + (cache.Title.isEmpty() ? 0 : 1));
    cache.Key = ColumnKey(m_table->model(), logical);
    cache.TitleValid = true;
}

bool WidgetsColumnLayout::noRecords() const
{
    const auto* model = m_table->model();
    const QModelIndex root = m_table->rootIndex();
    const qint32 rows = model->rowCount(root);
    return rows == 0 || (rows == 1 && model->index(0, 0, root).data(LastEditRowRole).toBool());
}

QVector<qint32> WidgetsColumnLayout::sampleRows() const
{
    // B_columns.md 2.2 V: deterministic, independent of the sort - rows of the source model [0, 100), [N - 100, N) and an even
    // step of up to 200 rows between them; plus the rows in view. Hidden rows and the append row are not measured.
    const auto* model = m_table->model();
    const QModelIndex root = m_table->rootIndex();
    const qint32 rows = model->rowCount(root);
    QVector<qint32> result;
    if(rows <= 0) {
        return result;
    }
    const auto* proxy = qobject_cast<const QAbstractProxyModel*>(model);
    const QAbstractItemModel* source = (proxy != nullptr && !root.isValid()) ? proxy->sourceModel() : nullptr;
    const qint32 sourceRows = source != nullptr ? source->rowCount() : rows;
    auto viewRow = [&](qint32 row) -> qint32 {
        if(source == nullptr) {
            return row;
        }
        const QModelIndex mapped = proxy->mapFromSource(source->index(row, 0));
        return mapped.isValid() ? mapped.row() : -1;
    };
    auto add = [&](qint32 row) {
        if(row >= 0 && row < rows) {
            result.append(row);
        }
    };
    const qint32 headEnd = qMin(SampleHead, sourceRows);
    for(qint32 row = 0; row < headEnd; ++row) {
        add(viewRow(row));
    }
    const qint32 tailStart = qMax(headEnd, sourceRows - SampleTail);
    for(qint32 row = tailStart; row < sourceRows; ++row) {
        add(viewRow(row));
    }
    const qint32 middle = tailStart - headEnd;
    if(middle > 0) {
        const qint32 step = qMax(1, (middle + SampleMiddle - 1) / SampleMiddle);
        for(qint32 row = headEnd; row < tailStart; row += step) {
            add(viewRow(row));
        }
    }
    // The rows in view
    const qint32 firstVisible = m_table->rowAt(0);
    if(firstVisible >= 0) {
        qint32 lastVisible = m_table->rowAt(m_table->viewport()->height() - 1);
        if(lastVisible < 0) {
            lastVisible = rows - 1;
        }
        lastVisible = qMin(lastVisible, firstVisible + SampleHead);
        for(qint32 row = firstVisible; row <= lastVisible; ++row) {
            add(row);
        }
    }
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    QVector<qint32> filtered;
    filtered.reserve(result.size());
    for(const qint32 row : result) {
        if(!m_table->isRowHidden(row) && !model->index(row, 0, root).data(LastEditRowRole).toBool()) {
            filtered.append(row);
        }
    }
    return filtered;
}

QVector<qint32> WidgetsColumnLayout::rangeRows(qint32 first, qint32 last) const
{
    const auto* model = m_table->model();
    const QModelIndex root = m_table->rootIndex();
    const qint32 rows = model->rowCount(root);
    first = qMax(0, first);
    last = qMin(last, rows - 1);
    QVector<qint32> result;
    if(first > last) {
        return result;
    }
    // G8: at most SampleMiddle rows per range
    const qint32 step = qMax(1, (last - first + SampleMiddle) / SampleMiddle);
    for(qint32 row = first; row <= last; row += step) {
        if(!m_table->isRowHidden(row) && !model->index(row, 0, root).data(LastEditRowRole).toBool()) {
            result.append(row);
        }
    }
    return result;
}

qint32 WidgetsColumnLayout::measureValues(qint32 logical, const QVector<qint32>& rows) const
{
    const auto* model = m_table->model();
    const QModelIndex root = m_table->rootIndex();
    // The delegate size hint: the same font, paddings (::item, the number right padding) and combo arrow as the painting
    const QStyleOptionViewItem option = m_table->viewOptions();
    qint32 width = 0;
    for(const qint32 row : rows) {
        const QModelIndex index = model->index(row, logical, root);
        if(auto* delegate = m_table->itemDelegate(index)) {
            width = qMax(width, delegate->sizeHint(option, index).width());
        }
    }
    return width;
}

void WidgetsColumnLayout::runPass()
{
    auto* model = m_table->model();
    auto* header = m_table->horizontalHeader();
    if(model == nullptr || header == nullptr) {
        return;
    }
    watchHeader(header);
    if(header->count() == 0) {
        return;
    }
    if(!m_table->isVisible()) {
        m_pending = true; // G8: laid out when shown, the widths depend on the viewport
        return;
    }
    m_pending = false;

    // The self-test of ComputeWidths once: a debug build, or the diagnostics turned on (WPS_COLUMN_LOG=1)
    static bool selfTested = false;
    if(!selfTested) {
        selfTested = true;
#ifdef QT_DEBUG
        const bool run = true;
#else
        const bool run = columnLayoutLog().isDebugEnabled();
#endif
        if(run) {
            for(const auto& failure : SelfTest()) {
                qCWarning(columnLayoutLog, "WidgetsColumnLayout::SelfTest failed: %s", qPrintable(failure));
            }
        }
    }

    bool remeasure = m_remeasure;
    m_remeasure = false;
    if(m_checkTitles && !remeasure) {
        // headerDataChanged: everything is measured again only if a measured title changed (units switched); a model that
        // re-announces the same titles on every refresh moves nothing (R3-41)
        for(auto it = m_cache.cbegin(); it != m_cache.cend() && !remeasure; ++it) {
            if(it.value().TitleValid && model->headerData(it.key(), Qt::Horizontal, Qt::DisplayRole).toString() != it.value().Title) {
                remeasure = true;
            }
        }
    }
    m_checkTitles = false;
    if(remeasure) {
        m_cache.clear();
        m_growAll = false;
        m_growRanges.clear();
        m_growDeferred = false;
    }
    // Growth waits while an editor is open (the typed row must not move the columns under the editor)
    bool growAll = false;
    QVector<std::pair<qint32, qint32>> growRanges;
    if(m_table->state() == WidgetsTableViewBase::EditingState && (m_growAll || !m_growRanges.isEmpty())) {
        m_growDeferred = true;
    } else {
        growAll = m_growAll;
        growRanges = m_growRanges;
        m_growAll = false;
        m_growRanges.clear();
        m_growDeferred = false;
    }

    ++m_passes;
    header->ensurePolished();
    const bool empty = noRecords();
    const auto mode = GetMode();
    const bool sortable = !header->isHidden() && header->isSortIndicatorShown() && header->sectionsClickable();
    const qint32 room = sortable ? SortRoom : 0;
    const qint32 paddingLeft = headerPadding(header, "sectionPaddingLeft", 8);
    const qint32 paddingRight = headerPadding(header, "sectionPaddingRight", WidgetsColumnKinds::CellRightPadding);
    const qint32 paddingRightNumber = headerPadding(header, "numberPaddingRight", WidgetsColumnKinds::NumberRightPadding);
    const qint32 sectionMin = header->minimumSectionSize();
    const qint32 sectionMax = header->maximumSectionSize();

    // The visible columns in visual order; kinds and titles first (no reference into the cache is kept across measuring:
    // a delegate size hint may look the kind of a column up)
    QVector<qint32> logicals;
    bool titleBreak = false;
    for(qint32 visual = 0; visual < header->count(); ++visual) {
        const qint32 logical = header->logicalIndex(visual);
        if(header->isSectionHidden(logical)) {
            continue;
        }
        logicals.append(logical);
        ColumnCache cache = m_cache.value(logical);
        if(!cache.KindValid || (cache.Kind.Provisional && !empty)) {
            cache.Kind = resolveKind(logical);
            cache.KindValid = true;
        }
        if(!cache.TitleValid) {
            measureTitle(header, logical, cache);
        }
        titleBreak = titleBreak || (cache.TitleHasBreak && cache.Kind.Kind != WidgetsColumnKind::Control);
        m_cache.insert(logical, cache);
    }
    if(logicals.isEmpty()) {
        return;
    }
    // The row pane strip (B_columns.md 2.5): the reserve ("Table actions: Always"); a pane shown on hover only takes it too
    // when the last visible column is a control (WPS-3709 C1: the edit / delete buttons covered the "Default" check box of
    // Survey Tools, it could not be clicked). Decided by the column order only, not by the widths: no layout loop.
    const WidgetsColumnKinds::Resolved lastKind = m_cache.value(logicals.constLast()).Kind;
    const bool lastIsControl = lastKind.Kind == WidgetsColumnKind::Control && lastKind.Control != WidgetsColumnControl::Index;
    const qint32 rowPane = m_rowPane > 0 ? m_rowPane : (lastIsControl ? m_rowPaneHover : 0);
    m_rowPaneStrip = rowPane;

    QVector<qint32> fullSample;
    bool fullSampleReady = false;
    auto sample = [&]() -> const QVector<qint32>& {
        if(!fullSampleReady) {
            fullSample = sampleRows();
            fullSampleReady = true;
        }
        return fullSample;
    };

    bool autosized = false;
    QVector<WidgetsColumnLayoutInput> inputs;
    QHash<qint32, std::pair<qint32, qint32>> titles; // logical -> T1, T2 (for the automation contract)
    inputs.reserve(logicals.size());
    for(qint32 position = 0; position < logicals.size(); ++position) {
        const qint32 logical = logicals.at(position);
        const auto kind = m_cache.value(logical).Kind;
        const auto* columnSpec = spec(logical);
        const bool measured = kind.Kind != WidgetsColumnKind::Control || kind.Control == WidgetsColumnControl::Index;

        // V: measured once, then only grows (a sort, a reset, an edit never narrow a column; R3-41, UT3-16)
        qint32 values = 0;
        if(measured && !empty) {
            qint32 cached = m_cache.value(logical).Values;
            if(cached < 0) {
                cached = measureValues(logical, sample());
            } else {
                if(growAll) {
                    cached = qMax(cached, measureValues(logical, sample()));
                }
                for(const auto& range : growRanges) {
                    cached = qMax(cached, measureValues(logical, rangeRows(range.first, range.second)));
                }
            }
            m_cache[logical].Values = cached;
            values = cached;
        }

        const auto cache = m_cache.value(logical);
        const qint32 rightPadding = kind.Kind == WidgetsColumnKind::Number ? paddingRightNumber : paddingRight;
        const qint32 t1 = cache.Title.isEmpty() ? 0 : cache.TitleAdvance1 + paddingLeft + rightPadding + room;
        const qint32 t2 = cache.Title.isEmpty() ? 0 : cache.TitleAdvance2 + paddingLeft + rightPadding + room;
        const qint32 minWidth = columnSpec != nullptr ? columnSpec->MinWidth : -1;
        const qint32 maxWidth = columnSpec != nullptr ? columnSpec->MaxWidth : -1;

        WidgetsColumnLayoutInput input;
        input.Logical = logical;
        input.Visual = position;
        input.Kind = mode == WidgetsColumnLayoutMode::Transposed && kind.Kind != WidgetsColumnKind::Control ? WidgetsColumnKind::Record : kind.Kind;
        input.Primary = columnSpec != nullptr && columnSpec->Primary;
        input.Priority = columnSpec != nullptr ? columnSpec->Priority : 0;

        if(kind.Kind == WidgetsColumnKind::Control) {
            // A control: its control + paddings 8 / 8, set only here, never measured as text, shrunk, widened or saved
            qint32 width = WidgetsColumnKinds::ControlWidth(kind.Control, kind.ControlContentWidth);
            if(kind.Control == WidgetsColumnControl::Index) {
                width = qMax(width, values);
            }
            if(minWidth > 0) {
                width = qMax(width, minWidth);
            }
            if(maxWidth > 0) {
                width = qMin(width, maxWidth);
            }
            // A control column with a title (the "Default" check of AC Warning Levels / Geo Datums, "Definitive" of
            // Projections) is at least its title in one line, centered with the left padding on both sides: a control title
            // is never elided (19.12 smoke: "D...")
            qint32 title = 0;
            if(!cache.Title.isEmpty()) {
                title = cache.TitleAdvance1 + 2 * paddingLeft + room;
                width = qMax(width, title);
            }
            width = qBound(qMin(sectionMin, width), width, sectionMax);
            input.Fixed = true;
            input.Want = input.Floor = input.WrapWhole = input.WrapMin = input.Max = width;
            input.TitleWidth = title;
            titles.insert(logical, std::make_pair(qMax(title, width), qMax(title, width)));
            inputs.append(input);
            continue;
        }

        titles.insert(logical, std::make_pair(t1, t2));
        input.TitleWidth = t1;
        qint32 minimum;
        qint32 maximum;
        qint32 natural; // the narrowest a column of this kind may become by the layout (Number: values whole)
        if(kind.Kind == WidgetsColumnKind::Text && mode != WidgetsColumnLayoutMode::Transposed) {
            const qint32 textValues = qMin(values, TextValueCap);
            minimum = minWidth > 0 ? minWidth : TextMin;
            maximum = maxWidth > 0 ? maxWidth : TextMax;
            maximum = qMax(maximum, minimum);
            input.Want = qBound(minimum, qMax(t1, textValues), maximum);
            input.Floor = qBound(minimum, qMax(t1, qMin(textValues, TextElideFloor)), input.Want);
            input.WrapWhole = qBound(minimum, qMax(t2, textValues), input.Want);
            input.WrapMin = qBound(minimum, qMax(t2, qMin(textValues, TextElideFloor)), input.WrapWhole);
            natural = minimum;
        } else {
            natural = qMax(t2, values);
            minimum = minWidth > 0 ? minWidth : natural;
            maximum = maxWidth > 0 ? maxWidth : sectionMax;
            if(minimum > maximum) {
                minimum = maximum;
            }
            input.Want = qBound(minimum, qMax(t1, values), maximum);
            input.Floor = input.Want;
            input.WrapMin = qBound(qMin(minimum, input.Want), natural, input.Want);
            input.WrapWhole = input.WrapMin;
        }
        input.Max = maximum;
        // A declared fixed width (SetWidthRange(w, w))
        if(minWidth > 0 && minWidth == maxWidth) {
            input.Fixed = true;
            input.Want = input.Floor = input.WrapWhole = input.WrapMin = minWidth;
        }
        // Autosize (the column menu, a double click on the handle): the content width becomes the user width
        if(m_autosizeKeys.remove(ColumnKey(logical))) {
            m_userWidths.insert(ColumnKey(logical), input.Want);
            autosized = true;
        }
        // The user width (HeaderState v2): fixed at it; a number never narrower than its values (B_columns.md Q4 a)
        auto user = m_userWidths.constFind(ColumnKey(logical));
        if(user != m_userWidths.cend() && user.value() > 0 && IsResizable(logical)) {
            qint32 width = qBound(qMin(minimum, input.Max), user.value(), input.Max);
            if(kind.Kind != WidgetsColumnKind::Text) {
                width = qMax(width, natural);
            }
            input.Fixed = true;
            input.Want = input.Floor = input.WrapWhole = input.WrapMin = width;
        }
        auto bound = [&](qint32 width) { return qBound(sectionMin, width, qMax(sectionMin, sectionMax)); };
        input.Want = bound(input.Want);
        input.Floor = qMin(bound(input.Floor), input.Want);
        input.WrapWhole = qMin(bound(input.WrapWhole), input.Want);
        input.WrapMin = qMin(bound(input.WrapMin), input.WrapWhole);
        input.Max = qMax(input.Want, input.Max);
        inputs.append(input);
    }

    // A = the viewport without the row pane (B_columns.md 2.5); G3 lock of an oscillating width
    qint32 viewportWidth = m_table->viewport()->width();
    if(m_lockedAvailable >= 0) {
        viewportWidth = qMin(viewportWidth, m_lockedAvailable);
    }
    const qint32 available = qMax(0, viewportWidth - rowPane);

    // G2: the same inputs and the sections still at the widths applied last - nothing to do
    uint hash = qHash(qMakePair(available, rowPane)) ^ (uint(mode) << 3) ^ (empty ? 0x9e3779b9u : 0u);
    for(const auto& input : inputs) {
        hash = hash * 31u + uint(input.Logical);
        hash = hash * 31u + uint(input.Want);
        hash = hash * 31u + uint(input.Floor);
        hash = hash * 31u + uint(input.WrapWhole);
        hash = hash * 31u + uint(input.WrapMin);
        hash = hash * 31u + uint(input.Max);
        hash = hash * 31u + uint(input.Fixed) + uint(input.Primary) * 2u + uint(input.Kind) * 4u;
        hash = hash * 31u + uint(input.Priority) + uint(input.TitleWidth) * 7u;
    }
    bool sectionsCurrent = m_lastHashValid && hash == m_lastHash;
    for(qint32 i = 0; sectionsCurrent && i < inputs.size(); ++i) {
        sectionsCurrent = header->sectionSize(inputs.at(i).Logical) == m_lastWidths.value(inputs.at(i).Logical, -1);
    }
    if(sectionsCurrent && !header->stretchLastSection()) {
        publishAutomation(header, inputs, WidgetsColumnLayoutResult(), titles);
        if(autosized) {
            QTimer::singleShot(0, m_table, [this]{ m_table->notifyUserColumnsChanged(); });
        }
        return;
    }

    auto result = ComputeWidths(inputs, available, rowPane, empty, mode);
    if(titleBreak) {
        result.HeaderLines = 2; // a title with its own line break always takes two lines
    }

    // An On hover pane before a control column (WPS-3709 C1): the last column still reaches the right edge as before (the
    // table fills its card, the row background has no gap) - its content is placed before the strip (insetBeforeRowPane, the
    // header title in WidgetsResizableHeaderAttachment)
    const bool hoverStrip = m_rowPane == 0 && rowPane > 0;
    if(hoverStrip && !result.Overflow) {
        qint32 last = 0;
        for(qint32 i = 1; i < inputs.size(); ++i) {
            if(inputs.at(i).Visual >= inputs.at(last).Visual) {
                last = i;
            }
        }
        result.Widths[last] += rowPane;
    }
    m_rowPaneInLast = rowPane > 0 && (result.Overflow || hoverStrip);

    // Apply (G1): the only place that sizes the horizontal sections of the table
    m_overflow = result.Overflow;
    m_applying = true;
    if(header->stretchLastSection()) {
        header->setStretchLastSection(false);
    }
    for(qint32 i = 0; i < inputs.size(); ++i) {
        const qint32 logical = inputs.at(i).Logical;
        const auto wanted = (inputs.at(i).Kind == WidgetsColumnKind::Control || !IsResizable(logical)) ? QHeaderView::Fixed : QHeaderView::Interactive;
        const auto current = header->sectionResizeMode(logical);
        if(current != wanted) {
            // G5: Qt sizing a section itself is a second owner (phase 2 removes these calls from the views)
            if(current == QHeaderView::Stretch || current == QHeaderView::ResizeToContents) {
                qCDebug(columnLayoutLog, "WidgetsTableViewBase %s: column %d had resize mode %d, the column layout owns it",
                        qPrintable(m_table->objectName()), logical, int(current));
            }
            header->setSectionResizeMode(logical, wanted);
        }
        if(header->sectionSize(logical) != result.Widths.at(i)) {
            header->resizeSection(logical, result.Widths.at(i));
        }
        m_lastWidths.insert(logical, result.Widths.at(i));
    }
    if(result.HeaderLines != m_headerLines) {
        m_headerLines = result.HeaderLines;
        if(auto* attachment = qobject_cast<WidgetsResizableHeaderAttachment*>(header)) {
            attachment->SetHeaderLines(m_headerLines);
        }
        m_table->updateGeometries(); // the header height follows its lines
    }
    m_applying = false;
    m_lastHash = hash;
    m_lastHashValid = true;
    m_lastApply.restart();
    publishAutomation(header, inputs, result, titles);
    if(autosized) {
        // The user action of Autosize, saved by WidgetsStandardTableHeaderManager (after this pass, not from inside it)
        QTimer::singleShot(0, m_table, [this]{ m_table->notifyUserColumnsChanged(); });
    }
}

void WidgetsColumnLayout::publishAutomation(QHeaderView* header, const QVector<WidgetsColumnLayoutInput>& inputs, const WidgetsColumnLayoutResult& result,
                                            const QHash<qint32, std::pair<qint32, qint32>>& titles)
{
    // Automation contract (automation_contracts.md B): a_sections on the header, a_uiState on the table; set on change only
    if(!result.Widths.isEmpty()) {
        QVariantMap sections;
        QStringList joined;
        for(qint32 i = 0; i < inputs.size(); ++i) {
            const auto& input = inputs.at(i);
            const auto kind = m_cache.value(input.Logical).Kind;
            const auto title = titles.value(input.Logical);
            const bool user = m_userWidths.contains(ColumnKey(input.Logical)) && input.Kind != WidgetsColumnKind::Control;
            const qint32 width = result.Widths.at(i);
            QString value = QStringLiteral("kind=%1").arg(WidgetsColumnKinds::KindName(input.Kind));
            if(kind.Kind == WidgetsColumnKind::Control) {
                value += QStringLiteral(" control=%1").arg(WidgetsColumnKinds::ControlName(kind.Control));
            }
            value += QStringLiteral(" need1=%1 need2=%2 lines=%3 user=%4 want=%5 w=%6")
                         .arg(title.first).arg(title.second)
                         .arg(input.TitleWidth > 0 && width < input.TitleWidth ? 2 : 1)
                         .arg(user ? 1 : 0).arg(input.Want).arg(width);
            sections.insert(QString::number(input.Logical), value);
            joined.append(value);
        }
        const QString all = joined.join(QLatin1Char('|')) + QStringLiteral("|lines=%1").arg(result.HeaderLines);
        if(all != m_lastSections) {
            m_lastSections = all;
            header->setProperty("a_sections", sections);
            header->setProperty("a_headerLines", result.HeaderLines);
        }
    }
    const QString uiState = QStringLiteral("pane=%1 passes=%2 lines=%3").arg(m_rowPaneStrip).arg(m_passes).arg(m_headerLines);
    if(uiState != m_lastUiState) {
        m_lastUiState = uiState;
        m_table->setProperty("a_uiState", uiState);
    }
}
