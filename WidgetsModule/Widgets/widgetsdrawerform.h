#ifndef WIDGETSDRAWERFORM_H
#define WIDGETSDRAWERFORM_H

#include <QIcon>
#include <QLayout>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QButtonGroup;
class QCheckBox;
class QFrame;
class QGridLayout;
class QLabel;
class QPushButton;
class WidgetsFieldTileBase;

// The rows of a drawer form (Cloud DrawerWithSettings: v-form.ai-filled-form, flex-wrap rows; spec A 2.3). The row type gives
// its geometry (WidgetsTileMetrics), not QSS margins or a heuristic: the width W of the form (the viewport: 280 - 2 * 12 - the
// scroll bar), the heights and the steps below. heightForWidth: the form always takes the viewport width (no minimum width), the
// rows are laid out again when the scroll bar comes or goes. Every row widget gets the dynamic property a_drawerRow (its type) for
// the automation (ui_tree).
//   Switch       control 40, step 48; an optional trailing widget (a pin button) at the right edge, centered on the control
//   SwitchField  [switch + caption] floor(W * 0.48) | value floor(W * 0.48) at the right edge, centered on the switch; step 46.
//                A checkable field layout (WidgetsFieldTileBase SwitchRow) is one such row.
//   Field        a labelled tile over the whole width, step 64 (48 + 16)
//   Pair         two tiles W * 0.48 | W * 0.48, step 64; two Field rows when W < 2 * 88 + 8
//   Titled       a caption on the left, a control on the right, 40, step 48
//   Section      14px caption, + 8 (Sub: 11px)
//   Divider      1px line, + 8
//   Radio        the nested card plate (pa-2), radios 32 apart, + 16
//   Button       36, + 8
//   Grid         equal columns 24 apart, rows 12 apart, + 16
//   Custom       sizeHint / heightForWidth of the widget (a table, an adopted form); a field tile added as Custom takes its Field /
//                SwitchField step
class WidgetsDrawerFormLayout : public QLayout
{
public:
    enum class RowType { Switch, SwitchField, Field, Pair, Titled, Section, SubSection, Divider, Radio, Button, Grid, Custom, Stretch };

    explicit WidgetsDrawerFormLayout(QWidget* parent);
    ~WidgetsDrawerFormLayout() override;

    void AddRow(RowType type, const QVector<QWidget*>& widgets, qint32 stretch = 0, qreal split = 0.48);
    void AddStretchRow();

    void addItem(QLayoutItem* item) override; // QLayout::addWidget: a Custom row
    QLayoutItem* itemAt(int index) const override;
    QLayoutItem* takeAt(int index) override;
    int count() const override;
    QSize sizeHint() const override;
    QSize minimumSize() const override;
    void setGeometry(const QRect& rect) override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;
    Qt::Orientations expandingDirections() const override;
    void invalidate() override;

private:
    struct Row
    {
        RowType Type;
        QVector<QLayoutItem*> Items;
        qint32 Stretch = 0;
        qreal Split = 0.48;
    };
    qint32 doLayout(const QRect& rect, bool apply) const;

    QVector<Row> m_rows;
    mutable qint32 m_hfwWidth = -1;
    mutable qint32 m_hfwHeight = -1;
};

// The body of a settings drawer (WidgetsDrawer::form()): a_filledForm from birth (the field tiles are filled tiles), the typed rows
// in call order.
class WidgetsDrawerForm : public QWidget
{
    Q_OBJECT
    using Super = QWidget;
public:
    struct SwitchField
    {
        bool disableWhenOff = true; // the value is disabled while the switch is off
        qreal split = 0.48;         // Cloud width: '48%'
    };
    enum class Section { Main, Sub };

    explicit WidgetsDrawerForm(QWidget* parent = nullptr);

    // The switch caption elides on one line with the full text as its tooltip (WidgetsElideCaption). trailing: a widget at the
    // right edge of the row (its size hint), vertically centered on the switch control. The row takes no space while all its
    // widgets are hidden.
    QCheckBox* AddSwitch(const QString& text, QWidget* trailing = nullptr);
    QCheckBox* AddSwitch(QCheckBox* existing, QWidget* trailing = nullptr);
    QCheckBox* AddSwitchField(const QString& text, QWidget* value, SwitchField options = SwitchField());
    QCheckBox* AddSwitchField(QCheckBox* existing, QWidget* value, SwitchField options = SwitchField());
    void AddSwitchField(WidgetsFieldTileBase* checkableTile); // a checkable field layout of a .ui: its SwitchRow
    template<class T>
    T* AddField(T* tile)
    {
        addFieldRow(tile);
        return tile;
    }
    void AddPair(QWidget* left, QWidget* right);
    QWidget* AddTitled(const QString& text, QWidget* trailing);
    QLabel* AddSection(const QString& text, Section level = Section::Main);
    QFrame* AddDivider();
    // The buttons are exclusive, their ids the indices of texts, objectName - the text without spaces; nothing checked
    QButtonGroup* AddRadioGroup(const QStringList& texts);
    QPushButton* AddButton(const QString& text, const QIcon& icon = QIcon());
    // The container of the grid has objectName DrawerFieldGrid; the caller places the widgets (addWidget(widget, row, column))
    QGridLayout* AddGrid(qint32 columns);
    void AddCustom(QWidget* widget, qint32 stretch = 0);
    void AddStretch();

    WidgetsDrawerFormLayout* FormLayout() const { return m_layout; }

private:
    void addFieldRow(QWidget* tile);

    WidgetsDrawerFormLayout* m_layout;
};

#endif // WIDGETSDRAWERFORM_H
