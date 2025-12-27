# =============================================================
#  航班管理系统 - 后端服务器 (FlightServer)
# =============================================================
# 1. 核心模块加载：必须包含 core, sql, network, httpserver
QT       += core gui network sql httpserver

# 2. 如果不需要显示图形界面（纯后台），可以禁用 GUI（可选）
# QT -= gui

# 3. 基础配置
TARGET = FlightServer
CONFIG += c++17 console
CONFIG -= app_bundle

# 4. 源文件 (只包含后端逻辑)
SOURCES += main.cpp

# 5. 头文件
HEADERS += db_manager.h \
           data_generator.h \
           utils.h \
           auth_handler.h \
           admin_handler.h \
           flight_order_handler.h \
           user_handler.h

# 注意：这里绝对不能有 mainwindow 或 .ui 文件
