
#include <QDesktopWidget>
#include <QPropertyAnimation>
#include <QApplication>
#include <QPainterPath>
#include <QTimer>
#include <QScreen>
#include <SharedModule/internal.hpp>

#include "notifywidget.h"
#include "notifymanager.h"

NotifyManager::NotifyManager(QObject *parent)
    : QObject(parent)
    , BottomMargin(10)
    , RightMargin(10)
    , Spacing(20)
    , DisplayTime(5 * 1000)
    , Width(300)
    , Height(50)
    , ReservedHeight(300)
    , NotificationsEnabledFlags(0xffffffff)
    , DefaultWindow(nullptr)
    , m_freeHeight(QApplication::desktop()->availableGeometry().height() - ReservedHeight)
    , m_exceedData(::make_shared<NotifyData>(Warning, ""))
    , m_exceedCounter(0)
{
    m_onLayoutChanged.ConnectFrom(CONNECTION_DEBUG_LOCATION, BottomMargin.OnChanged, RightMargin.OnChanged, Spacing.OnChanged, Width.OnChanged, ReservedHeight.OnChanged);
    m_onLayoutChanged.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        rearrange();
    });
}

NotifyManager::~NotifyManager()
{
}

void NotifyManager::Notify(NotifyManager::MessageType messageType, const QString& body)
{   
    auto formated = body;
    auto data = ::make_shared<NotifyData>(messageType, formated.replace("\n", "<br/>"));
    if(!(NotificationsEnabledFlags.Native() & messageType)) {
        OnDataRecieved(data);
        return;
    }

    if(m_dataQueue.size() < 10) {
        m_exceedCounter = 0;
        m_dataQueue.enqueue(data);
    } else if(m_exceedCounter == 0) {
        m_dataQueue.enqueue(m_exceedData);
        m_exceedCounter++;
    } else {
        m_exceedCounter++;
    }
    OnDataRecieved(data);
    showNext();
}

void NotifyManager::Notify(QtMsgType qtMessageType, const QString& body)
{
    switch (qtMessageType) {
    case QtWarningMsg: Notify(NotifyManager::Warning, body); break;
    case QtCriticalMsg: Notify(NotifyManager::Error, body); break;
    case QtInfoMsg: Notify(NotifyManager::Info, body); break;
    default: break;
    }
}

QString NotifyManager::PrintingFinishedMessage(const QString& filePath)
{
    return QString("<a href=\"file:///%1\">%1</a>\nDownload complete").arg(filePath);
}

NotifyManager& NotifyManager::GetInstance()
{
    static NotifyManager manager;
    return manager;
}

void NotifyManager::rearrange()
{
    auto desktopRect = this->desktopRect();
    QPoint bottomRignt = desktopRect.bottomRight();
    // Popups are centered horizontally on the active screen and stacked up from its bottom.
    const qint32 left = desktopRect.left() + (desktopRect.width() - Width) / 2;

    qint32 index = 1;
    qint32 height = 0;
    for(NotifyWidget* notifyWidget : m_notifyList) {
        height += notifyWidget->height() + Spacing;
        QPoint pos(left, bottomRignt.y() - height - BottomMargin);
        notifyWidget->setFixedWidth(Width);
        //notifyWidget->setFixedHeight(Height);
        notifyWidget->setProperty("pos", pos);
        QPropertyAnimation *animation = new QPropertyAnimation(notifyWidget, "pos", this);
        animation->setStartValue(notifyWidget->pos());
        animation->setEndValue(pos);
        animation->setDuration(300);
        animation->start();

        connect(animation, &QPropertyAnimation::finished, this, [animation, this](){
            animation->deleteLater();
        });
        index++;
    }

    m_freeHeight = bottomRignt.y() - height - ReservedHeight;
}

void NotifyManager::showNext()
{
    if(m_freeHeight < 0 || m_dataQueue.isEmpty()) {
        return;
    }

    auto data = m_dataQueue.dequeue();

    if(data == m_exceedData) {
        m_exceedData->Body = tr("Over %1 messages skipped due to exceeding the queue").arg(m_exceedCounter);
    }

    NotifyWidget* notify = new NotifyWidget(data);
    OnLinkActivated.ConnectFromWithParameters(CONNECTION_DEBUG_LOCATION, notify->OnLinkActivated);
    notify->setFixedWidth(Width);
    //notify->setFixedHeight(Height);

    QRect desktopRect = this->desktopRect();

    notify->ShowGriant(DisplayTime);

    qint32 usedSpace = notify->height() + Spacing;
    QPoint bottomRignt = desktopRect.bottomRight();
    QPoint pos(desktopRect.left() + (desktopRect.width() - notify->width()) / 2,
               m_freeHeight + ReservedHeight - usedSpace - BottomMargin);

    m_freeHeight -= usedSpace;

    notify->move(pos);
    m_notifyList.append(notify);

    notify->OnDisappeared.Connect(CONNECTION_DEBUG_LOCATION, [notify, this](){
        m_notifyList.removeOne(notify);
        rearrange();
        showNext();

        notify->deleteLater();
    });
}

QRect NotifyManager::desktopRect() const
{
    // Active screen: the screen of the active window, else of DefaultWindow, else the primary one.
    // Available geometry - without the task bar.
    QWidget* window = QApplication::activeWindow();
    window = window == nullptr ? DefaultWindow : window;
    QScreen* screen = window != nullptr ? window->screen() : nullptr;
    screen = screen == nullptr ? QGuiApplication::primaryScreen() : screen;
    return screen->availableGeometry();
}

