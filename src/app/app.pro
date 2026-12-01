TEMPLATE = app
#
# GRIFFON : l'exécutable s'appelle griffon (griffon.exe sous Windows) pour ne pas
# porter le même nom qu'un Story Architect installé. Sous macOS le nom du bundle
# starcapp.app est référencé par tous les .pro des plugins : on le garde.
#
macx {
    TARGET = starcapp
} else {
    TARGET = griffon
}

CONFIG += c++1z
CONFIG += force_debug_info
CONFIG += separate_debug_info
QT += core gui widgets

DEFINES += QT_DEPRECATED_WARNINGS

DESTDIR = ../_build/

INCLUDEPATH += ..

LIBS += -L$$DESTDIR

SOURCES += \
        application.cpp \
        main.cpp

HEADERS += \
    application.h

win32:RC_FILE = app.rc
macx {
    ICON = icon.icns
    QMAKE_INFO_PLIST = Info.plist
}
