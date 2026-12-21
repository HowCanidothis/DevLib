#ifndef WIDGETSTABLEVIEWBASE_H
#define WIDGETSTABLEVIEWBASE_H

#include <QTableView>
#include <QPointer>
#include <QSet>
#include <QHash>
#include <QScopedPointer>

#include <SharedModule/internal.hpp>

#include "WidgetsModule/TableViews/widgetstablecolumnlayout.h"

class WidgetsTableViewBasePrivate;

class WidgetsTableViewBase : public QTableView
{
    Q_OBJECT
    using Super = QTableView;
    Q_PROPERTY(QColor selectionColor MEMBER m_selectionColor)
    Q_PROPERTY(QColor hoverColor MEMBER m_hoverColor)
    Q_PROPERTY(int defaultRowHeight MEMBER m_defaultRowHeight)          // QSS: @cTable.rowHeight - the row height of the grid density
    Q_PROPERTY(QColor columnLineColor MEMBER m_columnLineColor)         // Table column lines (Appearance); invalid - the theme default

public:
    WidgetsTableViewBase(QWidget* parent = nullptr);
    ~WidgetsTableViewBase();

    void setModel(QAbstractItemModel *model) override;

    void OverrideEditorEvent(const std::function<void (const FAction&)>& action);

    // Appearance "Table column lines" (Cloud body.ai-table-column-lines): vertical lines between the columns, header included
    static bool ShowColumnLines();
    // Color of those lines for view: its columnLineColor, otherwise the theme default (Cloud --ai-grid-column-line)
    static QColor ColumnLineColor(const QWidget* view);

    // Column layout (B_columns.md, WidgetsColumnLayout: the single owner of the horizontal section widths)
    // The view's column declarations (InitializeHorizontal passes its DescTableViewParams)
    void SetColumnParams(const DescTableViewParams& params);
    void SetColumnLayoutMode(WidgetsColumnLayoutMode mode);
    // Width of the row action pane at the right edge (WidgetsAbstractViewRowAttachment): the layout leaves it free
    void SetRowPaneReserve(qint32 reserve);
    // Width of a pane shown on hover only: left free only when the last column is a control (WidgetsColumnLayout::SetRowPaneHover)
    void SetRowPaneHover(qint32 width);
    qint32 GetRowPaneHover() const;
    // The strip the columns leave free for the pane now (the reserve, or the hover width before a control column)
    qint32 GetRowPaneReserve() const;
    // The kind of a column as this table resolved it (spec, model, delegate): delegates and the header painting read it
    WidgetsColumnKinds::Resolved ResolvedColumnKind(qint32 logical) const;
    qint32 ColumnElideMode(qint32 logical) const; // Qt::TextElideMode declared by the view, -1 - textElideMode()
    QByteArray ColumnKey(qint32 logical) const;   // the stable key of the saved header state (ColumnKeyRole)
    bool IsColumnResizable(qint32 logical) const;
    bool AreColumnsResettable() const;
    // User widths by column key (HeaderState v2): set by WidgetsStandardTableHeaderManager on restore, no user action reported
    QHash<QByteArray, qint32> GetUserColumnWidths() const;
    void SetUserColumnWidths(const QHash<QByteArray, qint32>& widths);
    // "Autosize column" (the column menu, a double click on the section handle): the column is fixed at its content width
    // (a user width, Cloud autoSizeThis) - a user action (UserColumnsChanged after the layout pass)
    void AutosizeColumn(qint32 logical);
    // "Reset columns": every user width removed, measured again (the manager restores the order / visibility and saves)
    void ResetColumnWidths();
    qint32 GetColumnHeaderLines() const;
    // The columns are wider than the viewport (the table scrolls): the last column then carries the row pane strip
    bool IsColumnLayoutOverflow() const;
    bool IsRowPaneInLastColumn() const;
    qint32 GetColumnLayoutPasses() const;

Q_SIGNALS:
    // The user changed the column widths (finished a resize, Autosize): WidgetsStandardTableHeaderManager saves the state of
    // the tag and applies it to the other tables of the tag
    void UserColumnsChanged();

private:
    friend class WidgetsColumnLayout;
    void commitUserColumnResize();
    void notifyUserColumnsChanged() { emit UserColumnsChanged(); }
    Q_DECLARE_PRIVATE(WidgetsTableViewBase);
    void commitData(QWidget *editor) override;
    void closeEditor(QWidget* editor, QAbstractItemDelegate::EndEditHint hint) override;
    void keyPressEvent(QKeyEvent *event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool viewportEvent(QEvent* event) override;
    // The column lines widget over the current horizontal header: created / moved outside paintEvent (deferred, coalesced)
    void requestHeaderLinesSync();
    void syncHeaderLines();
    void drawCell(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index);
    void paintDropIndicator(QPainter *painter);
    void drawAndClipSpans(const QRegion &area, QPainter *painter,
                                         const QStyleOptionViewItem &option, QBitArray *drawn,
                                         int firstVisualRow, int lastVisualRow, int firstVisualColumn, int lastVisualColumn, const QColor& gridColor);
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    QModelIndex m_editorIndex;
    LocalPropertyColor m_selectionColor;
    LocalPropertyColor m_hoverColor;
    LocalPropertyInt m_defaultRowHeight;
    LocalPropertyColor m_columnLineColor;
    DispatcherConnectionsSafe m_themeConnections;
    QtLambdaConnections m_modelConnections;
    QPointer<QWidget> m_headerLines; // WidgetsTableViewBaseHeaderLines over the current horizontal header
    bool m_headerLinesSyncQueued = false;
    QScopedPointer<WidgetsColumnLayout> m_columnLayout;
    QtLambdaConnections m_layoutConnections; // the model changes that measure / lay the columns out again
};
#endif // WIDGETSTABLEVIEWBASE_H
