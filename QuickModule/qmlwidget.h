#ifndef QMLWIDGET_H
#define QMLWIDGET_H

#include <QPointer>
#include <QQuickWidget>

#include <PropertiesModule/internal.hpp>

class QQmlComponent;
class QQmlContext;
class QQuickItem;

// Host of a QML window inside the widget UI (layouts, docking, window factories that return QWidget*).
// - shared engine (QmlEngine::Get());
// - props is published as the context property "props" in a context of this widget only (not in the root context
//   of the engine: windows would overwrite each other's props). If props is QmlProperties, the QML is unloaded when
//   it is destroyed first (QmlProperties::OnAboutToBeDestroyed), so QML never reads a deleted bridge, and bindings
//   are evaluated again when it gets a new key (QmlProperties::OnKeyAdded);
// - SizeRootObjectToView, transparent background (the parent widget is seen through the QML);
// - minimumSize and sizeHint follow implicitWidth/implicitHeight of the root item;
// - loading errors go to qWarning and Q_ASSERT in debug;
// - Tab / Backtab: inside the QML along its focus chain as usual, from its last (first) item to the next (previous)
//   widget of the window; coming by Tab (Backtab) from another widget - to the first (last) item. A Qt 5 QQuickWidget
//   keeps Tab inside: its focus chain is a loop.
// Q_OBJECT: qobject_cast<QmlWidget*> and className() (the automation API, WPSClient/API).
class QmlWidget : public QQuickWidget
{
    Q_OBJECT
    using Super = QQuickWidget;

public:
    static const QString PropsName;

    QmlWidget(const QUrl& source, QObject* props, QWidget* parent = nullptr);
    ~QmlWidget() override;

    QSize sizeHint() const override;

protected:
    bool focusNextPrevChild(bool next) override;
    void focusInEvent(QFocusEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    // The first (last) item of the QML focus chain; no item takes the focus - nullptr
    QQuickItem* focusChainEnd(bool first) const;
    // Tab / Backtab from the end of the QML focus chain: to the next (previous) widget of the window
    bool focusNextPrevWidget(bool next);
    void continueLoading();
    void onStatusChanged(QQuickWidget::Status status);
    void attachRoot();
    void detachRoot();
    void updateSizeHints();
    // Qt 5: a QQuickWidget rendered before its top-level reached its screen and final scale (QT_SCALE_FACTOR, fractional
    // DPI) keeps the old scale - zoomed and clipped content - until a resize; children get no ScreenChangeNotify.
    // Re-syncs the screen and the frame buffer (QQuickWidget handles QEvent::ScreenChangeInternal) after the widget is shown and
    // when its window moves to another screen, and when it is painted with another scale than its frame buffer has (the window
    // gets its scale later than the first show, and a widget of a fixed size gets no resize).
    void refreshScreen();
    void releaseContent();
    QSize implicitSize() const;

private:
    QUrl m_source;
    QPointer<QQmlContext> m_context;
    QPointer<QQmlComponent> m_component;
    QMetaObject::Connection m_loadingConnection;
    QMetaObject::Connection m_screenConnection;
    QPointer<QWindow> m_screenWindow;
    qreal m_frameScale; // the device pixel ratio the frame buffer was created with
    QVector<QMetaObject::Connection> m_rootConnections;
    DispatcherConnectionsSafe m_connections;
};

#endif // QMLWIDGET_H
