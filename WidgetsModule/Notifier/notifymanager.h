#ifndef NOTIFYMANAGER_H
#define NOTIFYMANAGER_H

#include <QObject>
#include <QQueue>

#include <PropertiesModule/internal.hpp>

#include "notifydeclarations.h"

class NotifyData;

class NotifyManager : public QObject
{
    Q_OBJECT

public:
    enum MessageType
    {
        Info = 0x1,
        Warning = 0x2,
        Error = 0x4
    };

public:
    explicit NotifyManager( QObject* parent = 0);
    ~NotifyManager();

    void Notify(MessageType messageType, const QString& body);
    void Notify(QtMsgType qtMessageType, const QString& body);

    static QString PrintingFinishedMessage(const QString& filePath);

    static NotifyManager& GetInstance();

    LocalPropertyInt BottomMargin;
    LocalPropertyInt RightMargin;
    LocalPropertyInt Spacing;
    LocalPropertyInt DisplayTime;
    LocalPropertyInt Width;
    LocalPropertyInt Height;
    LocalPropertyInt ReservedHeight;
    LocalPropertyInt NotificationsEnabledFlags;
    QWidget* DefaultWindow;

    CommonDispatcher<const QString&, bool&> OnLinkActivated;
    CommonDispatcher<const NotifyDataPtr&> OnDataRecieved;

private Q_SLOTS:
    void rearrange();
    void showNext();
    // Area the popups are placed in: the active window, else DefaultWindow, else the primary screen.
    QRect hostRect() const;
    // Room above the stack kept free: ReservedHeight, at most a third of the area height (small windows).
    qint32 reservedHeight(const QRect& host) const;

private:
    QQueue<NotifyDataPtr> m_dataQueue;
    QList<class NotifyWidget*> m_notifyList;
    qint32 m_freeHeight;
    DispatchersCommutator m_onLayoutChanged;
    NotifyDataPtr m_exceedData;
    qint32 m_exceedCounter;
};

#endif // NOTIFYMANAGER_H
