QT += core gui widgets sql

CONFIG += c++17

TARGET = scheduler
TEMPLATE = app

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    db_manager.cpp \
    scheduler.cpp \
    loginview.cpp \
    adminview.cpp \
    instructorview.cpp \
    studentview.cpp \
    pdf_exporter.cpp

HEADERS += \
    mainwindow.h \
    db_manager.h \
    scheduler.h \
    loginview.h \
    adminview.h \
    instructorview.h \
    studentview.h \
    pdf_exporter.h

# Default rules for deployment
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
