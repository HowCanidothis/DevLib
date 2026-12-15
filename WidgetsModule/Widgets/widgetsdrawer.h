#ifndef WIDGETSDRAWER_H
#define WIDGETSDRAWER_H

#include <QFrame>

#include <functional>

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

    QLabel* TitleLabel() const { return m_title; }
    QPushButton* CloseButton() const { return m_close; }
    // The close button action; by default the drawer hides itself.
    void SetCloseHandler(const std::function<void ()>& handler) { m_closeHandler = handler; }

private:
    QLabel* m_title;
    QPushButton* m_close;
    QHBoxLayout* m_header;
    QScrollArea* m_scroll;
    QVBoxLayout* m_body;
    std::function<void ()> m_closeHandler;
};

#endif // WIDGETSDRAWER_H
