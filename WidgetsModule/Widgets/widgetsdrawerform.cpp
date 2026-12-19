#include "widgetsdrawerform.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSpacerItem>
#include <QPainter>
#include <QtMath>

#include "WidgetsModule/Utils/widgethelpers.h"

#include "WidgetsModule/Managers/widgetsthememanager.h"
#include "WidgetsModule/Widgets/Layouts/widgetsfieldtile.h"

namespace {

using RowType = WidgetsDrawerFormLayout::RowType;

const char* rowName(RowType type)
{
    switch(type) {
    case RowType::Switch: return "Switch";
    case RowType::SwitchField: return "SwitchField";
    case RowType::Field: return "Field";
    case RowType::Pair: return "Pair";
    case RowType::Titled: return "Titled";
    case RowType::Section: return "Section";
    case RowType::SubSection: return "SubSection";
    case RowType::Divider: return "Divider";
    case RowType::Radio: return "Radio";
    case RowType::Button: return "Button";
    case RowType::Grid: return "Grid";
    default: break;
    }
    return "Custom";
}

qint32 itemHeight(QLayoutItem* item, qint32 width)
{
    return item->hasHeightForWidth() ? item->heightForWidth(width) : item->sizeHint().height();
}

WidgetsFieldTileBase* tileOf(QLayoutItem* item)
{
    return qobject_cast<WidgetsFieldTileBase*>(item->widget());
}

// The margins around the visible box of a row widget: a field tile keeps the QSS margin of the old drawer rows (web.qss
// margin-bottom 16) around its box until phase 3; other widgets draw over their whole geometry
QMargins boxMargins(QLayoutItem* item)
{
    if(auto* tile = tileOf(item)) {
        return tile->contentsMargins();
    }
    return QMargins();
}

bool isVisibleItem(QLayoutItem* item)
{
    return item != nullptr && !item->isEmpty();
}

}

// ---------------- WidgetsDrawerFormLayout ----------------

WidgetsDrawerFormLayout::WidgetsDrawerFormLayout(QWidget* parent)
    : QLayout(parent)
{
    setContentsMargins(0, 0, 0, 0);
}

WidgetsDrawerFormLayout::~WidgetsDrawerFormLayout()
{
    while(QLayoutItem* item = takeAt(0)) {
        delete item;
    }
}

void WidgetsDrawerFormLayout::AddRow(RowType type, const QVector<QWidget*>& widgets, qint32 stretch, qreal split)
{
    Row row;
    row.Type = type;
    row.Stretch = stretch;
    row.Split = split;
    for(auto* widget : widgets) {
        Q_ASSERT(widget != nullptr);
        QString name = QString::fromLatin1(rowName(type));
        if(type == RowType::Custom) {
            if(auto* tile = qobject_cast<WidgetsFieldTileBase*>(widget)) {
                name = tile->resolvedPresentation() == WidgetsFieldTileBase::Presentation::SwitchRow ? QStringLiteral("SwitchField") : QStringLiteral("Field");
            }
        }
        widget->setProperty("a_drawerRow", name); // the automation (ui_tree): the row type
        addChildWidget(widget); // reparents; taken out of the layout it was in (a .ui layout of an adopted form)
        row.Items.append(new QWidgetItem(widget));
    }
    m_rows.append(row);
    invalidate();
}

void WidgetsDrawerFormLayout::AddStretchRow()
{
    Row row;
    row.Type = RowType::Stretch;
    row.Stretch = 1;
    row.Items.append(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));
    m_rows.append(row);
    invalidate();
}

void WidgetsDrawerFormLayout::addItem(QLayoutItem* item)
{
    Row row;
    row.Type = RowType::Custom;
    row.Items.append(item);
    m_rows.append(row);
    invalidate();
}

QLayoutItem* WidgetsDrawerFormLayout::itemAt(int index) const
{
    if(index < 0) {
        return nullptr;
    }
    for(const auto& row : m_rows) {
        if(index < row.Items.size()) {
            return row.Items.at(index);
        }
        index -= row.Items.size();
    }
    return nullptr;
}

QLayoutItem* WidgetsDrawerFormLayout::takeAt(int index)
{
    if(index < 0) {
        return nullptr;
    }
    for(qint32 r = 0; r < m_rows.size(); ++r) {
        auto& row = m_rows[r];
        if(index < row.Items.size()) {
            QLayoutItem* result = row.Items.takeAt(index);
            if(row.Items.isEmpty()) {
                m_rows.removeAt(r);
            }
            invalidate();
            return result;
        }
        index -= row.Items.size();
    }
    return nullptr;
}

