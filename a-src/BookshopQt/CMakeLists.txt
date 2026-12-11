cmake_minimum_required(VERSION 3.16)

project(BookshopQt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# Qt 6.8 LTS + MinGW 64-bit
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)

add_executable(BookshopQt
    src/main.cpp
    src/UiUtil.cpp
    src/UiUtil.h
    src/LoginDialog.cpp
    src/LoginDialog.h
    src/MainWindow.cpp
    src/MainWindow.h
    src/pages/BookPage.cpp
    src/pages/BookPage.h
    src/pages/StockPage.cpp
    src/pages/StockPage.h
    src/pages/ShortagePage.cpp
    src/pages/ShortagePage.h
    src/pages/PurchasePage.cpp
    src/pages/PurchasePage.h
    src/pages/SupplierPage.cpp
    src/pages/SupplierPage.h
    src/pages/ResourcesPage.cpp
    src/pages/ResourcesPage.h
    src/db/Database.cpp
    src/db/Database.h
    src/db/Dao.cpp
    src/db/Dao.h
)

target_include_directories(BookshopQt PRIVATE src src/db src/pages)

target_link_libraries(BookshopQt PRIVATE Qt6::Widgets odbc32)

# 中文源码 + UTF-8 执行字符集
if (MSVC)
    target_compile_options(BookshopQt PRIVATE /utf-8)
else()
    target_compile_options(BookshopQt PRIVATE -finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()

# config.ini 复制到可执行文件旁边
add_custom_command(TARGET BookshopQt POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/config.ini"
            "$<TARGET_FILE_DIR:BookshopQt>/config.ini")
