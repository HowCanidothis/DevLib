#ifndef QMLENGINE_H
#define QMLENGINE_H

class QQmlEngine;

// One QQmlEngine for the application: every QmlWidget is created with it (less memory, faster window opening).
// Created on the first Get() on the main thread; there the Quick Controls 2 style is set (before the first engine:
// the style is fixed when QtQuick.Controls 2 is imported for the first time) and the import path of the DevLib
// QML module is added ("import DevLib 1.0"), the image provider of IconsManager icons is registered (QmlIconProvider).
// QML type registration of the module goes here as well.
// Destruction: after QCoreApplication::aboutToQuit, as soon as no QmlWidget is alive. Windows are destroyed before
// QApplication (main.cpp), so the engine is deleted before QApplication, after the QML objects of every widget.
class QmlEngine
{
public:
    QmlEngine() = delete;

    static QQmlEngine* Get();

private:
    friend class QmlWidget;
    static QQmlEngine* acquire();
    static void release();
    static void destroyIfUnused();
};

#endif // QMLENGINE_H
