#ifndef WIDGETSFIELDTILE_H
#define WIDGETSFIELDTILE_H

#include <QFrame>
#include <QPair>
#include <QPointer>
#include <QSizePolicy>
#include <QVariant>
#include <QVBoxLayout>
#include <QVector>

class QAbstractButton;
class QBoxLayout;
class QLabel;
class QSpacerItem;

// A one-line caption elided on paint (Cloud text-truncate, spec A Q2: drawer captions never wrap) with the full text as its tooltip
// while it is cut; text() stays the full text (connectors, autotests). Only a text that does not fit is painted here; a word-wrapped
// or rich-text label keeps its paint. Once per widget (the field tiles bind their caption, WidgetsDrawerForm its switches).
void WidgetsElideCaption(QLabel* label);
void WidgetsElideCaption(QAbstractButton* button); // QCheckBox / QRadioButton
class WidgetsFieldTileBase;
struct WidgetsTileMetrics;

// The layout of a field tile: the .ui root box layout taken over by WidgetsFieldTileBase::adoptUiLayout (its items stay: the
// caption row and the value row, the pointers of the .ui keep working). Underlined / Cell: the box layout as before (the caption
// row above or beside the value row, the .ui spacing); Filled: the rectangles of WidgetsFieldTileBase (WidgetsTileMetrics) - the
// caption row in the caption line, the value row exactly in the value line (the caret can not reach the caption), no QSS paddings.
class WidgetsFieldTileLayout : public QVBoxLayout
{
public:
    explicit WidgetsFieldTileLayout(WidgetsFieldTileBase* tile);

    void setGeometry(const QRect& rect) override;
    QSize sizeHint() const override;
    QSize minimumSize() const override;
    QSize maximumSize() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;
    int minimumHeightForWidth(int width) const override;
    Qt::Orientations expandingDirections() const override;

private:
    WidgetsFieldTileBase* m_tile;
};

// The field tile (Cloud .ai-filled-form, aid-web-vision-app sass/vuetify-global.scss:334-569; spec A 2.2): the base of the field
// layouts (WidgetsLineEditLayout, WidgetsComboBoxLayout, WidgetsDoubleSpinBoxLayout, WidgetsSpinBoxLayout, WidgetsTextEditLayout,
// WidgetsDateTimeLayout). The tile lays out and paints itself from WidgetsTileMetrics (no QSS for the tile, no repolish on a state
// change): the variant follows the container (a_filledForm, WidgetsFilledForm::Set) on Polish / ParentChange / Show and the
// ContainerChanged event; the states come from the editor (Focus, Hover, Locked = ForceDisabled or read-only, Disabled, Error =
// Highlighted Critical, Empty) and only repaint. Locked: no hover, no focus border, the combo box does not open, the arrow and the
// calendar are hidden. Esc restores the value the editor had on focus in. A click anywhere on the tile focuses the editor (a combo
// box opens, a date opens its calendar).
class WidgetsFieldTileBase : public QFrame
{
    Q_OBJECT
    Q_PROPERTY(Variant variant READ variant WRITE setVariant)
    Q_PROPERTY(Presentation presentation READ presentation WRITE setPresentation)
    Q_PROPERTY(QString suffix READ suffix WRITE setSuffix)
    Q_PROPERTY(bool clearable READ clearable WRITE setClearable)
    // Read-only, for the autotests and ui_tree (not for QSS)
    Q_PROPERTY(Variant resolvedVariant READ resolvedVariant NOTIFY tileChanged)
    Q_PROPERTY(Presentation resolvedPresentation READ resolvedPresentation NOTIFY tileChanged)
    Q_PROPERTY(TileStates tileState READ tileState NOTIFY tileChanged)
    using Super = QFrame;

public:
    enum class Variant {
        Auto,       // Filled in a container with a_filledForm=true, Cell in an item view, Underlined elsewhere
        Underlined, // the desktop field outside forms: the caption above the value, the line under it (QSS)
        Filled,     // the tile
        Cell,       // a table cell editor (QSS)
    };
    Q_ENUM(Variant)
    enum class Presentation {
        Auto,       // Multiline for a text edit, SwitchRow for a checkable layout in a drawer, Compact without a caption, Labelled
        Labelled,   // the caption inside the tile above the value (48)
        Compact,    // no caption (30)
        SwitchRow,  // the whole drawer row: [switch + caption] 48% | [compact tile] 48%
        Multiline,  // a text edit
    };
    Q_ENUM(Presentation)
    enum TileState {
        Normal = 0,
        Focus = 0x1,
        Hover = 0x2,
        Locked = 0x4,
        Disabled = 0x8,
        Error = 0x10,
        Empty = 0x20,
        Elided = 0x40,
    };
    Q_DECLARE_FLAGS(TileStates, TileState)
    Q_FLAG(TileStates)

