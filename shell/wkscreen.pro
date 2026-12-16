QT += widgets network webkitwidgets
CONFIG += console c++14
SOURCES += wkscreen.cpp statvfs_fix.c
# static WebKit: ICU and libxml2 from the sysroot, offscreen platform plugin
LIBS += -L$$PWD/../out/qt/lib -L$$PWD/../sysroot/usr/lib -lsicui18n -lsicuuc -lsicudata
QTPLUGIN.platforms = qoffscreen
QMAKE_LFLAGS += -Wl,--wrap=statvfs -Wl,--wrap=fstatvfs   # statvfs_fix.c: libc writes 168 bytes, Qt knows 108
