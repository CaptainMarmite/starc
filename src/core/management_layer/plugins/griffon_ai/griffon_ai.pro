#
# GRIFFON : module IA (squelette)
# Plugin Qt chargé par PluginsBuilder via le MIME application/x-starc/editor/griffon/ai
#
TEMPLATE = lib

CONFIG += plugin c++1z
QT += widgets network

TARGET = griffonaiplugin

DEFINES += MANAGER_PLUGIN
DEFINES += QT_DEPRECATED_WARNINGS

mac {
    DESTDIR = ../../../../_build/starcapp.app/Contents/PlugIns
    CORELIBDIR = ../../../../_build/starcapp.app/Contents/Frameworks
} else {
    DESTDIR = ../../../../_build/plugins
    CORELIBDIR = ../../../../_build
}

INCLUDEPATH += $$PWD/../../../..

LIBS += -L$$CORELIBDIR/ -lcorelib
INCLUDEPATH += $$PWD/../../../../corelib
DEPENDPATH += $$PWD/../../../../corelib

HEADERS += \
    griffon_ai_manager.h \
    griffon_ai_view.h

SOURCES += \
    griffon_ai_manager.cpp \
    griffon_ai_view.cpp

mac {
    load(resolve_target)
    QMAKE_POST_LINK += install_name_tool -change libcorelib.dylib @executable_path/../Frameworks/libcorelib.dylib $$QMAKE_RESOLVED_TARGET
}
