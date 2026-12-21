#ifndef WIDGETSTABLECOLUMNLAYOUT_H
#define WIDGETSTABLECOLUMNLAYOUT_H

#include <QHash>
#include <QSet>
#include <QVector>
#include <QPointer>
#include <QElapsedTimer>
#include <QStringList>
#include <functional>

#include "WidgetsModule/widgetsdeclarations.h"

class QAbstractItemModel;
class QAbstractItemDelegate;
class QHeaderView;
class QWidget;
class QModelIndex;
class WidgetsTableViewBase;

// The kind of a column, decided in one place (B_columns.md 2.1, 3.1). Used by the model header alignment
// (ViewModelsTableBase::headerData), the delegates (alignment, the right padding of numbers, centered controls) and
// WidgetsColumnLayout (measuring and the layout). Before: three places guessed it each their own way (the first two rows of the
// model, UnitRole / double in the delegate, the header alignment in fitColumns).
struct WidgetsColumnKinds
{
    struct Resolved
    {
        WidgetsColumnKind Kind = WidgetsColumnKind::Text;
        WidgetsColumnControl Control = WidgetsColumnControl::None;
        qint32 ControlContentWidth = -1;
        bool Provisional = false; // no value was sampled (an empty table): resolved again once rows come
    };

    // Cloud cell padding 8 on both sides of a control (AgTable --ag-cell-horizontal-padding)
    static constexpr qint32 ControlPadding = 16;
    // Number: right padding 16 instead of the 4 of the other cells (style.qss ::item padding-right @cControl.spacing): the gap
    // between a right-aligned number and the next left-aligned text is >= 24 px (R3-36)
    static constexpr qint32 NumberRightPadding = 16;
    static constexpr qint32 CellRightPadding = 4;

    // Order: the view (spec: SetControl / SetKind), the model (ColumnControlRole, ColumnKindRole), the delegate
    // (check box, color, date), UnitRole, then the type of the first values (double / float / int -> Number, date -> Date).
    // sampleRows: how many records are sampled for the value type.
    static Resolved Resolve(const QAbstractItemModel* model, qint32 logical, const DescTableViewParams::ColumnParam* spec = nullptr,
                            const QAbstractItemDelegate* delegate = nullptr, qint32 sampleRows = 4);
    // The kind of the column of index as the view sees it: a WidgetsTableViewBase answers from its column layout (spec and
    // delegate included, cached); another view - the cheap model part (header roles, UnitRole, the type of this value)
    static Resolved ForIndex(const QWidget* view, const QModelIndex& index);
    // Value / title alignment of a kind (Cloud useNumericAlignment.ts: numbers right; controls centered)
    static Qt::Alignment Alignment(WidgetsColumnKind kind);
    // The width of a control column: its content + ControlPadding (B_columns.md 2.1)
    static qint32 ControlWidth(WidgetsColumnControl control, qint32 contentWidth = -1);
    static bool IsNumberType(int userType);
    static bool IsDateType(int userType);
    // A formatted value: a number string ("5136.0000", "1,234.5"; hasDecimal - it has a decimal part) / a date string
    static bool IsNumberText(const QString& text, bool* hasDecimal = nullptr);
    static bool IsDateText(const QString& text);
    // The title ends with a unit in brackets ("TVD (usft)", "Inc (deg)"): a measurement column
    static bool TitleHasUnit(const QString& title);
    static QString KindName(WidgetsColumnKind kind);
    static QString ControlName(WidgetsColumnControl control);
};

// One column of the pure layout (B_columns.md 2.2 / 2.4): all widths in px.
struct WidgetsColumnLayoutInput
{
    qint32 Logical = -1;
    qint32 Visual = 0;
    WidgetsColumnKind Kind = WidgetsColumnKind::Text;
    bool Fixed = false;   // a control, a user width or a declared fixed width: Want is its width, never changed
    qint32 Want = 0;      // max(T1, V) within [min, max]: the width when there is room
    qint32 Floor = 0;     // Text: max(T1, min(V, 120)) - its values elided, the title in one line; others: Want (informative)
    qint32 WrapWhole = 0; // the title on two lines, the values whole (Text: max(T2, V up to 400); Number: max(T2, V))
    qint32 WrapMin = 0;   // the title on two lines and (Text) the values elided down to 120
    qint32 Max = 600;     // the most the free width may give
    qint32 TitleWidth = 0; // T1: narrower than this, the title wraps (headerLines 2)
    bool Primary = false;
    qint32 Priority = 0;
};

struct WidgetsColumnLayoutResult
{
    QVector<qint32> Widths; // in the order of the input
    qint32 HeaderLines = 1;
    bool Overflow = false;  // wider than the viewport: the table scrolls with every value whole