    explicit WidgetsFieldTileBase(QWidget* parent = nullptr);
    ~WidgetsFieldTileBase() override;

    Variant variant() const { return m_variant; }
    void setVariant(Variant variant);
    Presentation presentation() const { return m_presentation; }
    void setPresentation(Presentation presentation);
    // A unit inside the tile (Cloud suffix / append-inner: opacity .7), right of the value
    QString suffix() const { return m_suffix; }
    void setSuffix(const QString& suffix);
    // A clear button (mdi-close) in the append area: clears a line edit, emits clearRequested
    bool clearable() const { return m_clearable; }
    void setClearable(bool clearable);

    Variant resolvedVariant() const { return m_resolvedVariant; }
    Presentation resolvedPresentation() const;
    TileStates tileState() const;

    // The state again (Empty) after a text the editor got without a signal (another text handler of a spin box)
    void RefreshEditorState() { onEditorValueChanged(); }

    QWidget* editor() const { return m_editor; }
    QLabel* caption() const { return m_caption; }
    // The calendar button: in a Filled tile it lies on the tile (center x 24, vertically centered) and the caption and the value
    // start at 42; elsewhere it goes back into the layout it came from. Once, by the owner.
    void setPrependWidget(QWidget* widget);
    // A trailing widget of the value line (the button of a combo box layout): appended to the value row
    void addAppendWidget(QWidget* widget);

    // The rectangles of the Filled tile in tile coordinates (empty for the other variants)
    QRect boxRect() const;
    QRect captionRect() const;
    QRect valueRect() const;
    QRect prependRect() const;
    QRect appendRect() const;

Q_SIGNALS:
    void tileChanged();
    void clearRequested();

protected:
    // After setupUi(this): the .ui root box layout (the caption row and the value row, or the caption and the editor) moves into the
    // tile layout; returns it to re-point ui->verticalLayout (the orientation code of the layouts keeps working). stateSource: the
    // widget the states are read from when it is not the editor (the date edit of a date picker).
    QVBoxLayout* adoptUiLayout(QLabel* caption, QWidget* editor, QWidget* stateSource = nullptr);
    // The switch of a checkable layout (the caption row): SwitchRow in a drawer. nullptr when the switch goes away.
    void setSwitchButton(QAbstractButton* button);
    // Underlined only: the caption row above (Vertical) or beside (Horizontal) the value row
    Qt::Orientation tileOrientation() const;
    void setTileOrientation(Qt::Orientation orientation);

    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void enterEvent(QEvent* event) override;
    void leaveEvent(QEvent* event) override;

private Q_SLOTS:
    // The notify signal of the editor value (the USER property: QLineEdit::textChanged, QSpinBox::valueChanged,
    // QDateTimeEdit::dateTimeChanged, QComboBox::currentTextChanged): Empty follows a value set by the program too (a spin box sets
    // its text with the signals of its line edit blocked, R5-02)
    void onEditorValueChanged();

private:
    friend class WidgetsFieldTileLayout;
    struct Geometry
    {
        QRect Box;
        QRect Caption;
        QRect Value;
        QRect Prepend;
        QRect Append;
        QRect Arrow;
        QRect Clear;
        QRect Suffix;
    };

