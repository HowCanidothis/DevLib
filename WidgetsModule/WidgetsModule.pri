includeAll(true)

DEFINES += WIDGETS_MODULE_LIB

# R1-62: the background UI automation server (Utils/widgetsuiautomation.cpp) is built only into debug and profile builds; a
# release build has no pipe at all (WidgetsUiAutomation::StartIfEnabled is a stub returning nullptr). Profile = release with
# force_debug_info (Global.pri, build.bat profile).
CONFIG(release, debug|release):!force_debug_info {
    DEFINES += WIDGETS_NO_UI_AUTOMATION
}

win32 {
LIBS *= user32.lib
}