    bool operator==(const WidgetsColumnLayoutResult& other) const { return Widths == other.Widths && HeaderLines == other.HeaderLines && Overflow == other.Overflow; }
};

// The single owner of the horizontal section widths of a WidgetsTableViewBase (B_columns.md 2.7): the only code that calls
// resizeSection / setSectionResizeMode for them and keeps stretchLastSection false. Measures the titles and the values
// (2.2 / 2.3), lays them out with the pure ComputeWidths (2.4) and applies the result guarded against loops (G1-G8).
// User widths (HeaderState v2, WidgetsStandardTableHeaderManager) are inputs: a user-sized column is fixed at its width.
class WidgetsColumnLayout
{
public:
    enum class Measure
    {
        Remeasure, // a new model, column set, titles (units), font or style: everything measured again
        Grow,      // a reset (load, Discard): the full sample measured, the values only grow
        Layout,    // only laid out again (viewport resize, a column shown / hidden, the row pane, a user width)
        Titles     // headerDataChanged: measured again only if a title really changed (R3-41: models send it on every refresh)
    };

    // Layout constants (B_columns.md 3.3)
    static constexpr qint32 TextValueCap = 400;    // MaxContentWidth: longer text values are elided
    static constexpr qint32 TextElideFloor = 120;  // a text column narrowed down to this before titles wrap
    static constexpr qint32 TextMin = 48;
    static constexpr qint32 TextMax = 600;
    static constexpr qint32 RecordCap = 240;       // Transposed: one width for all the records, at most this
    static constexpr qint32 SortRoom = 20;         // sort icon 16 + gap 4 (Cloud agColumnHeader.vue:17-21)
    static constexpr qint32 SampleHead = 100;      // rows sampled: the first 100, the last 100 and a step up to 200 between
    static constexpr qint32 SampleTail = 100;
    static constexpr qint32 SampleMiddle = 200;
    static constexpr qint32 GrowRangesMax = 64;
    static constexpr qint32 NumberGrowMax = 96;    // a number grows by at most min(Want / 2, 96) when no text column takes the room

    explicit WidgetsColumnLayout(WidgetsTableViewBase* table);
    ~WidgetsColumnLayout();

    // The pure layout (B_columns.md 2.4): deterministic, no side effects. available - the viewport width without the row pane;
    // rowPane - added to the last column when the table scrolls; noRecords - the table shows only titles (free width spread
    // evenly over the non-control columns).
    static WidgetsColumnLayoutResult ComputeWidths(const QVector<WidgetsColumnLayoutInput>& columns, qint32 available, qint32 rowPane,
                                                   bool noRecords, WidgetsColumnLayoutMode mode = WidgetsColumnLayoutMode::Content);
    // The width of a title on two lines: the best break at a space (max of the two halves); text without a space - one line
    static qint32 TwoLineAdvance(const QString& text, const std::function<qint32 (const QString&)>& advance);
    // Self-check of ComputeWidths on a table of cases (callable from a debug build, run once at the first layout of a debug
    // build): an empty list - every case passed, otherwise one line per failure.
    static QStringList SelfTest();

    void SetParams(const DescTableViewParams& params);
    void SetMode(WidgetsColumnLayoutMode mode);
    WidgetsColumnLayoutMode GetMode() const;
    void SetRowPaneReserve(qint32 reserve);
    // The width of a pane shown over the hovered row only ("Table actions: On hover"): no strip is left for it (UT4-07), except
    // when the last visible column is a control (a check box): the pane would cover it and take its clicks (WPS-3709 C1,
    // Survey Tools "Default"); then the strip is left as for SetRowPaneReserve (Cloud: the actions column has its own width)
    void SetRowPaneHover(qint32 width);
    qint32 GetRowPaneHover() const { return m_rowPaneHover; }
    // The strip at the right the last pass left free for the row pane: the reserve, or the hover width over a control column
    qint32 GetRowPaneReserve() const { return m_rowPaneStrip; }

    void Request(Measure measure);
    void RequestRows(qint32 first, qint32 last);
    void OnShown();
    void OnTableResized();   // the table itself resized (window, drawer, splitter): an external resize, the A lock released
    void OnViewportResized();
    void OnEditorClosed();
    void OnModelChanged();

    WidgetsColumnKinds::Resolved ColumnKind(qint32 logical) const;
    qint32 ColumnElide(qint32 logical) const; // Qt::TextElideMode of the spec, -1 - the view's
    QByteArray ColumnKey(qint32 logical) const;
    static QByteArray ColumnKey(const QAbstractItemModel* model, qint32 logical);

