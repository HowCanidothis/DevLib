#ifndef WIDGETSDRAWER_H
#define WIDGETSDRAWER_H

#include <QFrame>
#include <QPointer>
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

#include "widgetsdrawerform.h"

// The settings side drawer: one structure and one set of margins for every drawer (the web v-navigation-drawer of a widget,
// DrawerWithSettings). The drawer padding (drawer.qss / web.qss), the title row (the title and the close button, 36px), 8px to the
// rows, the rows in a scroll area: form() - WidgetsDrawerForm, the typed rows (spec A 2.3). A drawer built as a form (.ui) is
// adopted (Adopt / Wrap): the drawer gives the title row, the close button and the padding, the form becomes one row of form().
class WidgetsDrawer : public QFrame
{
    Q_OBJECT
    using Super = QFrame;
public:
    explicit WidgetsDrawer(QWidget* parent = nullptr);

    // The form becomes one row of form() (reparented; its root layout margins 0, its own close buttons BtnCloseMinor hidden).
    // formTitle - the title label of the form: it takes the place of the drawer title (the code that sets its text keeps working).
    // The form keeps its own layout until it moves to the rows API. Hiding the form (its view's visibility rule) hides the drawer,
    // showing it again shows the drawer: the panel never stays open empty. Call before the drawer is shown.
    void Adopt(QWidget* form, QLabel* formTitle = nullptr);
    // A drawer form placed in a view (a splitter part or a layout item, also nested): a common drawer takes its place and adopts it.
    static WidgetsDrawer* Wrap(QWidget* form, QLabel* formTitle = nullptr);
    // The form is in a splitter or in a layout of its parent: Wrap can put the drawer in its place
    static bool CanWrap(const QWidget* form);
    // The drawer that adopted the form (Adopt / Wrap / WidgetsToolBar::BindDrawerButton), nullptr if none
    static WidgetsDrawer* ShellOf(const QWidget* form);

    // The rows of the body (WidgetsDrawerForm, objectName DrawerRows), created on the first call
    WidgetsDrawerForm* form();

    // A widget in the title row (the Grid template type radios, the < > buttons): beforeClose - right before the close
    // button (in call order); otherwise at the left edge, before the title.
    void AddHeaderWidget(QWidget* widget, bool beforeClose = true);

    QLabel* TitleLabel() const { return m_title; }
    // The layout of the body (the scrolled part under the title row): form() - to put a block above it (insertWidget(0, ...)).
    QVBoxLayout* BodyLayout() const { return m_body; }
    QPushButton* CloseButton() const { return m_close; }
    // The close button action; by default the drawer hides itself.
    void SetCloseHandler(const std::function<void ()>& handler) { m_closeHandler = handler; }
    // The title text (code-built drawers).
    void SetTitle(const QString& text);

    // The common drawer width (WidgetsDrawerWidth, the web 280) by default; wider contents keep their own width. A drawer in a
    // layout gets it without a fixed width of its own; collapsing (WidgetCollapsing: the maximum size) still works.
    QSize sizeHint() const override;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    // Esc closes the drawer (the close button action) when it reaches the drawer: the focus is in the drawer and the focused control
    // does not use the key (a field tile uses it only to restore its value, an open list takes it itself)
    void keyPressEvent(QKeyEvent* event) override;
    // Show / Hide / Resize: the Esc shortcut is active while the drawer is open (shown and not collapsed to 0)
    bool event(QEvent* event) override;

private:
    void adoptShell(QWidget* form, QLabel* formTitle);

    QLabel* m_title;
    QPushButton* m_close;
    QHBoxLayout* m_header;
    QScrollArea* m_scroll;
    QVBoxLayout* m_body;
    WidgetsDrawerForm* m_form = nullptr;
    std::function<void ()> m_closeHandler;
    class QShortcut* m_escape = nullptr; // Esc closes the open drawer also before a click put the focus into it (UT4-03)
    QPointer<QWidget> m_adopted;   // the adopted form (Adopt): its explicit hide / show is mirrored by the drawer
    bool m_hiddenWithForm = false; // the drawer is hidden because the adopted form was hidden (eventFilter)
};

#endif // WIDGETSDRAWER_H
