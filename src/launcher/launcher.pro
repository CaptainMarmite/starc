#
# GRIFFON : lanceur stable « lanceur-griffon.exe » (Windows seulement, sans Qt).
# Il se range dans le dossier qui contient les versions griffon-app-N et démarre toujours
# la plus récente. Le raccourci de Griffon pointe sur lui : plus besoin de le modifier
# à chaque nouvelle version. Voir core/management_layer/griffon_updater.h.
#
TEMPLATE = app
TARGET = lanceur-griffon
CONFIG -= qt
CONFIG += windows c++17
CONFIG -= app_bundle

DESTDIR = ../_build/

SOURCES += launcher.cpp

win32 {
    RC_FILE = launcher.rc
    LIBS += -luser32 -lshell32
    DEFINES += UNICODE _UNICODE
    QMAKE_CXXFLAGS += /utf-8
}