    QHash<QByteArray, qint32> GetUserWidths() const { return m_userWidths; }
    void SetUserWidths(const QHash<QByteArray, qint32>& widths); // restore: laid out again, no user action reported
    bool AutosizeColumn(qint32 logical);                         // the next pass fixes the column at its content width (a user width)
    void ResetUserWidths();                                      // Reset columns: every user width removed, measured again
    bool IsResizable(qint32 logical) const;
    bool IsResettable() const { return m_params.ColumnsResettable; }

    qint32 GetHeaderLines() const { return m_headerLines; }
    // The last pass scrolled (case 4): only then the last column carries the row pane strip
    bool IsOverflow() const { return m_overflow; }
    // The last column reaches under the row pane strip (a scrolled table, or an On hover pane before a control column)
    bool IsRowPaneInLastColumn() const { return m_rowPaneInLast; }
    qint32 GetPasses() const { return m_passes; }

    // Called by WidgetsTableViewBase when the user finished resizing columns (G7): returns true if a user width changed
    bool CommitUserResize();

private:
    struct ColumnCache
    {
        WidgetsColumnKinds::Resolved Kind;
        bool KindValid = false;
        bool TitleValid = false;
        QString Title;
        qint32 TitleAdvance1 = 0; // the title in one line (text only, no paddings)
        qint32 TitleAdvance2 = 0; // on two lines
        bool TitleHasBreak = false;
        QByteArray Key;           // ColumnKey, computed with the title
        qint32 Values = -1;       // V: the widest value measured (-1 - not measured), only grows until Remeasure
    };

    void schedule();
    void runPass();
    void watchHeader(QHeaderView* header);
    void measureTitle(QHeaderView* header, qint32 logical, ColumnCache& cache) const;
    qint32 measureValues(qint32 logical, const QVector<qint32>& rows) const;
    QVector<qint32> sampleRows() const;
    QVector<qint32> rangeRows(qint32 first, qint32 last) const;
    bool noRecords() const;
    const DescTableViewParams::ColumnParam* spec(qint32 logical) const;
    WidgetsColumnKinds::Resolved resolveKind(qint32 logical) const;
    qint32 headerPadding(QHeaderView* header, const char* name, qint32 defaultValue) const;
    void publishAutomation(QHeaderView* header, const QVector<WidgetsColumnLayoutInput>& inputs, const WidgetsColumnLayoutResult& result,
                           const QHash<qint32, std::pair<qint32, qint32>>& titles);
    void onSectionResized(qint32 logical, qint32 oldSize, qint32 newSize);

private:
    WidgetsTableViewBase* m_table;
    DescTableViewParams m_params;
    bool m_modeSet = false;
    WidgetsColumnLayoutMode m_mode = WidgetsColumnLayoutMode::Content;
    qint32 m_rowPane = 0;
    qint32 m_rowPaneHover = 0;
    qint32 m_rowPaneStrip = 0; // the strip of the last pass (m_rowPane, or m_rowPaneHover when the last column is a control)

    mutable QHash<qint32, ColumnCache> m_cache;
    QHash<QByteArray, qint32> m_userWidths;
    QSet<QByteArray> m_autosizeKeys;      // Autosize asked: the next pass sets the user width to the content width
    QHash<qint32, qint32> m_lastWidths;    // logical -> the width this layout applied last (G2 / G6)

    bool m_queued = false;
    bool m_pending = false;          // requested while hidden: laid out when shown (G8)
    bool m_remeasure = true;
    bool m_checkTitles = false;
    bool m_growAll = false;
    QVector<std::pair<qint32, qint32>> m_growRanges;
    bool m_growDeferred = false;     // growth waits for the editor to close
    bool m_applying = false;         // G1: our own resizeSection calls
    bool m_userResizing = false;     // G7: a mouse press on a section handle, until its release
    QHash<qint32, qint32> m_userResized; // logical -> width while the user drags a handle

    QPointer<QHeaderView> m_header;
    QPointer<QObject> m_headerWatcher;

    qint32 m_headerLines = 1;
    bool m_overflow = false;
    bool m_rowPaneInLast = false;
    qint32 m_passes = 0;
    uint m_lastHash = 0;
    bool m_lastHashValid = false;

    // G3: the viewport width oscillating because of our own scroll bars (a, b, a): min(a, b) until the next external resize
    QElapsedTimer m_lastApply;
    QVector<qint32> m_availableHistory;
    qint32 m_lockedAvailable = -1;
    bool m_viewportPassUsed = false;
    bool m_delayedPassQueued = false;

    QString m_lastSections;
    QString m_lastUiState;
};

#endif // WIDGETSTABLECOLUMNLAYOUT_H
