#
# GRIFFON : module de cartes du scénario
# Plugin Qt chargé par PluginsBuilder via le MIME application/x-starc/editor/screenplay/text/cards (et .../treatment/cards)
#
TEMPLATE = lib

CONFIG += plugin c++1z
QT += widgets

TARGET = griffoncardsplugin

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
    griffon_card_item.h \
    griffon_cards_graphics_view.h \
    griffon_cards_manager.h \
    griffon_cards_model.h \
    griffon_cards_view.h

SOURCES += \
    griffon_card_item.cpp \
    griffon_cards_graphics_view.cpp \
    griffon_cards_manager.cpp \
    griffon_cards_model.cpp \
    griffon_cards_view.cpp

mac {
    load(resolve_target)
    QMAKE_POST_LINK += install_name_tool -change libcorelib.dylib @executable_path/../Frameworks/libcorelib.dylib $$QMAKE_RESOLVED_TARGET
}
