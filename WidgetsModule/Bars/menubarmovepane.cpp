#include "menubarmovepane.h"
#include "ui_menubarmovepane.h"

#ifdef Q_OS_WIN
#include <Windows.h>
#include <windowsx.h>
#endif

#include <QMouseEvent>
#include <QGraphicsEffect>
#include <QWindow>

#include <WidgetsModule/internal.hpp>

const char* MenuBarMovePane::DontHandleMoveEventPropertyName("DHMEPN");

namespace {
// The drag is given to the system: it moves the window in the pixels of the desktop and scales it once, when it comes to a monitor of
// another scale. QWidget::move() works in logical pixels: near the border of such monitors both Qt and Windows (WM_DPICHANGED) scaled
// the size with every mouse move, the minimum size kept the window from getting small again, so it grew until its picture could not be
// created - a crash (29.12.2026).
bool startSystemMove(QWidget* window)
{
#ifdef Q_OS_WIN
    // The system follows the real mouse: not for a drag of a script (UI automation sends the events only)
    const int button = ::GetSystemMetrics(SM_SWAPBUTTON) != 0 ? VK_RBUTTON : VK_LBUTTON;
    if((::GetAsyncKeyState(button) & 0x8000) == 0) {
        return false;
    }
#endif
    QWindow* handle = window->windowHandle();
    return handle != nullptr && handle->startSystemMove();
}
}

MenuBarMovePane::MenuBarMovePane(QWidget* parent)
    : Super(parent)
    , Closeable(true)
    , Resizeable(true)
    , Modal(false)
    , ui(new Ui::MenuBarMovePane())
    , m_windowEventFilter(nullptr)
    , m_ignoreMoveEvents(false)
    , m_isDrag(false)
{
    ui->setupUi(this);
    ui->Title->setText(parent->windowTitle());
    ui->Title->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->BtnClose->setAttribute(Qt::WA_NoMousePropagation);
    ui->BtnMinimize->setAttribute(Qt::WA_NoMousePropagation);
    ui->BtnMaximize->setAttribute(Qt::WA_NoMousePropagation);
    ui->PlaceHolder->setProperty(DontHandleMoveEventPropertyName, true);
    ui->Title->setProperty(DontHandleMoveEventPropertyName, true);

    SetWindow(this);

    Resizeable.Subscribe([this]{
        ui->BtnMaximize->setVisible(Resizeable);
    });

    Closeable.Subscribe([this]{
        ui->BtnClose->setVisible(Closeable);
    });

    Modal.Subscribe([this]{
        ui->BtnMinimize->setVisible(!Modal);
    });
    m_windowGeometry = WidgetWrapper(parent->window()).StoreGeometry();
}

bool MenuBarMovePane::filter(QObject* watched, QEvent* event)
{
    switch(event->type()) {
    case QEvent::WindowTitleChange: {
        auto* widget = reinterpret_cast<QWidget*>(watched);
        SetTitle(widget->windowTitle());
    } break;
    case QEvent::Resize:
    case QEvent::Move: {
        auto* widget = window();
        if(!widget->isMaximized()) {
            m_windowGeometry = WidgetWrapper(window()).StoreGeometry();
        }
    } break;
    case QEvent::WindowStateChange: {
        auto* widget = window();
        auto* ce = static_cast<QWindowStateChangeEvent*>(event);
        auto dif = ce->oldState() ^ widget->windowState();
        if(dif & Qt::WindowMaximized && widget->windowState() & Qt::WindowMaximized) {
            WidgetWrapper(ui->BtnMaximize).ApplyStyleProperty("windowMaximized", true);
            window()->layout()->setMargin(0);
        } else {
            WidgetWrapper(ui->BtnMaximize).ApplyStyleProperty("windowMaximized", false);
            window()->layout()->setMargin(10);
        }
    } break;
    default: break;
    }

    return false;
}

