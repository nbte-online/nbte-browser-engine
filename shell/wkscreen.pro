QT += widgets network webkitwidgets
CONFIG += console c++14
SOURCES += wkscreen.cpp
# static WebKit: ICU and libxml2 from the sysroot, offscreen platform plugin
LIBS += -L$$PWD/../out/qt/lib -L$$PWD/../sysroot/usr/lib -lsicui18n -lsicuuc -lsicudata
QTPLUGIN.platforms = qoffscreen