int WidgetsDrawerFormLayout::count() const
{
    qint32 result = 0;
    for(const auto& row : m_rows) {
        result += row.Items.size();
    }
    return result;
}

QSize WidgetsDrawerFormLayout::sizeHint() const
{
    // The narrowest drawer viewport (280 - 2 * 12 - the scroll bar): the form takes the viewport width anyway
    const QMargins margins = contentsMargins();
    const qint32 width = 240 + margins.left() + margins.right();
    return QSize(width, heightForWidth(width));
}

QSize WidgetsDrawerFormLayout::minimumSize() const
{
    return QSize(0, 0); // never wider than the viewport: the rows shrink (captions elide, pairs stack)
}

bool WidgetsDrawerFormLayout::hasHeightForWidth() const
{
    return true;
}

int WidgetsDrawerFormLayout::heightForWidth(int width) const
{
    if(width != m_hfwWidth) {
        m_hfwWidth = width;
        m_hfwHeight = doLayout(QRect(0, 0, width, 0), false);
    }
    return m_hfwHeight;
}

Qt::Orientations WidgetsDrawerFormLayout::expandingDirections() const
{
    for(const auto& row : m_rows) {
        if(row.Stretch > 0) {
            return Qt::Vertical;
        }
    }
    return Qt::Orientations();
}

void WidgetsDrawerFormLayout::invalidate()
{
    m_hfwWidth = -1;
    QLayout::invalidate();
}

void WidgetsDrawerFormLayout::setGeometry(const QRect& rect)
{
    QLayout::setGeometry(rect);
    doLayout(rect, true);
}

