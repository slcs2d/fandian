QT += core gui widgets concurrent
CONFIG += c++17 release
CONFIG -= debug
TARGET = FanDianManager
SOURCES += main.cpp transport.cpp
HEADERS += transport.h
RESOURCES += manager.qrc
INCLUDEPATH += "$$(FD_CURL_INCLUDE)"
LIBS += "$$(FD_CURL_DLL)"

win32:LIBS += -ladvapi32

win32:RC_ICONS = manager-icon.ico
