#include "widgetsresizableheaderattachment.h"

#include <QTableView>
#include <QWidgetAction>
#include <QMenu>
#include <QPushButton>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QApplication>
#include <QPainter>
#include <QStyleOptionHeader>

#include <SharedModule/hacks.h>

#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/Actions/widgetsglobaltableactionsscope.h"
#include "WidgetsModule/Managers/widgetsstandardtableheadermanager.h"
#include "WidgetsModule/TableViews/widgetstableviewbase.h"
#include "widgetsresizableheaderattachmentshowcolumnswidget.h"

class WidgetsResizableHeaderAttachmentShowColumnsButton : public QPushButton
{
    Q_OBJECT
    using Super = QPushButton;
public:
    WidgetsResizableHeaderAttachmentShowColumnsButton(QWidget* parent = nullptr)
        : Super(parent)
        , m_current(nullptr)
        , m_currentSection(-1)
        , m_blockHide(false)
    {
        setObjectName("ColumnsSelector");
        WidgetAbstractButtonWrapper(this).SetControl(ButtonRole::Icon).SetIcon(ActionIcons::Burger);
        auto* menu = new QMenu(this);
        auto* actionWidget = new QWidgetAction(menu);
        actionWidget->setDefaultWidget(m_widget = new WidgetsResizableHeaderAttachmentShowColumnsWidget());
        menu->addAction(actionWidget);
        setMenu(menu);

        connect(qApp, &QApplication::aboutToQuit, [this] {
            delete this;
        });
        connect(menu, &QMenu::aboutToShow, [this]{
            m_blockHide = true;
        });
        connect(menu, &QMenu::aboutToHide, [this]{
            m_blockHide = false;
            Hide();
        });
    }

    void Show(QHeaderView* tv, qint32 logicalIndex, const DescTableViewParams& params)
    {
        if(m_current == tv && logicalIndex == m_currentSection) {
            return;
        }
        m_current = tv;
        m_currentSection = logicalIndex;
        m_connections.Clear();
        m_widget->SetHeaderView(tv, params, logicalIndex);
        auto x = tv->sectionViewportPosition(logicalIndex);
        auto w = tv->sectionSize(logicalIndex);
        auto h = tv->height();
        auto sizeHint = this->sizeHint();
        // UT5-05: the button covered the title ("TVD (u"): it goes to the side opposite to the title alignment (the left end of
        // a right-aligned number title, the right end otherwise) and the hovered section keeps its room free (paintSection
        // elides the title before it if the title is that wide)
        bool left = false;
        if(const auto* table = qobject_cast<const WidgetsTableViewBase*>(tv->parentWidget())) {
            left = table->ResolvedColumnKind(logicalIndex).Kind == WidgetsColumnKind::Number;
        }
        static constexpr qint32 Gap = 5;
        auto px = left ? x + Gap : x + w - sizeHint.width() - Gap;
        auto py = (h - sizeHint.height()) / 2;
        setMenuRoom(tv, logicalIndex, left, sizeHint.width() + 2 * Gap);
        setParent(tv);
        move(px,py);
        show();
        m_connections.connect(tv->parentWidget(), &QWidget::destroyed, [this]{
            m_blockHide = false;
            Hide();
        });
    }

    void Hide()
    {
        if(m_blockHide) {
            return;
        }
        if(m_current != nullptr) {
            setMenuRoom(m_current, -1, false, 0);
        }
        m_current = nullptr;
        m_currentSection = -1;
        setParent(nullptr);
        m_widget->SetHeaderView(nullptr, DescTableViewParams());
        hide();
    }

private:
    // The section under the button and the room it takes (read by WidgetsResizableHeaderAttachment::paintSection)
    static void setMenuRoom(QHeaderView* header, qint32 logicalIndex, bool left, qint32 room)
    {
        if(header->property("w_menuSection").toInt() == logicalIndex && header->property("w_menuRoom").toInt() == (left ? -room : room)) {
            return;
        }
        header->setProperty("w_menuSection", logicalIndex);
        header->setProperty("w_menuRoom", left ? -room : room); // negative: at the left end
        header->viewport()->update();
    }

    WidgetsResizableHeaderAttachmentShowColumnsWidget* m_widget;
    QtLambdaConnections m_connections;
    QHeaderView* m_current;
    qint32 m_currentSection;
    bool m_blockHide;
};

