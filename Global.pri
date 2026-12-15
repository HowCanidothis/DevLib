#includeAll([removeMain])
#includes all .cpp .h .qrc .ui files recursivly from catalog where is pro or pri file located (which calls function),
#the function uses DEFINES to watch which pro or pri files already loaded so
#if it called twice, it will not include dublicated files
#removeMain should be always true when it called in pri files and always false in pro, by default it's false

force_debug_info {
DEFINES += QT_PROFILE
}

for(VAR,$$list($$(BUILD_CONFIG))) {
    CONFIG += $$VAR
}

excludeUi {
    DEFINES += FORCE_NO_UI
    export(DEFINES)
}

defineTest(includeAll) {

sources = $$files(*.cpp, true)
removeMain = $$1
isEmpty(removeMain) {
    removeMain = false
}

if($$removeMain) {
    mains = $$files(*main.cpp, true)
    for(val, mains) {
        sources -= $$val
    }
}


headers = $$files(*.h, true)
forms = $$files(*.ui, true)
resources = $$files(*.qrc, true)
# No *.hpp to PRECOMPILED_HEADER: qmake (MSVC) takes the first value only - the module internal.hpp files collected here never
# were precompiled. The default precompiled header is SharedModule/internal.hpp (StdSharedModule.pri); a project sets its own.

defineTest(includeFiles) {
    absfilepath

    excludeUi {
        for(var, $$1) {
            firstFolder = $$section(var, /, 0, 0)
            !equals(firstFolder, "Ui") {
                absfilepath += $$absolute_path($$var)
                $$2 *= $$absfilepath
            } else {
                #message(excluding $$var)
            }
        }
    } else {
        for(var, $$1){
            absfilepath += $$absolute_path($$var)
            $$2 *= $$absfilepath
        }
    }

    export($$2)
    return(true)
}#includeFiles

includeFiles(sources, SOURCES)
includeFiles(headers, HEADERS)
includeFiles(forms, FORMS)
includeFiles(resources, RESOURCES)

}#includeAll

win32-g++ {
    QMAKE_CXXFLAGS += -Wno-missing-field-initializers
}

#setBuildDirectory([buildPath]); BUILD_DIR_SUFFIX (optional) is appended to DESTDIR: bin_debug + _testlib
defineTest(setBuildDirectory) {
    buildPath = $$1

    CONFIG(force_debug_info) {
        message(Profiling)
        BUILDTYPE = profile
        DESTDIR = $$join(buildPath,,,_profile)
    } else {
        CONFIG(debug, debug|release) {
            BUILDTYPE = debug
            DESTDIR = $$join(buildPath,,,_debug)
        } else {
            BUILDTYPE = release
            DESTDIR = $$join(buildPath,,,_release)
        }
    }
    !isEmpty(BUILD_DIR_SUFFIX): DESTDIR = $$join(DESTDIR,,,$$BUILD_DIR_SUFFIX)

    message($$DESTDIR)

    OBJECTS_DIR = $$OUT_PWD/$$BUILDTYPE/obj
    MOC_DIR = $$OUT_PWD/$$BUILDTYPE/moc
    RCC_DIR = $$OUT_PWD/$$BUILDTYPE/rcc
    UI_DIR = $$OUT_PWD/$$BUILDTYPE/ui
    PRECOMPILED_DIR = $$OUT_PWD/$$BUILDTYPE/pch

    export(DESTDIR)
    export(OBJECTS_DIR)
    export(MOC_DIR)
    export(RCC_DIR)
    export(UI_DIR)
    export(CONFIG)
    export(PRECOMPILED_DIR)
}

defineTest(makeDeploy) {
    ignoreQt = $$1
    for(FILE,DEPLOY_FILES){
        QMAKE_POST_LINK +=$$quote($(COPY_DIR) $$system_path($${FILE}) $$system_path($${DESTDIR}) $$escape_expand(\n\t))
    }

    for(DIR,DEPLOY_DIRS){
        QMAKE_POST_LINK +=$$quote($(COPY_DIR) $$system_path($${DIR}) $$system_path($${DESTDIR}/$$basename(DIR)) $$escape_expand(\n\t))
    }

    if(!$$ignoreQt) {
        DEPLOY_COMMAND = $$shell_quote($$system_path($$[QT_INSTALL_BINS]/windeployqt))
        # $${TARGET}.exe, not $$TARGET.exe: qmake reads the dot as part of the variable name ("TARGET.exe" is empty)
        DEPLOY_ARG += $$shell_quote($$system_path($$DESTDIR/$${TARGET}.exe))
        # QML imports (QtQuick, Controls 2 ...) are deployed only for the QML folders the modules list (QuickModule.pri)
        for(QML_DIR, DEPLOY_QML_DIRS) {
            DEPLOY_ARG += --qmldir $$shell_quote($$system_path($$QML_DIR))
        }
        DEPLOY_ARG += $$EOL
        QMAKE_POST_LINK += $${DEPLOY_COMMAND} $${DEPLOY_ARG}
    }

    export(QMAKE_POST_LINK)
}
