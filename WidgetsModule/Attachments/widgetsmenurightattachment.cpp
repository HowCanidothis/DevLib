#include "widgetsmenurightattachment.h"

#include <QAbstractButton>
#include <QEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QToolButton>

namespace {
// Moves the menu of a button, when the button shows it, so that the menu's right edge is on the button's right edge (Cloud:
// v-menu location "bottom end", the menu opens toward the inside of the page), inside the window of the button. QPushButton places
// it left-aligned and shifts it only at the screen edge, so the menu of a right-hand card ran off the window. The vertical place
// (below the button, or above it near the screen bottom) is the one Qt chose. QEvent::Show comes after QMenu::popup set the
// geometry and before the native window is shown: no flicker. The one helper of every right-aligned menu (the view "≡", the
// Customize (Fix / Scroll) panel of the path row / Dashboard bar).
class MenuRightAligner : public QObject
{
public:
    MenuRightAligner(QMenu* menu, QAbstractButton* button)
        : QObject(menu)
        , m_button(button)
    {}

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        auto* menu = static_cast<QMenu*>(watched);
        switch(event->type()) {
        case QEvent::Hide:
            m_aligned = false;
            return false;
        case QEvent::Show:
            if(!isShownByButton(menu)) {
                return false; // a menu shown in another way keeps its place
            }
            m_aligned = true;
            fit(menu);
            break;
        // A menu with a widget (the Customize panel) takes its final width after it is shown, and a menu effect or the platform
        // may move it after the show: the right edge is kept on the button (SD2-04, R2-08). Our own move comes back here with
        // the same place: no move, no loop.
        case QEvent::Resize:
        case QEvent::Move:
            if(!m_aligned || !menu->isVisible()) {
                return false;
            }
            break;
        default:
            return false;
        }
        align(menu);
        return false;
    }

private:
    bool isShownByButton(const QMenu* menu) const
    {
        if(m_button.isNull() || !m_button->isVisible()) {
            return false;
        }
        // The button's own menu (setMenu) shows only from the button. R2-08: the Customize panel at the right window edge was
        // shifted by Qt to fit the screen, the place test below did not recognize it, and it kept its left-aligned place.
        if(auto* push = qobject_cast<QPushButton*>(m_button.data())) {
            if(push->menu() == menu) {
                return true;
            }
        }
        if(auto* tool = qobject_cast<QToolButton*>(m_button.data())) {
            if(tool->menu() == menu) {
                return true;
            }
        }
        if(m_button->isDown()) {
            return true;
        }
        // A button that pops the menu itself: right under (or over) it, its left edge where Qt put it - on the button's left
        // edge or shifted left to fit the screen.
        const QRect buttonRect(m_button->mapToGlobal(QPoint(0, 0)), m_button->size());
        const QRect menuRect = menu->geometry();
        const bool adjacent = qAbs(menuRect.top() - (buttonRect.bottom() + 1)) <= 8 || qAbs(menuRect.bottom() + 1 - buttonRect.top()) <= 8;
        return adjacent && menuRect.left() <= buttonRect.left() + 8 && menuRect.right() >= buttonRect.left();
    }

    // WPS-3709: the first open of a card "≡" (Surveys of an imported session) showed the menu cut off - the window
    // smaller than its items. The first show measures the items of a menu that has just been polished (the styled menus filter
    // turns it into a frameless translucent window at Polish) and filled by aboutToShow (the view items, Import from Cloud,
    // CSV / XLS); a later open measures again and is right. The window gets the size of its items (within the screen: a menu
    // taller than the screen keeps the scroll size Qt gave it). A no-op when the size is already right: no resize loop.
    void fit(QMenu* menu) const
    {
        QSize size = menu->sizeHint();
        QScreen* screen = QGuiApplication::screenAt(menu->geometry().center());
        if(screen == nullptr) {
            screen = QGuiApplication::primaryScreen();
        }
        if(screen != nullptr) {
            size = size.boundedTo(screen->availableGeometry().size());
        }
        const QSize current = menu->size();
        if(current.width() < size.width() || current.height() < size.height()) {
            menu->resize(current.expandedTo(size));
        }
    }

    void align(QMenu* menu) const
    {
        if(m_button.isNull()) {
            return;
        }
        // Inside the window of the button (not only the screen: a window smaller than the screen had the menu run past it),
        // and inside the screen.
        const QPoint buttonRight = m_button->mapToGlobal(QPoint(m_button->width(), 0));
        QScreen* screen = QGuiApplication::screenAt(m_button->mapToGlobal(m_button->rect().center()));
        if(screen == nullptr) {
            screen = QGuiApplication::primaryScreen();
        }
        const QWidget* window = m_button->window();
        QRect bounds(window->mapToGlobal(QPoint(0, 0)), window->size());
        if(screen != nullptr) {
            const QRect available = screen->availableGeometry();
            const QRect inside = bounds.intersected(available);
            bounds = inside.isEmpty() ? available : inside;
        }
        qint32 x = buttonRight.x() - menu->width();
        x = qMin(x, bounds.right() + 1 - menu->width());
        x = qMax(x, bounds.left());
        if(menu->x() != x) {
            menu->move(x, menu->y());
        }
    }

    QPointer<QAbstractButton> m_button;
    bool m_aligned = false; // the shown menu was aligned by this filter: its resizes and moves keep the right edge
};
} // namespace

void WidgetsMenuRightAttachment::Attach(QMenu* menu, QAbstractButton* button)
{
    if(menu == nullptr || button == nullptr || menu->property("a_rightAligned").toBool()) {
        return;
    }
    menu->setProperty("a_rightAligned", true);
    menu->installEventFilter(new MenuRightAligner(menu, button));
}
