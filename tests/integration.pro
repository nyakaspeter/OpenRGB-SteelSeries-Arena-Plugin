TEMPLATE = app
TARGET = integration
QT += widgets
CONFIG += console c++17
CONFIG -= app_bundle debug_and_release
R = $$PWD/../deps/OpenRGB
INCLUDEPATH += $$PWD/.. $$R $$R/RGBController $$R/dependencies/json
SOURCES += integration.cpp $$R/RGBController/RGBController.cpp $$R/RGBController/RGBController_Virtual.cpp $$R/StringUtils.cpp