qint32 WidgetsDrawerFormLayout::doLayout(const QRect& rect, bool apply) const
{
    const auto& metrics = WidgetsThemeManager::GetInstance().TileMetrics();
    // The rows inside the layout margins (the drawer padding, WidgetsDrawer::form()); a divider runs through them (-12..W+12)
    const QMargins margins = contentsMargins();
    const qint32 width = qMax(0, rect.width() - margins.left() - margins.right());
    const qint32 left = rect.left() + margins.left();
    const bool stackPair = width < 2 * metrics.MinLabelledWidth + 8;

    // The height of each row and its step (the gap under it is step - height)
    struct Placement
    {
        qint32 Height = 0;
        qint32 Step = 0;
        qint32 Stretch = 0;
    };
    QVector<Placement> placements(m_rows.size());
    qint32 total = 0;
    qint32 lastGap = 0;
    qint32 stretches = 0;
    for(qint32 r = 0; r < m_rows.size(); ++r) {
        const Row& row = m_rows.at(r);
        Placement& placement = placements[r];
        QLayoutItem* first = row.Items.value(0);
        if(row.Type == RowType::Stretch) {
            placement.Stretch = row.Stretch;
            stretches += row.Stretch;
            continue;
        }
        bool visible = false;
        for(auto* item : row.Items) {
            visible = visible || isVisibleItem(item);
        }
        if(!visible) {
            continue; // a hidden row: no height, no step, no share of the extra height
        }
        placement.Stretch = row.Stretch;
        stretches += row.Stretch;
        switch(row.Type) {
        case RowType::Switch:
            placement.Height = qMax(metrics.SwitchControl, isVisibleItem(first) ? itemHeight(first, width) : 0);
            placement.Step = qMax(metrics.SwitchPitch, placement.Height);
            break;
        case RowType::SwitchField:
            if(row.Items.size() == 1) {
                placement.Height = itemHeight(first, width);
                placement.Step = qMax(metrics.SwitchFieldPitch, placement.Height);
            } else {
                placement.Height = isVisibleItem(first) ? qMax(metrics.SwitchControl, itemHeight(first, width)) : metrics.SwitchControl;
                placement.Step = qMax(metrics.SwitchFieldPitch, placement.Height);
            }
            break;
        case RowType::Field:
            placement.Height = itemHeight(first, width);
            placement.Step = tileOf(first) != nullptr ? qMax(metrics.FieldPitch, placement.Height) : placement.Height + 16;
            break;
        case RowType::Pair: {
            QLayoutItem* second = row.Items.value(1);
            const qint32 firstHeight = isVisibleItem(first) ? itemHeight(first, width) : 0;
            const qint32 secondHeight = isVisibleItem(second) ? itemHeight(second, width) : 0;
            if(stackPair) {
                placement.Height = (firstHeight > 0 ? qMax(metrics.FieldPitch, firstHeight) : 0) + secondHeight;
                placement.Step = placement.Height + (secondHeight > 0 ? qMax(0, metrics.FieldPitch - secondHeight) : 0);
            } else {
                placement.Height = qMax(firstHeight, secondHeight);
                placement.Step = qMax(metrics.FieldPitch, placement.Height);
            }
        } break;
        case RowType::Titled:
            placement.Height = qMax(metrics.SwitchControl, itemHeight(first, width));
            placement.Step = qMax(metrics.SwitchPitch, placement.Height);
            break;
        case RowType::Divider:
            // v-divider: 1px + mb-2 (the QFrame HLine size hint is 3px: the rows around a divider were 2px further apart)
            placement.Height = 1;
            placement.Step = placement.Height + 8;
            break;
        case RowType::Section:
            // Spec A 2.3: the section caption 22px + 8 (step 30), the sub-section 18px + 8 (step 26), whatever the label hint is
            // (the QSS min-height of the caption made it 29px: step 37, SD4-01)
            placement.Height = metrics.SectionHeight;
            placement.Step = placement.Height + 8;
            break;
        case RowType::SubSection:
            placement.Height = metrics.SubSectionHeight;
            placement.Step = placement.Height + 8;
            break;
        case RowType::Button:
            placement.Height = itemHeight(first, width);
            placement.Step = placement.Height + 8;
            break;
        case RowType::Radio:
        case RowType::Grid:
            placement.Height = itemHeight(first, width);
            placement.Step = placement.Height + 16;
            break;
        default: { // Custom
            placement.Height = itemHeight(first, width);
            placement.Step = placement.Height;
            if(auto* tile = tileOf(first)) {
                switch(tile->resolvedPresentation()) {
                case WidgetsFieldTileBase::Presentation::SwitchRow:
                    placement.Step = qMax(metrics.SwitchFieldPitch, placement.Height);
                    break;
                case WidgetsFieldTileBase::Presentation::Compact:
                    placement.Step = placement.Height + (tile->contentsMargins().bottom() > 0 ? 0 : 16);
                    break;
                default:
                    placement.Step = qMax(metrics.FieldPitch, placement.Height);
                    break;
                }
            }
        } break;
        }
        total += placement.Step;
        lastGap = placement.Step - placement.Height;
    }
    total -= lastGap; // no gap under the last row

    if(!apply) {
        return total;
    }

    // The rest of the height goes to the stretched rows (an adopted form, AddStretch)
    qint32 extra = rect.height() - total;
    qint32 y = rect.top();
    for(qint32 r = 0; r < m_rows.size(); ++r) {
        const Row& row = m_rows.at(r);
        Placement placement = placements.at(r);
        if(extra > 0 && stretches > 0 && placement.Stretch > 0) {
            const qint32 share = extra * placement.Stretch / stretches;
            extra -= share;
            stretches -= placement.Stretch;
            placement.Height += share;
            placement.Step += share;
        }
        QLayoutItem* first = row.Items.value(0);
        switch(row.Type) {
        case RowType::Stretch:
            break;
        case RowType::Switch: {
            // The switch over the row, a trailing widget (a pin button) at the right edge centered on the control
            QLayoutItem* trailing = row.Items.value(1);
            qint32 trailingWidth = 0;
            if(isVisibleItem(trailing)) {
                const QSize size = trailing->sizeHint().boundedTo(trailing->maximumSize()).expandedTo(trailing->minimumSize());
                trailingWidth = qMin(width, size.width());
                trailing->setGeometry(QRect(left + width - trailingWidth, y + metrics.SwitchControl / 2 - size.height() / 2, trailingWidth, size.height()));
            }
            if(isVisibleItem(first)) {
                const qint32 switchWidth = trailingWidth > 0 ? qMax(0, width - trailingWidth - metrics.AppendSpacing * 2) : width;
                first->setGeometry(QRect(left, y, switchWidth, placement.Height));
            }
        } break;
        case RowType::SwitchField:
            if(row.Items.size() == 1) {
                if(isVisibleItem(first)) {
                    first->setGeometry(QRect(left, y, width, placement.Height));
                }
            } else {
                QLayoutItem* value = row.Items.value(1);
                const qint32 column = qFloor(width * row.Split);
                const qint32 valueWidth = qMin(width, qMax(metrics.MinCompactWidth, column));
                const qint32 captionWidth = qMax(0, qMin(column, width - valueWidth - metrics.AppendSpacing));
                if(isVisibleItem(first)) {
                    first->setGeometry(QRect(left, y, isVisibleItem(value) ? captionWidth : width, placement.Height));
                }
                if(isVisibleItem(value)) {
                    // The value box centered on the switch control (Cloud align-start: 5px higher; aligned on purpose, spec A 2.3)
                    const qint32 height = value->sizeHint().height();
                    const QMargins margins = boxMargins(value);
                    const qint32 box = height - margins.top() - margins.bottom();
                    const qint32 top = y + metrics.SwitchControl / 2 - box / 2 - margins.top();
                    value->setGeometry(QRect(left + width - valueWidth, top, valueWidth, height));
                }
            }
            break;
        case RowType::Pair: {
            QLayoutItem* second = row.Items.value(1);
            if(stackPair) {
                qint32 top = y;
                if(isVisibleItem(first)) {
                    const qint32 height = itemHeight(first, width);
                    first->setGeometry(QRect(left, top, width, height));
                    top += qMax(metrics.FieldPitch, height);
                }
                if(isVisibleItem(second)) {
                    second->setGeometry(QRect(left, top, width, itemHeight(second, width)));
                }
            } else {
                const qint32 column = qFloor(width * row.Split);
                if(isVisibleItem(first)) {
                    first->setGeometry(QRect(left, y, column, itemHeight(first, column)));
                }
                if(isVisibleItem(second)) {
                    second->setGeometry(QRect(left + width - column, y, column, itemHeight(second, column)));
                }
            }
        } break;
        case RowType::Divider:
            // v-divider in div.mx-n3: over the whole drawer width, through the padding (spec A 2.3, DR4-06 / CR4-03)
            if(isVisibleItem(first)) {
                first->setGeometry(QRect(rect.left(), y, rect.width(), placement.Height));
            }
            break;
        default:
            if(isVisibleItem(first)) {
                first->setGeometry(QRect(left, y, width, placement.Height));
            }
            break;
        }
        y += placement.Step;
    }
    return total;
}

