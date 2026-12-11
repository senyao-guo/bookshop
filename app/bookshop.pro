QT       += core gui widgets sql
CONFIG   += c++17
TEMPLATE  = app
TARGET    = bookshop

SOURCES += \
    main.cpp \
    logindialog.cpp \
    mainwindow.cpp \
    db.cpp

HEADERS += \
    logindialog.h \
    mainwindow.h \
    db.h