WidgetsResizableHeaderAttachment::WidgetsResizableHeaderAttachment(Qt::Orientation orientation, QTableView* parent, const DescTableViewParams& params)
    : Super(orientation, parent)
{
    // TextWordWrap stays for the Qt painting paths, the line count is decided by the column layout (at most 2)
    qint32 alignment = Qt::AlignVCenter | Qt::AlignLeft | Qt::TextWordWrap;
    setDefaultAlignment((Qt::Alignment)alignment);
    // The horizontal header never stretches its last section: WidgetsColumnLayout owns the widths (B_columns.md 2.7); the
    // free width goes to the text columns, a filler stays at the right otherwise
    setStretchLastSection(orientation == Qt::Horizontal ? false : params.StretchLastSection);
    setSectionsMovable(params.SectionsMovable);
    setSectionsClickable(params.SectionsClickable);
    setHighlightSections(params.HighlightSections);

    setDropIndicatorShown(params.DropIndicatorShown);
    setSortIndicatorShown(params.SortIndicatorShown);
    // 16: the narrowest control column is set by the layout (DragHandle 32); 26 was the floor of the old drag columns
    setMinimumSectionSize(16);
}

void WidgetsResizableHeaderAttachment::SetHeaderLines(qint32 lines)
{
    lines = qBound(1, lines, 2);
    if(m_headerLines == lines) {
        return;
    }
    m_headerLines = lines;
    // The cached size hint of the header is dropped (QHeaderView::headerDataChanged invalidates it), the table takes the new
    // height in its updateGeometries (called by the layout right after)
    if(count() > 0) {
        headerDataChanged(orientation(), 0, 0);
    }
    updateGeometry();
}

WidgetsResizableHeaderAttachment::~WidgetsResizableHeaderAttachment()
{

}

QMenu* WidgetsResizableHeaderAttachment::CreateShowColumsMenu(QHeaderView* hv, const DescTableViewParams& params)
{
    QTableView* table = qobject_cast<QTableView*> (hv->parentWidget());
    Q_ASSERT(table != nullptr);
    hv->setMouseTracking(true);
    if(hv->orientation() == Qt::Horizontal) {
        WidgetWrapper(hv->viewport()).AddEventFilter([hv, params, table](QObject*, QEvent* e) {
            static auto* hoverButton = new WidgetsResizableHeaderAttachmentShowColumnsButton;
            if(e->type() == QEvent::MouseMove) {
                // The mouse over the header is not over the table viewport (siblings). The viewport may miss its Leave when
                // the mouse goes out through the header (the columns button shown under the cursor synthesizes enter / leave):
                // its hover row and the row pane (WidgetsAbstractViewRowAttachment) would stay. Delivered once
                auto* viewport = table->viewport();
                if(viewport->testAttribute(Qt::WA_UnderMouse)) {
                    viewport->setAttribute(Qt::WA_UnderMouse, false);
                    QHoverEvent hoverLeave(QEvent::HoverLeave, QPointF(-1, -1), QPointF(-1, -1));
                    QCoreApplication::sendEvent(viewport, &hoverLeave);
                    QEvent leave(QEvent::Leave);
                    QCoreApplication::sendEvent(viewport, &leave);
                }
                auto* me = static_cast<QMouseEvent*>(e);
                auto logicalIndex = hv->logicalIndexAt(me->pos());
                hoverButton->Show(hv, logicalIndex, params);
            } else if(e->type() == QEvent::Leave) {
                if(qApp->widgetAt(QCursor::pos()) != hoverButton) {
                    hoverButton->Hide();
                }
            } else if(e->type() == QEvent::ContextMenu) {
                // A right click on a title opens the column menu of that column (UT4-08: only the small hover button did)
                auto* contextEvent = static_cast<QContextMenuEvent*>(e);
                const qint32 logicalIndex = hv->logicalIndexAt(contextEvent->pos());
                if(logicalIndex >= 0) {
                    hoverButton->Show(hv, logicalIndex, params);
                    hoverButton->showMenu();
                    return true;
                }
            }
            return false;
        });
    }
    auto* result = MenuWrapper(table).AddPreventedFromClosingMenu(hv->orientation() == Qt::Horizontal ? tr("Show Columns") : tr("Show Rows"));
    connect(result, &QMenu::aboutToShow, [table, result, params, hv]{
        result->clear();
        MenuWrapper wrapper(result);

        auto* model = table->model();
        for(int i=0; i < hv->count(); ++i){
            auto foundIt = params.ColumnsParams.find(i);
            if(foundIt != params.ColumnsParams.end()){
                if(!foundIt->CanBeHidden) {
                    continue;
                }
            }
            auto title = model->headerData(i, hv->orientation()).toString();
            wrapper.AddCheckboxAction(title, !hv->isSectionHidden(i), [hv, i](bool checked){
                hv->setSectionHidden(i, !checked);
                WidgetsStandardTableHeaderManager::GetInstance().NotifyUserAction(hv); // a user action: saved (HeaderState v2)
            });
        }
        auto oldActions = result->actions();
        wrapper.AddAction(tr("Select All"), [oldActions]{
            for(auto* action : oldActions) {
                if(!action->isChecked()) {
                    action->trigger();
                }
            }
        });
        wrapper.AddAction(tr("Deselect All"), [oldActions]{
            for(auto* action : oldActions) {
                if(action->isChecked()) {
                    action->trigger();
                }
            }
        });
        wrapper.AddAction(tr("Swap Selections"), [oldActions]{
            for(auto* action : oldActions) {
                action->trigger();
            }
        });
    });
    return result;
}

