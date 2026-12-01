QT       += core gui widgets network serialport
TARGET    = modbus-slave
TEMPLATE  = app
CONFIG   += c++11

INCLUDEPATH += $$PWD/src

SOURCES += \
    src/main.cpp \
    src/slavemainwindow.cpp \
    src/slavepanel.cpp \
    src/slaveview.cpp \
    src/commlogview.cpp \
    src/addregisterdialog.cpp \
    src/aboutdialog.cpp \
    src/registertypes.cpp \
    src/registerpoint.cpp \
    src/modbuscodec.cpp \
    src/commmonitor.cpp \
    src/errorcodes.cpp \
    src/slavedata.cpp \
    src/slaveengine.cpp \
    src/tcpservertransport.cpp \
    src/udpservertransport.cpp \
    src/serialtransport.cpp

HEADERS += \
    src/slavemainwindow.h \
    src/slavepanel.h \
    src/slaveview.h \
    src/commlogview.h \
    src/addregisterdialog.h \
    src/aboutdialog.h \
    src/version.h \
    src/registertypes.h \
    src/registerpoint.h \
    src/modbuscodec.h \
    src/commmonitor.h \
    src/errorcodes.h \
    src/modbustransport.h \
    src/slavedata.h \
    src/slaveengine.h \
    src/slavecontroller.h \
    src/tcpservertransport.h \
    src/udpservertransport.h \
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