// ---------------- WidgetsDrawerForm ----------------

WidgetsDrawerForm::WidgetsDrawerForm(QWidget* parent)
    : Super(parent)
    , m_layout(nullptr)
{
    setProperty("a_filledForm", true); // before the rows: the tiles are filled tiles (Cloud DrawerWithSettings in .ai-filled-form)
    m_layout = new WidgetsDrawerFormLayout(this);
}

QCheckBox* WidgetsDrawerForm::AddSwitch(const QString& text, QWidget* trailing)
{
    return AddSwitch(new QCheckBox(text), trailing);
}

QCheckBox* WidgetsDrawerForm::AddSwitch(QCheckBox* existing, QWidget* trailing)
{
    Q_ASSERT(existing != nullptr);
    WidgetsElideCaption(existing); // spec A Q2: one line, elided with the tooltip
    QVector<QWidget*> widgets{ existing };
    if(trailing != nullptr) {
        widgets.append(trailing);
    }
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::Switch, widgets);
    return existing;
}

QCheckBox* WidgetsDrawerForm::AddSwitchField(const QString& text, QWidget* value, SwitchField options)
{
    return AddSwitchField(new QCheckBox(text), value, options);
}

QCheckBox* WidgetsDrawerForm::AddSwitchField(QCheckBox* existing, QWidget* value, SwitchField options)
{
    Q_ASSERT(existing != nullptr && value != nullptr);
    WidgetsElideCaption(existing); // the 48% column (~117px): "Interpolation Step" elides on one line with the tooltip (spec A Q2)
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::SwitchField, { existing, value }, 0, options.split);
    if(options.disableWhenOff) {
        value->setEnabled(existing->isChecked());
        connect(existing, &QCheckBox::toggled, value, &QWidget::setEnabled);
    }
    return existing;
}

void WidgetsDrawerForm::AddSwitchField(WidgetsFieldTileBase* checkableTile)
{
    Q_ASSERT(checkableTile != nullptr);
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::SwitchField, { checkableTile });
}

void WidgetsDrawerForm::addFieldRow(QWidget* tile)
{
    Q_ASSERT(tile != nullptr);
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::Field, { tile });
}

void WidgetsDrawerForm::AddPair(QWidget* left, QWidget* right)
{
    Q_ASSERT(left != nullptr && right != nullptr);
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::Pair, { left, right });
}

