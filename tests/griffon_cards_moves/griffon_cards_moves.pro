#
# GRIFFON : banc d'essai hors écran du module de cartes (voir tst_griffon_cards_moves.cpp)
# Se compile après le build principal (src/_build doit contenir corelib).
#
TEMPLATE = app
TARGET = tst_griffon_cards_moves
CONFIG += console c++17
QT += widgets sql

INCLUDEPATH += $$PWD/../../src $$PWD/../../src/corelib $$PWD/../../src/core
STARC_BUILD = $$clean_path($$PWD/../../src/_build)
LIBS += -L$$STARC_BUILD -lcorelib
DESTDIR = $$STARC_BUILD
SOURCES += tst_griffon_cards_moves.cpp \
    ../../src/core/management_layer/plugins/griffon_cards/griffon_cards_model.cpp
HEADERS += ../../src/core/management_layer/plugins/griffon_cards/griffon_cards_model.h