QSize WidgetsResizableHeaderAttachment::sectionSizeFromContents(int logicalIndex) const
{
    if(orientation() != Qt::Horizontal || model() == nullptr) {
        return Super::sectionSizeFromContents(logicalIndex);
    }
    // The height of the line count of the whole header (B_columns.md 2.4), never from the current width of the section (G4:
    // the old wrap by sectionSize made the measurement depend on its own result). The style adds the QSS paddings / min-height.
    QStyleOptionHeader opt;
    initStyleOption(&opt);
    opt.section = logicalIndex;
    opt.text = m_headerLines > 1 ? QStringLiteral("Xg\nXg") : QStringLiteral("Xg");
    opt.fontMetrics = QFontMetrics(font());
    opt.sortIndicator = QStyleOptionHeader::None;
    return style()->sizeFromContents(QStyle::CT_HeaderSection, &opt, QSize(), this);
}

void WidgetsResizableHeaderAttachment::paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const
{
    if(orientation() != Qt::Horizontal || model() == nullptr || !rect.isValid()) {
        Super::paintSection(painter, rect, logicalIndex);
        return;
    }
    painter->save();
    painter->setFont(font());

    // The section itself (QSS ::section background and the line under it) without text and arrow
    QStyleOptionHeader opt;
    initStyleOption(&opt);
    if(isEnabled()) {
        opt.state |= QStyle::State_Enabled;
    }
    if(window()->isActiveWindow()) {
        opt.state |= QStyle::State_Active;
    }
    opt.rect = rect;
    opt.section = logicalIndex;
    opt.orientation = Qt::Horizontal;
    const qint32 visual = visualIndex(logicalIndex);
    qint32 firstShown = 0;
    while(firstShown < count() && isSectionHidden(Super::logicalIndex(firstShown))) {
        ++firstShown;
    }
    qint32 lastShown = count() - 1;
    while(lastShown >= 0 && isSectionHidden(Super::logicalIndex(lastShown))) {
        --lastShown;
    }
    opt.position = firstShown == lastShown ? QStyleOptionHeader::OnlyOneSection
                 : visual == firstShown ? QStyleOptionHeader::Beginning
                 : visual == lastShown ? QStyleOptionHeader::End : QStyleOptionHeader::Middle;
    opt.selectedPosition = QStyleOptionHeader::NotAdjacent;
    opt.text.clear();
    opt.icon = QIcon();
    opt.sortIndicator = QStyleOptionHeader::None;
    const QVariant background = model()->headerData(logicalIndex, Qt::Horizontal, Qt::BackgroundRole);
    if(background.canConvert<QBrush>()) {
        opt.palette.setBrush(QPalette::Button, qvariant_cast<QBrush>(background));
        opt.palette.setBrush(QPalette::Window, qvariant_cast<QBrush>(background));
        painter->setBrushOrigin(opt.rect.topLeft());
    }
    style()->drawControl(QStyle::CE_HeaderSection, &opt, painter, this);

    // The kind decides the alignment and the right padding (one source with the cells and the layout)
    WidgetsColumnKind kind = WidgetsColumnKind::Text;
    qint32 rowPane = 0;
    if(const auto* table = qobject_cast<const WidgetsTableViewBase*>(parentWidget())) {
        kind = table->ResolvedColumnKind(logicalIndex).Kind;
        rowPane = visual == lastShown && table->IsColumnLayoutOverflow() ? table->GetRowPaneReserve() : 0;
    }
    Qt::Alignment horizontal = Qt::AlignLeft;
    if(kind == WidgetsColumnKind::Number) {
        horizontal = Qt::AlignRight;
    } else if(kind == WidgetsColumnKind::Control) {
        horizontal = Qt::AlignHCenter;
    } else {
        const QVariant alignment = model()->headerData(logicalIndex, Qt::Horizontal, Qt::TextAlignmentRole);
        if(alignment.isValid()) {
            horizontal = Qt::Alignment(alignment.toInt()) & Qt::AlignHorizontal_Mask;
        }
        if(!horizontal) {
            horizontal = Qt::AlignLeft;
        }
    }
    const qint32 rightPadding = kind == WidgetsColumnKind::Number ? m_numberPaddingRight : m_sectionPaddingRight;
    // The last column of a scrolled table carries the row pane strip (WidgetsColumnLayout case 4): its title ends before the
    // strip, as its values do
    QRect content = rect.adjusted(m_sectionPaddingLeft, 0, -rightPadding - qMin(rowPane, qMax(0, rect.width() - m_sectionPaddingLeft - rightPadding)), 0);
    // The column menu button over this section (hovered): the title keeps out of its room (UT5-05)
    const QVariant menuSection = property("w_menuSection");
    if(menuSection.isValid() && menuSection.toInt() == logicalIndex) {
        const qint32 room = property("w_menuRoom").toInt();
        if(room < 0) {
            content.setLeft(qMax(content.left(), rect.left() - room));
        } else if(room > 0) {
            content.setRight(qMin(content.right(), rect.right() - room));
        }
    }
    if(content.width() <= 0) {
        painter->restore();
        return;
    }

    const QString text = model()->headerData(logicalIndex, Qt::Horizontal, Qt::DisplayRole).toString();
    const QIcon icon = qvariant_cast<QIcon>(model()->headerData(logicalIndex, Qt::Horizontal, Qt::DecorationRole));
    if(text.isEmpty()) {
        // A control column: an empty title or its icon in the middle
        if(!icon.isNull()) {
            const QSize size(m_sortArrowSize, m_sortArrowSize);
            icon.paint(painter, QStyle::alignedRect(layoutDirection(), Qt::AlignCenter, size, rect));
        }
        painter->restore();
        return;
    }

    // The sort arrow never moves the title (UT4-09: the title jumped 20 px on a sort and no longer lined up with its values):
    // the title keeps the place it has without the arrow, aligned as its values; the arrow (16 px + 4) goes into the room the
    // layout reserves in every sortable column - before a right-aligned (number) title, after a left-aligned / centered one.
    const bool sortable = isSortIndicatorShown() && sectionsClickable();
    const bool sorted = isSortIndicatorShown() && sortIndicatorSection() == logicalIndex;
    const qint32 arrowRoom = sortable ? m_sortArrowSize + m_sortArrowSpacing : 0;
    const qint32 textWidth = qMax(0, content.width() - arrowRoom);
    const QFontMetrics metrics(painter->font());
    auto advance = [&metrics](const QString& line) { return metrics.horizontalAdvance(line); };
    // At most two lines (the layout wrapped the header) or one; the last line is elided
    QStringList lines;
    if(text.contains(QLatin1Char('\n'))) {
        lines = text.split(QLatin1Char('\n')).mid(0, 2);
    } else if(m_headerLines > 1 && advance(text) > textWidth) {
        const QStringList words = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        qint32 fitting = 1;
        for(qint32 i = 1; i < words.size(); ++i) {
            if(advance(words.mid(0, i + 1).join(QLatin1Char(' '))) > textWidth) {
                break;
            }
            fitting = i + 1;
        }
        lines.append(words.mid(0, fitting).join(QLatin1Char(' ')));
        if(fitting < words.size()) {
            lines.append(words.mid(fitting).join(QLatin1Char(' ')));
        }
    } else {
        lines.append(text);
    }
    qint32 linesWidth = 0;
    for(auto& line : lines) {
        line = metrics.elidedText(line, Qt::ElideRight, textWidth);
        linesWidth = qMax(linesWidth, advance(line));
    }
    const qint32 textBlock = qMin(textWidth, linesWidth);
    qint32 x = content.left();
    if(horizontal & Qt::AlignRight) {
        x = content.right() + 1 - textBlock;
    } else if(horizontal & Qt::AlignHCenter) {
        x = content.left() + (textWidth - textBlock) / 2;
    }
    if(sorted) {
        const bool before = (horizontal & Qt::AlignRight) != 0;
        const qint32 arrowX = before ? x - m_sortArrowSpacing - m_sortArrowSize : x + textBlock + m_sortArrowSpacing;
        QStyleOptionHeader arrow = opt;
        arrow.rect = QRect(arrowX, rect.top() + (rect.height() - m_sortArrowSize) / 2, m_sortArrowSize, m_sortArrowSize);
        arrow.sortIndicator = sortIndicatorOrder() == Qt::AscendingOrder ? QStyleOptionHeader::SortDown : QStyleOptionHeader::SortUp;
        style()->drawPrimitive(QStyle::PE_IndicatorHeaderArrow, &arrow, painter, this);
    }
    QStyleOptionHeader label = opt;
    label.rect = QRect(x, rect.top(), textBlock, rect.height());
    label.text = lines.join(QLatin1Char('\n'));
    label.textAlignment = horizontal | Qt::AlignVCenter;
    label.icon = QIcon();
    const QVariant foreground = model()->headerData(logicalIndex, Qt::Horizontal, Qt::ForegroundRole);
    if(foreground.canConvert<QBrush>()) {
        label.palette.setBrush(QPalette::ButtonText, qvariant_cast<QBrush>(foreground));
    }
    style()->drawControl(QStyle::CE_HeaderLabel, &label, painter, this);
    painter->restore();
}

#include "widgetsresizableheaderattachment.moc"
