#include "qmlengine.h"

#include <QCoreApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickStyle>
#include <QThread>

#include <SharedModule/internal.hpp>

#include "qmliconprovider.h"

namespace {

struct QmlEngineState
{
    QQmlEngine* Engine = nullptr;
    qint32 WidgetsCount = 0;
    bool Quitting = false;
    bool Initialized = false; // style and quit handler: once per application
};

QmlEngineState& qmlEngineState()
{
    static QmlEngineState result;
    return result;
}

}

QQmlEngine* QmlEngine::Get()
{
    THREAD_ASSERT_IS_MAIN();
    auto* application = QCoreApplication::instance();
    Q_ASSERT(application != nullptr);
    auto& state = qmlEngineState();
    if(state.Engine == nullptr) {
        if(!state.Initialized) {
            state.Initialized = true;
            // Grayscale antialiasing of the QML text, as the widgets: the subpixel (LCD) default drew colored fringes in the
            // QML forms next to the widget pages. Read by the scene graph when the first QML window renders.
            if(!qEnvironmentVariableIsSet("QSG_DISTANCEFIELD_ANTIALIASING")) {
                qputenv("QSG_DISTANCEFIELD_ANTIALIASING", "gray");
            }
            QQuickStyle::setStyle(QStringLiteral("Fusion"));
            // QML text with gray antialiasing like the widgets: subpixel (ClearType) text in the QQuickWidget framebuffers
            // showed colored fringes next to the widget-based pages. Read by the scene graph when it is created.
            if(!qEnvironmentVariableIsSet("QSG_DISTANCEFIELD_ANTIALIASING")) {
                qputenv("QSG_DISTANCEFIELD_ANTIALIASING", "gray");
            }
            QObject::connect(application, &QCoreApplication::aboutToQuit, application, []{
                qmlEngineState().Quitting = true;
                destroyIfUnused();
            });
        }
        state.Engine = new QQmlEngine();
        // qmldir of the module: qrc:/DevLib/qml/DevLib/qmldir (quickmodule.qrc)
        state.Engine->addImportPath(QStringLiteral("qrc:/DevLib/qml"));
        // IconButton: "image://devlibicons/<name>"; the engine owns the provider
        auto* iconsRevision = new QmlIconsRevision(state.Engine);
        state.Engine->rootContext()->setContextProperty(QStringLiteral("IconsRevision"), iconsRevision);
        state.Engine->addImageProvider(QmlIconProvider::Id, new QmlIconProvider(iconsRevision));
    }
    return state.Engine;
}

QQmlEngine* QmlEngine::acquire()
{
    auto* engine = Get();
    ++qmlEngineState().WidgetsCount;
    return engine;
}

void QmlEngine::release()
{
    THREAD_ASSERT_IS_MAIN();
    auto& state = qmlEngineState();
    Q_ASSERT(state.WidgetsCount > 0);
    --state.WidgetsCount;
    destroyIfUnused();
}

void QmlEngine::destroyIfUnused()
{
    auto& state = qmlEngineState();
    if(state.Quitting && state.WidgetsCount == 0 && state.Engine != nullptr) {
        auto* engine = state.Engine;
        state.Engine = nullptr;
        delete engine;
    }
}
