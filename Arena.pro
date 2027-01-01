TEMPLATE = lib
TARGET = OpenRGBSteelSeriesArena
OBJECTS_DIR = Arena
MOC_DIR = Arena
CONFIG += plugin c++17
CONFIG -= debug_and_release
QT += widgets
OPENRGB = $$PWD/deps/OpenRGB
HID = $$PWD/deps/hidapi
INCLUDEPATH += $$OPENRGB $$OPENRGB/RGBController $$OPENRGB/dependencies/json $$HID/hidapi
HEADERS += Arena.h Controller.h Protocol.h Model.h
SOURCES += Arena.cpp
DISTFILES += Arena.json
win32 {
    DEFINES += HID_API_NO_EXPORT_DEFINE
    fake_hid {
        TARGET = TestArena
        SOURCES += tests/fake.cpp
    } else {
        SOURCES += $$HID/windows/hid.c
    }
} else {
    CONFIG += link_pkgconfig
    PKGCONFIG += hidapi-hidraw
}