void MenuBarMovePane::SetWindow(QWidget* w)
{
    if(m_windowEventFilter != nullptr) {
        m_windowEventFilter->deleteLater();
    }
    m_windowEventFilter = WidgetWrapper(w->window()).AddEventFilter([this](QObject* o, QEvent* e){ return filter(o,e); });
}

QLabel* MenuBarMovePane::GetTitleWidget() const
{
    return ui->Title;
}

QHBoxLayout* MenuBarMovePane::GetPlaceHolder() const
{
    return reinterpret_cast<QHBoxLayout*>(ui->PlaceHolder->layout());
}

QString MenuBarMovePane::GetTitle() const
{
    return ui->Title->text();
}

void MenuBarMovePane::SetTitle(const QString& title)
{
    ui->Title->setText(title);
}

void MenuBarMovePane::mousePressEvent(QMouseEvent* event)
{
    Super::mousePressEvent(event);
    m_pressPoint = event->pos();
    m_ignoreMoveEvents = false;
}

void MenuBarMovePane::mouseMoveEvent(QMouseEvent* event)
{
    Super::mouseMoveEvent(event);
    if(!m_ignoreMoveEvents && event->pos() != m_pressPoint && event->buttons() == Qt::LeftButton) {
        event->accept();
        if(window()->isMaximized()) {
            window()->layout()->setMargin(10);
            WidgetWrapper(window()).RestoreGeometry(m_windowGeometry);
            OnGeometryRestored(window());
            auto size = window()->size();
            auto pos = cursor().pos();
            window()->move(pos.x() - size.width() / 2, pos.y() - 10);
            m_pressPoint = mapFromGlobal(pos);
            m_ignoreMoveEvents = startSystemMove(window());
        } else if(startSystemMove(window())) {
            m_ignoreMoveEvents = true; // Qt sends the release after the system move
        } else {
            auto distance = event->pos() - m_pressPoint;
            window()->move(window()->pos() + distance);
        }
//#ifdef Q_OS_WIN
//        if (!m_isDrag){
//            m_isDrag = true;
//            ::SendNotifyMessage(HWND(nativeParentWidget()->winId()), WM_ENTERSIZEMOVE, SC_MOVE, NULL);
//        }

//        auto rect = nativeParentWidget()->geometry();
//        qDebug() << rect << nativeParentWidget()->winId();
//        RECT rectW {rect.left(), rect.top(), rect.right(), rect.bottom()};
//        ::SendMessageA(HWND(nativeParentWidget()->winId()), WM_MOVING, NULL, LPARAM(&rectW));
//#endif
    }
}

void MenuBarMovePane::mouseDoubleClickEvent(QMouseEvent* event)
{
    Super::mouseDoubleClickEvent(event);
    m_ignoreMoveEvents = true;
    if(event->button() == Qt::LeftButton) {
        MaximizeRestore();
    }
}

void MenuBarMovePane::MaximizeRestore()
{
    if(!Resizeable) {
        return;
    }    
    if(window()->isMaximized()) {
        WidgetWrapper(window()).RestoreGeometry(m_windowGeometry);
        OnGeometryRestored(window());
    } else {
        window()->showMaximized();
    }
}

void MenuBarMovePane::mouseReleaseEvent(QMouseEvent* event)
{
    Super::mouseReleaseEvent(event);
#ifdef Q_OS_WIN
    if (m_isDrag) {
        ::SendNotifyMessage(HWND(window()->winId()), WM_EXITSIZEMOVE, SC_MOVE, NULL);
        m_isDrag = false;
    }
#endif
    m_ignoreMoveEvents = true;
}

void MenuBarMovePane::on_BtnMinimize_clicked()
{
    window()->showMinimized();
}

void MenuBarMovePane::on_BtnMaximize_clicked()
{
    MaximizeRestore();
}

void MenuBarMovePane::on_BtnClose_clicked()
{
    window()->close();
}
