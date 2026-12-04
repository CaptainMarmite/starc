#
# GRIFFON : banc d'essai hors écran de l'affichage des beats (voir tst_griffon_beats.cpp)
# Se compile après le build principal (src/_build doit contenir corelib et les plugins).
#
TEMPLATE = app
TARGET = tst_griffon_beats
CONFIG += console c++17
QT += widgets sql

INCLUDEPATH += $$PWD/../../src $$PWD/../../src/corelib $$PWD/../../src/core
STARC_BUILD = $$clean_path($$PWD/../../src/_build)
LIBS += -L$$STARC_BUILD -lcorelib
DESTDIR = $$STARC_BUILD
SOURCES += tst_griffon_beats.cpp
