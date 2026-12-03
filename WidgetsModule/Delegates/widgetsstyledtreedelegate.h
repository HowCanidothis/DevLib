#ifndef WIDGETSSTYLEDTREEDELEGATE_H
#define WIDGETSSTYLEDTREEDELEGATE_H

#include <functional>

#include <QPointer>
#include <QStyle>

#include "delegates.h"

class QAbstractButton;
class WidgetsAbstractViewRowAttachment;
class WidgetsStyledTreeView;

// Rows of WidgetsStyledTreeView: the highlight background (open row, row under the mouse) is drawn by the delegate,
// colors and margins are view properties from QSS; the text of the open row - QSS ::item:open.
// Row buttons are WidgetsAbstractViewRowAttachment panes: the text keeps clear of them, and the delegate draws only
// the checked state of a button (its icon in the button place) on rows without the pane.
class WidgetsStyledTreeDelegate : public QStyledItemDelegateBase
{
    using Super = QStyledItemDelegateBase;
public:
    using FIndexPredicate = std::function<bool (const QModelIndex&)>;

    WidgetsStyledTreeDelegate(QObject* parent);

    FIndexPredicate IsOpenRow;    // open row (active item, expanded folder): open background, QSS :open, icon in the On state
    FIndexPredicate IsSectionRow; // section header: no highlight, no buttons room and checked icons, text sectionTextColor, sectionFontSize, sectionTextOffset
    // Narrow panel: rows are drawn as in the full tree and cut at the right edge of the highlight square (the row highlight
    // cut to a square of its height, rounded on the right); no buttons room and checked icons.
    bool Compact = false;
    // An expanded folder is open (highlight, QSS :open). false - only IsOpenRow rows are open (menus).
    bool ExpandedIsOpen = true;

    // The text of every row (but sections) keeps clear of the pane on its side.
    void AddAttachment(const WidgetsAbstractViewRowAttachment* attachment);
    // The checked state of a pane button: icon in the button place on rows where isOn(row) and the pane is not shown.
    void AddCheckedIcon(const WidgetsAbstractViewRowAttachment* attachment, const QAbstractButton* button, const QIcon& icon,
                        const FIndexPredicate& isOn);

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

protected:
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;

    bool isSection(const QModelIndex& index) const { return IsSectionRow != nullptr && IsSectionRow(index); }
    // Row state for drawing; the base adds State_Open by IsOpenRow.
    virtual QStyle::State rowState(const QStyleOptionViewItem& option, const QModelIndex& index) const;
    // Left edge of the highlight background from the row left edge; the base - childHighlightInset for child rows.
    virtual qint32 highlightInset(const WidgetsStyledTreeView* view, const QModelIndex& index) const;
    // Icon and text; option.rect is already narrowed by the row buttons, option.state has no hover and selection.
    virtual void paintContent(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const;

private:
    void paintHighlight(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index, const WidgetsStyledTreeView* view) const;
    void paintCheckedIcons(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const;

    struct CheckedIcon
    {
        const WidgetsAbstractViewRowAttachment* Attachment;
        QPointer<const QAbstractButton> Button;
        QIcon Icon;
        FIndexPredicate IsOn;
    };
    QVector<const WidgetsAbstractViewRowAttachment*> m_attachments;
    QVector<CheckedIcon> m_checkedIcons;
};

#endif // WIDGETSSTYLEDTREEDELEGATE_H
