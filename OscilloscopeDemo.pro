# ============================================
# OscilloscopeDemo — 双通道工业级实时曲线
# ============================================
# 支持 Qt5 和 Qt6
# 构建: qmake && make (或 mingw32-make)

QT += core gui widgets

greaterThan(QT_MAJOR_VERSION, 4): {
    QT += widgets
}

TARGET = OscilloscopeDemo
TEMPLATE = app

CONFIG += c++17
CONFIG -= debug_and_release

# --- 头文件搜索路径 ---
INCLUDEPATH += $$PWD/include

# --- 源文件 ---
SOURCES += \
    src/main.cpp \
    src/waveformgenerator.cpp \
    src/demogenerator.cpp \
    src/oscilloscopewidget.cpp \
    src/mainwindow.cpp

HEADERS += \
    include/ringbuffer.h \
    include/waveformgenerator.h \
    include/demogenerator.h \
    include/oscilloscopewidget.h \
    include/mainwindow.h

# 平台特定
win32 {
    CONFIG(debug, debug|release): CONFIG += console
    CONFIG(release, debug|release): CONFIG -= console
}

*-g++*|*-clang*|*-msvc* {
    QMAKE_CXXFLAGS += -Wall
}

# 中间产物放进 build/
MOC_DIR = build
OBJECTS_DIR = build
RCC_DIR = build
UI_DIR = build
