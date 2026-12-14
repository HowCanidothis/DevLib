includeAll(true)

QT += qml quick quickwidgets quickcontrols2

DEFINES += QUICK_MODULE_LIB

# Qt Creator code model only: resolves "import DevLib 1.0" in .qml files
QML_IMPORT_PATH += $$PWD/qml

# windeployqt --qmldir (makeDeploy in Global.pri): QML imports of the module's QML files
DEPLOY_QML_DIRS += $$PWD/qml
