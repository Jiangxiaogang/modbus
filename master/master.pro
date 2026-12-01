QT       += core gui widgets network serialport
TARGET    = ModbusMaster
TEMPLATE  = app
CONFIG   += c++11

INCLUDEPATH += $$PWD/src

SOURCES += \
    src/main.cpp \
    src/mainwindow.cpp \
    src/connectionpanel.cpp \
    src/registerview.cpp \
    src/commlogview.cpp \
    src/addregisterdialog.cpp \
    src/aboutdialog.cpp \
    src/registertypes.cpp \
    src/registerpoint.cpp \
    src/modbuscodec.cpp \
    src/commmonitor.cpp \
    src/errorcodes.cpp \
    src/tcptransport.cpp \
    src/udptransport.cpp \
    src/modbusdevice.cpp \
    src/modbusworker.cpp \
    src/registerdata.cpp \
    src/serialtransport.cpp

HEADERS += \
    src/mainwindow.h \
    src/connectionpanel.h \
    src/registerview.h \
    src/commlogview.h \
    src/addregisterdialog.h \
    src/aboutdialog.h \
    src/version.h \
    src/registertypes.h \
    src/registerpoint.h \
    src/modbuscodec.h \
    src/commmonitor.h \
    src/errorcodes.h \
    src/modbuscontroller.h \
    src/tcptransport.h \
    src/udptransport.h \
    src/modbusdevice.h \
    src/modbusworker.h \
    src/registerdata.h \
    src/modbustransport.h \
    src/serialtransport.h

RC_FILE = res/app.rc

# 通过链接器的 /MANIFESTINPUT 嵌入应用清单，避免与 link.exe 生成的
# 清单资源（RT_MANIFEST/id=1）重复，导致 CVT1100 资源重复错误。
QMAKE_MANIFEST = $$PWD/res/app.manifest

win32-g++ {
    QMAKE_CFLAGS += -std=c11
    QMAKE_CXXFLAGS += -std=c++11
    QMAKE_CXXFLAGS_WARN_ON = -Wall
}

msvc {
    QMAKE_CFLAGS += /utf-8
    QMAKE_CXXFLAGS += /utf-8
}