QWidget* WidgetsDrawerForm::AddTitled(const QString& text, QWidget* trailing)
{
    Q_ASSERT(trailing != nullptr);
    // DrawerPropertiesItem title: the caption (mr-2 text-no-wrap), the spacer, the control at the right edge
    auto* row = new QWidget();
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    auto* caption = new QLabel(text);
    caption->setObjectName(QStringLiteral("TitledCaption"));
    layout->addWidget(caption, 1);
    layout->addWidget(trailing, 0, Qt::AlignVCenter);
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::Titled, { row });
    return row;
}

QLabel* WidgetsDrawerForm::AddSection(const QString& text, Section level)
{
    auto* label = new QLabel(text);
    if(level == Section::Main) {
        label->setProperty("a_section", true); // web.qss: the 14px section caption in textSecondary (LabelProp: v-label, medium emphasis)
        m_layout->AddRow(WidgetsDrawerFormLayout::RowType::Section, { label });
    } else {
        label->setProperty("a_subSection", true); // web.qss: 11px in textSecondary (Cloud fontSize .8rem: "Vertical", "Horizontal")
        QFont font = label->font();
        font.setPixelSize(11);
        label->setFont(font);
        m_layout->AddRow(WidgetsDrawerFormLayout::RowType::SubSection, { label });
    }
    return label;
}

QFrame* WidgetsDrawerForm::AddDivider()
{
    auto* line = new QFrame();
    line->setFrameShape(QFrame::HLine); // web.qss: the drawer section line (@cTheme.border)
    // The 1px row is painted here in the border token of the theme (read on paint: it follows the theme / mode). The frame line (a
    // sunken HLine 3px high clipped to 1px) and the QSS background both stayed in the drawer color (DR4-06 / R4-11).
    line->setFrameShadow(QFrame::Plain);
    line->setLineWidth(0);
    line->setMidLineWidth(0);
    WidgetWrapper(line).AddEventFilter([line](QObject*, QEvent* event) {
        if(event->type() != QEvent::Paint) {
            return false;
        }
        QPainter painter(line);
        painter.fillRect(line->rect(), WidgetsThemeManager::GetInstance().Token(QStringLiteral("border")));
        return true;
    });
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::Divider, { line });
    return line;
}

QButtonGroup* WidgetsDrawerForm::AddRadioGroup(const QStringList& texts)
{
    // The web radioGroupWrapper "pa-2" of the target / boundary cards: the nested card plate, 32px between the radios (mr-8)
    auto* plate = new QFrame();
    plate->setProperty("a_radioRow", true); // web.qss: the plate
    plate->setAttribute(Qt::WA_StyledBackground);
    auto* row = new QHBoxLayout(plate);
    row->setContentsMargins(8, 8, 8, 8);
    row->setSpacing(32);
    auto* group = new QButtonGroup(plate);
    group->setExclusive(true);
    qint32 id = 0;
    for(const auto& text : texts) {
        auto* button = new QRadioButton(text);
        button->setObjectName(QString(text).remove(QLatin1Char(' ')));
        row->addWidget(button);
        group->addButton(button, id++);
    }
    row->addStretch(1);
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::Radio, { plate });
    return group;
}

QPushButton* WidgetsDrawerForm::AddButton(const QString& text, const QIcon& icon)
{
    auto* button = new QPushButton(icon, text);
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::Button, { button });
    return button;
}

QGridLayout* WidgetsDrawerForm::AddGrid(qint32 columns)
{
    Q_ASSERT(columns > 0);
    auto* container = new QWidget();
    container->setObjectName(QStringLiteral("DrawerFieldGrid")); // web.qss: no bottom margin of the fields inside
    auto* grid = new QGridLayout(container);
    grid->setContentsMargins(0, 0, 0, 0); // the 16px under the grid: the row step
    grid->setHorizontalSpacing(24);
    grid->setVerticalSpacing(12);
    for(qint32 column = 0; column < columns; ++column) {
        grid->setColumnStretch(column, 1); // equal columns
    }
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::Grid, { container });
    return grid;
}

void WidgetsDrawerForm::AddCustom(QWidget* widget, qint32 stretch)
{
    Q_ASSERT(widget != nullptr);
    m_layout->AddRow(WidgetsDrawerFormLayout::RowType::Custom, { widget }, stretch);
}

void WidgetsDrawerForm::AddStretch()
{
    m_layout->AddStretchRow();
}
