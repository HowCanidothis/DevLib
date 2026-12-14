#ifndef QMLICONPROVIDER_H
#define QMLICONPROVIDER_H

#include <QPointer>
#include <QQuickImageProvider>
#include <QSet>

#include <SharedModule/internal.hpp>

// Revision of the icons palettes for QML: the context property "IconsRevision" (root context of QmlEngine). IconButton
// puts IconsRevision.value into the image source, so a palette change (colors set from QSS after the QML has loaded,
// a style switch) reloads the pixmaps: Image caches a pixmap by its source.
class QmlIconsRevision : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int value READ value NOTIFY valueChanged)

public:
    explicit QmlIconsRevision(QObject* parent = nullptr);

    int value() const { return m_value; }
    // Coalesced: several palette changes in one event loop pass give one increment
    void Bump();

signals:
    void valueChanged();

private:
    int m_value;
    bool m_pending;
};

// Icons of IconsManager for QML: "image://devlibicons/<name>[?<revision>]", name = Name of the icon
// (ActionIcons::Delete = "Delete"). The pixmap is drawn by the IconsSvgIcon with its palette (colors of StyleSettings),
// as for widgets. Pixmap providers are called on the main thread only, as IconsManager requires. Registered by
// QmlEngine; the engine owns it. The first request of an icon subscribes to its palette: a change bumps the revision.
class QmlIconProvider : public QQuickImageProvider
{
public:
    static const QString Id;

    explicit QmlIconProvider(QmlIconsRevision* revision);

    QPixmap requestPixmap(const QString& id, QSize* size, const QSize& requestedSize) override;

private:
    QPointer<QmlIconsRevision> m_revision;
    QSet<QString> m_subscribed;
    DispatcherConnectionsSafe m_connections; // icons (IconsManager) outlive the engine and its provider
};

#endif // QMLICONPROVIDER_H
