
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
    const QRect host = hostRect();
    // Popups are centered horizontally on the active window and stacked up from its bottom.
    const qint32 left = host.left() + (host.width() - Width) / 2;

    qint32 index = 1;
    qint32 height = 0;
    for(NotifyWidget* notifyWidget : m_notifyList) {
        height += notifyWidget->height() + Spacing;
        QPoint pos(left, host.bottom() - height - BottomMargin);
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

    // Free room left in the area for the next popups (pixels).
    m_freeHeight = host.height() - height - reservedHeight(host);
}

void NotifyManager::showNext()
{
    // The area can change between popups (another window became active): the room is counted from the shown popups.
    qint32 taken = 0;
    for(NotifyWidget* notifyWidget : m_notifyList) {
        taken += notifyWidget->height() + Spacing;
    }
    const QRect host = hostRect();
    m_freeHeight = host.height() - taken - reservedHeight(host);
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

    notify->ShowGriant(DisplayTime);

    qint32 usedSpace = notify->height() + Spacing;
    QPoint pos(host.left() + (host.width() - notify->width()) / 2,
               host.bottom() - taken - usedSpace - BottomMargin);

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

QRect NotifyManager::hostRect() const
{
    // The active window of the application, else DefaultWindow; without both - the available area of the primary screen.
    QWidget* window = QApplication::activeWindow();
    window = window == nullptr ? DefaultWindow : window;
    if(window != nullptr) {
        return window->frameGeometry();
    }
    return QGuiApplication::primaryScreen()->availableGeometry();
}

qint32 NotifyManager::reservedHeight(const QRect& host) const
{
    return qMin(ReservedHeight.Native(), host.height() / 3);
}

