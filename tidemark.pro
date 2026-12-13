# Tidemark: a local-first journal and scheduler for Omarchy and Debian.
QT += core gui qml quick quickcontrols2 dbus sql network

CONFIG += c++17 release
TARGET = tidemark
TEMPLATE = app
VERSION = 1.0.0
DEFINES += TIDEMARK_VERSION=\\\"$$VERSION\\\"

LIBS += -lcrypto

HEADERS += $$files(src/*.h)
SOURCES += $$files(src/*.cpp)
RESOURCES += src/resources.qrc
