#ifndef WIDGETSDRAWER_H
#define WIDGETSDRAWER_H

#include <QFrame>
#include <QStringList>

#include <functional>

class QButtonGroup;
class QCheckBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;
class QHBoxLayout;

// The settings side drawer: one structure and one set of margins for every drawer (the web v-navigation-drawer of a widget).
// The drawer padding (drawer.qss / web.qss), the title row (the title and the close button, 36px), 8px to the rows, the rows in
// a scroll area. A drawer built as a form (.ui) is adopted: the form becomes the body, its own title moves into the title row,
// its own close buttons and the margins of its layouts are dropped and its rows get the web look (StackDrawerFields): the
// margins are never set by the forms.
class WidgetsDrawer : public QFrame
{
    Q_OBJECT
    using Super = QFrame;
public:
    explicit WidgetsDrawer(QWidget* parent = nullptr);

    // The form goes into the body (reparented). formTitle - the title label of the form: it takes the place of the drawer title
    // (the code that sets its text keeps working). Call before the drawer is shown.
    void Adopt(QWidget* form, QLabel* formTitle = nullptr);
    // A drawer form placed in a view (a splitter part or a layout item): a common drawer takes its place and adopts it.
    static WidgetsDrawer* Wrap(QWidget* form, QLabel* formTitle = nullptr);

    // Rows built in code (the web drawer rows, the same look as an adopted form), added to the body in call order. Values are
    // connected by the caller (connectors); the rows only give the structure and the margins.
    // A switch row (v-switch, 48px pitch).
    QCheckBox* AddSwitch(const QString& text);
    // A switch and a field on one row (the web "switch 48% + field 48%"); the field is disabled while the switch is off
    // (disableWhenOff). The stretches give the part of each (the Boundary Proximity drawer: 60 / 35).
    QCheckBox* AddSwitchField(const QString& text, QWidget* field, bool disableWhenOff = true, qint32 switchStretch = 1, qint32 fieldStretch = 1);
    // A field with its caption above (the web text field label), 56px pitch.
    QLabel* AddField(const QString& caption, QWidget* field);
    // Two widgets side by side (the web pairs "Range start | Range end"), 12px between them.
    void AddPair(QWidget* left, QWidget* right);
    // A full width section line (v-divider) and a section caption (14px).
    QFrame* AddDivider();
    QLabel* AddSection(const QString& text);
    // A row of radio buttons on the nested card plate (the web radioGroupWrapper "pa-2" of the target / boundary cards:
    // Geographic / Map / Local), 32px between the buttons. The group is exclusive, the button ids are the indices of texts
    // (buttons() in the order of texts); objectName of a button - its text without spaces. Nothing is checked.
    QButtonGroup* AddRadioRow(const QStringList& texts);
    // A grid of equal columns for fields (the web v-row of v-col): 24px between the columns, 12px between the rows; the
    // caller places the widgets (addWidget(widget, row, column)). The fields in it have no own bottom margin of the
    // drawer rows (web.qss), the grid keeps the 16px under it.
    QGridLayout* AddFieldGrid(qint32 columns);
    // Any widget as a row (a button 255x36, a table).
    void AddRow(QWidget* widget, qint32 stretch = 0);
    // The rest of the height stays empty (rows at the top).
    void AddStretch();

    // A widget in the title row (the Grid template type radios, the < > buttons): beforeClose - right before the close
    // button (in call order); otherwise at the left edge, before the title.
    void AddHeaderWidget(QWidget* widget, bool beforeClose = true);

    QLabel* TitleLabel() const { return m_title; }
    // The layout of the body (the scrolled part under the title row): an adopted form, the code-built rows - to put a block
    // above them (insertWidget(0, ...)).
    QVBoxLayout* BodyLayout() const { return m_body; }
    QPushButton* CloseButton() const { return m_close; }
    // The close button action; by default the drawer hides itself.
    void SetCloseHandler(const std::function<void ()>& handler) { m_closeHandler = handler; }
    // The title text (code-built drawers).
    void SetTitle(const QString& text);

    // The common drawer width (WidgetsDrawerWidth, the web 280) by default; wider contents keep their own width. A drawer in a
    // layout gets it without a fixed width of its own; collapsing (WidgetCollapsing: the maximum size) still works.
    QSize sizeHint() const override;

private:
    QVBoxLayout* rows(); // the layout of the code-built rows (created on the first row)

    QLabel* m_title;
    QPushButton* m_close;
    QHBoxLayout* m_header;
    QScrollArea* m_scroll;
    QVBoxLayout* m_body;
    QVBoxLayout* m_rows = nullptr;
    std::function<void ()> m_closeHandler;
};

#endif // WIDGETSDRAWER_H
