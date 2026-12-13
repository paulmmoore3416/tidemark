QT += core gui qml quick quickcontrols2 dbus sql network testlib
CONFIG += c++17 testcase
TARGET = tidemark_tests
TEMPLATE = app
LIBS += -lcrypto
INCLUDEPATH += ../src

HEADERS += $$files(../src/*.h)
SOURCES += tidemark_tests.cpp $$files(../src/*.cpp)
SOURCES -= ../src/main.cpp
RESOURCES += ../src/resources.qrc
