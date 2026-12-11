QT       += core gui widgets sql
CONFIG   += c++17
TEMPLATE  = app
TARGET    = bookshop

INCLUDEPATH += a/src

SOURCES += \
    main.cpp \
    logindialog.cpp \
    mainwindow.cpp \
    db.cpp \
    a/src/UiUtil.cpp \
    a/src/db/Database.cpp \
    a/src/db/Dao.cpp \
    a/src/pages/BookPage.cpp \
    a/src/pages/StockPage.cpp \
    a/src/pages/ShortagePage.cpp \
    a/src/pages/PurchasePage.cpp \
    a/src/pages/SupplierPage.cpp \
    a/src/pages/ResourcesPage.cpp

HEADERS += \
    logindialog.h \
    mainwindow.h \
    db.h \
    a/src/UiUtil.h \
    a/src/db/Database.h \
    a/src/db/Dao.h \
    a/src/pages/BookPage.h \
    a/src/pages/StockPage.h \
    a/src/pages/ShortagePage.h \
    a/src/pages/PurchasePage.h \
    a/src/pages/SupplierPage.h \
    a/src/pages/ResourcesPage.h

LIBS += -lodbc32
