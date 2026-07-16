#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("OscilloscopeDemo");
    app.setOrganizationName("OscilloscopeDemo");

    // 全局暗色风格
    app.setStyleSheet(R"(
        QMainWindow {
            background-color: #0a0a0c;
        }
        QToolBar {
            background-color: #1a1a1e;
            border: none;
            spacing: 4px;
            padding: 4px;
        }
        QPushButton {
            background-color: #2a2a30;
            color: #ccc;
            border: 1px solid #444;
            padding: 4px 12px;
            border-radius: 3px;
        }
        QPushButton:hover {
            background-color: #3a3a40;
        }
        QPushButton:pressed {
            background-color: #1a1a20;
        }
        QComboBox {
            background-color: #2a2a30;
            color: #ccc;
            border: 1px solid #444;
            padding: 3px 8px;
            border-radius: 3px;
        }
        QComboBox:hover {
            background-color: #3a3a40;
        }
        QComboBox QAbstractItemView {
            background-color: #2a2a30;
            color: #ccc;
            selection-background-color: #3a3a50;
        }
        QDoubleSpinBox {
            background-color: #2a2a30;
            color: #ccc;
            border: 1px solid #444;
            padding: 3px 6px;
            border-radius: 3px;
        }
        QGroupBox {
            color: #aaa;
            border: 1px solid #333;
            border-radius: 5px;
            margin-top: 12px;
            padding-top: 16px;
            font-weight: bold;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 12px;
            padding: 0 6px;
        }
        QCheckBox {
            color: #ccc;
        }
        QLabel {
            color: #aaa;
        }
        QDockWidget {
            background-color: #121216;
            color: #aaa;
            border: 1px solid #222;
        }
        QStatusBar {
            background-color: #1a1a1e;
            color: #888;
            border-top: 1px solid #222;
        }
    )");

    MainWindow w;
    w.show();

    return app.exec();
}