    bool filledGeometry() const; // Filled: the tile layout places the items
    Geometry tileGeometry(const QRect& box) const;
    Geometry tileGeometry(const QRect& box, Presentation presentation) const; // the rectangles of one box (SwitchRow: its compact box)
    void layoutFilled(const QRect& box);
    QSize filledSizeHint() const;
    QSize filledMinimumSize() const;
    qint32 filledHeight() const;    // the box and, in the error state, the message line under it
    qint32 filledBoxHeight() const; // the box alone
    // The error message line (spec A 2.2.5, Cloud v-messages): 0 unless a Filled tile in the error state has a message
    qint32 errorLineHeight() const;
    QFont errorFont() const;
    void refreshErrorMessage(); // the message from the tool tip of the editor in the error state (TopNotifierFrameErrorsFocusComponent)
    qint32 appendWidth(const WidgetsTileMetrics& metrics) const;
    qint32 editorTextInset() const;
    void alignEditorTextLine(bool labelled); // the QLineEdit value line as the QML TextInput of the tile (text margins)
    QLayoutItem* captionItem() const;
    QLayoutItem* valueItem() const;
    bool prependOnTile() const;
    bool hasArrow() const;
    bool isLocked() const;
    bool isComboBox() const;
    bool isMultilineEditor() const;
    bool inDrawer() const;

    Variant computeVariant() const;
    void refreshVariant(bool force = false);
    void applyVariant();
    void applyEditorStyle(bool filled);
    void movePrepend(bool onTile);
    void refreshState();
    void updateCaptionStyle(); // a_tileCaption / a_tileCaptionDisabled of the caption (web.qss), the caption repolished on a change
    bool canRestoreOnEscape() const;
    bool showsSuffix() const; // a suffix, and the caption is not the centered placeholder of an empty field
    void updateFocus(QEvent* event);
    void watchEditor(QWidget* widget);
    bool filterComboBox(QEvent* event);
    bool filterKey(QObject* watched, QEvent* event);
    void placePopup();

private:
    WidgetsFieldTileLayout* m_layout = nullptr;
    QPointer<QLabel> m_caption;
    QPointer<QWidget> m_editor;
    QPointer<QWidget> m_stateSource;
    QPointer<QAbstractButton> m_switch;
    QPointer<QWidget> m_prepend;
    QPointer<QBoxLayout> m_prependHome; // the layout the prepend widget came from
    qint32 m_prependHomeIndex = -1;
    QSize m_prependIconSize;            // the icon size of the prepend button before the Filled tile painted its glyph
    QPointer<QWidget> m_popup;          // the list window of a combo box editor
    Variant m_variant = Variant::Auto;
    Variant m_resolvedVariant = Variant::Underlined;
    Presentation m_presentation = Presentation::Auto;
    QString m_suffix;
    bool m_clearable = false;
    bool m_hover = false;
    bool m_focus = false;
    bool m_buttonsHidden = false;       // spin box buttons hidden by the Filled tile
    qint32 m_buttonSymbols = 0;         // QAbstractSpinBox::ButtonSymbols before
    bool m_policyFixed = false;
    QSizePolicy::Policy m_verticalPolicy = QSizePolicy::Preferred;
    qint32 m_uiSpacing = -1;            // the .ui spacing of the box (Underlined)
    qint32 m_captionRowSpacing = -1;    // the caption row spacing before SwitchRow
    bool m_captionMinSet = false;       // Filled: the caption may shrink below its text (elided) in the caption line / switch column
    QVector<QPair<QSpacerItem*, QSize>> m_captionSpacers; // SwitchRow: the caption row spacers without width (their .ui size)
    TileStates m_state;
    QString m_errorMessage;             // painted under the box in the error state (plain text, one line, elided)
    QVariant m_focusValue;              // the editor value on focus in (Esc)
    bool m_focusValueValid = false;
};

Q_DECLARE_OPERATORS_FOR_FLAGS(WidgetsFieldTileBase::TileStates)

#endif // WIDGETSFIELDTILE_H
