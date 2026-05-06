QT += widgets core gui serialport network

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    app/Application.cpp \
    app/main.cpp \
    business/DataProcessor.cpp \
    business/DeviceManager.cpp \
    communication/VirtualPort.cpp \
    ui/CustomPlot.cpp \
    ui/Dialogs/AboutDialog.cpp \
    ui/Dialogs/ConfigDialog.cpp \
    ui/LedIndicator.cpp \
    ui/MainWindow/mainwindow.cpp

HEADERS += \
    app/include/Application.h \
    app/include/main.h \
    business/DataProcessor.h \
    business/DeviceManager.h \
    common/GlobalDefine.h \
    communication/AbstractPort.h \
    communication/VirtualPort.h \
    ui/CustomPlot.h \
    ui/Dialogs/AboutDialog.h \
    ui/Dialogs/ConfigDialog.h \
    ui/LedIndicator.h \
    ui/MainWindow/mainwindow.h

INCLUDEPATH += $$PWD/app/include
INCLUDEPATH += $$PWD/business
INCLUDEPATH += $$PWD/ui
INCLUDEPATH += $$PWD/ui/MainWindow
INCLUDEPATH += $$PWD/ui/Widgets
INCLUDEPATH += $$PWD/ui/Dialogs
INCLUDEPATH += $$PWD/common
INCLUDEPATH += $$PWD/communication

FORMS += \
    ui/Dialogs/AboutDialog.ui \
    ui/Dialogs/ConfigDialog.ui \
    ui/MainWindow/main.ui \
    ui/MainWindow/mainwindow.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

DISTFILES += \
    deploy/cross-build.sh \
    deploy/run.sh
