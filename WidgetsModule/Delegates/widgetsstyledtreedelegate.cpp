#include "widgetsstyledtreedelegate.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QPainter>
#include <QPainterPath>

#include "WidgetsModule/Attachments/widgetsabstractviewrowattachment.h"
#include "WidgetsModule/TableViews/widgetsstyledtreeview.h"

namespace {
// Row highlight: from the inset left edge to the right, centered on the row (the gap is split above and below).
// Compact (narrow panel): the same highlight cut to a square of its height, rounded on the right.
QRectF highlightRect(const QRect& rowRect, qint32 inset, const WidgetsStyledTreeView* view, bool compact)
{
    const qint32 spacingTop = view->HighlightSpacing / 2;
    QRectF rect(rowRect.adjusted(inset, spacingTop, 0, -(view->HighlightSpacing - spacingTop)));
    if(compact) {
        rect.setWidth(rect.height());
    }
    return rect;
}
}

WidgetsStyledTreeDelegate::WidgetsStyledTreeDelegate(QObject* parent)
    : Super(parent)
{}

void WidgetsStyledTreeDelegate::AddAttachment(const WidgetsAbstractViewRowAttachment* attachment)
{
    Q_ASSERT(attachment != nullptr);
    m_attachments.append(attachment);
}

void WidgetsStyledTreeDelegate::AddCheckedIcon(const WidgetsAbstractViewRowAttachment* attachment, const QAbstractButton* button,
                                               const QIcon& icon, const FIndexPredicate& isOn)
{
    Q_ASSERT(attachment != nullptr && button != nullptr && isOn != nullptr);
    m_checkedIcons.append({ attachment, button, icon, isOn });
}

QStyle::State WidgetsStyledTreeDelegate::rowState(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QStyle::State state = option.state;
    // QTreeView marks expanded rows open, and after expandAll() leaves too: only a row with children is open by expansion.
    if(!ExpandedIsOpen || !index.model()->hasChildren(index)) {
        state &= ~QStyle::State_Open;
    }
    if(IsOpenRow != nullptr && IsOpenRow(index)) {
        state |= QStyle::State_Open;
    }
    return state;
}

qint32 WidgetsStyledTreeDelegate::highlightInset(const WidgetsStyledTreeView* view, const QModelIndex& index) const
{
    return view->RowInset + (index.parent().isValid() ? view->ChildHighlightInset : 0);
}

void WidgetsStyledTreeDelegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const
{
    Super::initStyleOption(option, index);
    // Open row: the icon in the text color of the open row (QSS ::item:open - @cTheme.selectionText), as Cloud draws the
    // icon of the selected item (white on the accent of light mode, where the accent On state was invisible); the On state
    // pixmap if the theme has no such color.
    if((option->state & QStyle::State_Open) && !option->icon.isNull()) {
        const QColor color = SelectionTextColor();
        option->icon = color.isValid() ? ColoredIcon(option->icon, option->decorationSize, color, QIcon::On)
                                       : QIcon(option->icon.pixmap(option->decorationSize, QIcon::Normal, QIcon::On));
    }
}

void WidgetsStyledTreeDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    auto optCopy = option;
    optCopy.state = rowState(option, index);
    const bool section = isSection(index);
    const auto* view = qobject_cast<const WidgetsStyledTreeView*>(option.widget);
    if(view != nullptr) {
        if(!section) {
            paintHighlight(painter, optCopy, index, view);
        } else {
            if(view->SectionTextColor.isValid()) {
                optCopy.palette.setColor(QPalette::Text, view->SectionTextColor);
            }
            if(view->SectionFontSize > 0) {
                optCopy.font.setPixelSize(view->SectionFontSize);
            }
        }
        // Background is drawn: the style gets only :open (text color), without background and frame states.
        optCopy.state &= ~(QStyle::State_MouseOver | QStyle::State_Selected | QStyle::State_HasFocus);
    }
    if(view != nullptr) {
        optCopy.rect.setLeft(optCopy.rect.left() + view->RowInset); // the content starts at the row inset (sections too)
        if(section) {
            optCopy.rect.setLeft(optCopy.rect.left() + view->SectionTextOffset);
        }
    }
    const auto* itemView = qobject_cast<const QAbstractItemView*>(option.widget);
    if(!Compact && !section && itemView != nullptr) {
        for(const auto* attachment : m_attachments) {
            const qint32 reserved = attachment->ReservedWidth(itemView);
            if(attachment->GetSide() == WidgetsAbstractViewRowAttachment::Side::Left) {
                optCopy.rect.setLeft(optCopy.rect.left() + reserved);
            } else {
                optCopy.rect.setRight(qMin(optCopy.rect.right(), itemView->viewport()->width() - reserved));
            }
        }
    }
    if(view != nullptr && !section) {
        // The icon in the center of a square of the highlight height at the highlight left edge (as in an icon button):
        // the style adds its own margins to QSS padding, so the content is moved by the difference from the real icon place.
        // The icon column inset (not the background inset of special rows like bookmarks).
        auto probe = optCopy;
        initStyleOption(&probe, index);
        if((probe.features & QStyleOptionViewItem::HasDecoration) && !probe.icon.isNull()) {
            const QRect iconRect = option.widget->style()->subElementRect(QStyle::SE_ItemViewItemDecoration, &probe, option.widget);
            const QRectF square = highlightRect(option.rect, WidgetsStyledTreeDelegate::highlightInset(view, index), view, true);
            const qint32 wantedLeft = qRound(square.left() + (square.width() - iconRect.width()) / 2.0);
            optCopy.rect.setLeft(optCopy.rect.left() + wantedLeft - iconRect.left());
        }
    }
    if(Compact && view != nullptr) {
        // The row as in the full tree (the icon where the style places it with text), cut at the right edge of the highlight square.
        const QRectF square = highlightRect(option.rect, highlightInset(view, index), view, true);
        painter->save();
        painter->setClipRect(QRectF(QPointF(option.rect.left(), option.rect.top()), QPointF(square.right(), option.rect.bottom() + 1)));
        paintContent(painter, optCopy, index);
        painter->restore();
    } else {
        paintContent(painter, optCopy, index);
    }
    if(!Compact && !section) {
        paintCheckedIcons(painter, option, index);
    }
}

void WidgetsStyledTreeDelegate::paintContent(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    Super::paint(painter, option, index);
}

void WidgetsStyledTreeDelegate::paintHighlight(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index,
                                               const WidgetsStyledTreeView* view) const
{
    QColor color;
    if(option.state & QStyle::State_Open) {
        color = view->HighlightOpenColor;
    } else if(option.state & QStyle::State_MouseOver) {
        color = view->HighlightHoverColor;
    }
    if(!color.isValid() || color.alpha() == 0) {
        return;
    }
    const QRectF rect = highlightRect(option.rect, highlightInset(view, index), view, Compact);
    QPainterPath path;
    path.addRoundedRect(rect, view->HighlightRadius, view->HighlightRadius);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->fillPath(path, color);
    painter->restore();
}

void WidgetsStyledTreeDelegate::paintCheckedIcons(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    const auto* itemView = qobject_cast<const QAbstractItemView*>(option.widget);
    if(itemView == nullptr) {
        return;
    }
    // On the open row the checked icons take its text color, as its icon (the accent On state is lost on the light accent)
    const QColor openColor = (rowState(option, index) & QStyle::State_Open) ? SelectionTextColor() : QColor();
    for(const auto& checkedIcon : m_checkedIcons) {
        if(checkedIcon.Button == nullptr || checkedIcon.Attachment->IsShownOn(index) || !checkedIcon.IsOn(index)) {
            continue; // the pane is over the row: the button draws itself
        }
        const QRect buttonRect = checkedIcon.Attachment->ChildRect(checkedIcon.Button, itemView, option.rect);
        if(buttonRect.isEmpty()) {
            continue;
        }
        QRect iconRect(QPoint(0, 0), checkedIcon.Button->iconSize());
        iconRect.moveCenter(buttonRect.center());
        if(openColor.isValid()) {
            ColoredIcon(checkedIcon.Icon, iconRect.size(), openColor, QIcon::On).paint(painter, iconRect, Qt::AlignCenter, QIcon::Normal, QIcon::On);
        } else {
            checkedIcon.Icon.paint(painter, iconRect, Qt::AlignCenter, QIcon::Normal, QIcon::On);
        }
    }
}

QSize WidgetsStyledTreeDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QSize size = Super::sizeHint(option, index);
    const auto* view = qobject_cast<const WidgetsStyledTreeView*>(option.widget);
    if(view != nullptr && view->GetRowHeight() > 0) {
        size.setHeight(view->GetRowHeight());
    }
    return size;
}
