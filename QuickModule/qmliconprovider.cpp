#include "qmliconprovider.h"

#include <QCoreApplication>
#include <QThread>
#include <QTimer>

#include <WidgetsModule/Utils/iconsmanager.h>

const QString QmlIconProvider::Id = QStringLiteral("devlibicons");

QmlIconsRevision::QmlIconsRevision(QObject* parent)
    : QObject(parent)
    , m_value(0)
    , m_pending(false)
{}

void QmlIconsRevision::Bump()
{
    if(m_pending) {
        return;
    }
    m_pending = true;
    QTimer::singleShot(0, this, [this]{
        m_pending = false;
        ++m_value;
        emit valueChanged();
    });
}

QmlIconProvider::QmlIconProvider(QmlIconsRevision* revision)
    : QQuickImageProvider(QQuickImageProvider::Pixmap)
    , m_revision(revision)
{
    Q_ASSERT(revision != nullptr);
}

QPixmap QmlIconProvider::requestPixmap(const QString& id, QSize* size, const QSize& requestedSize)
{
    THREAD_ASSERT_IS_MAIN();
    static const QSize defaultSize(20, 20); // cControl.iconSize
    auto pixmapSize = requestedSize.isEmpty() ? defaultSize : requestedSize;
    // "<name>?<revision>": the revision only makes QML request the pixmap again
    const auto name = id.section(QLatin1Char('?'), 0, 0);
    const auto& icon = IconsManager::GetInstance().GetIcon(Name(name));
    if(!m_subscribed.contains(name)) {
        m_subscribed.insert(name);
        auto& palette = icon.EditPalette();
        auto revision = m_revision;
        auto bump = [revision]{
            if(revision != nullptr) {
                revision->Bump();
            }
        };
        palette.NormalColor.ConnectAction(CDL, bump).MakeSafe(m_connections);
        palette.DisabledColor.ConnectAction(CDL, bump).MakeSafe(m_connections);
        palette.ActiveColor.ConnectAction(CDL, bump).MakeSafe(m_connections);
        palette.SelectedColor.ConnectAction(CDL, bump).MakeSafe(m_connections);
    }
    auto result = icon.pixmap(pixmapSize);
    if(size != nullptr) {
        *size = result.size();
    }
    return result;
}
