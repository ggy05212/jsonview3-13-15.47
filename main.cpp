#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    MainWindow w;
    w.show();
    // ===== 树控件美化样式 =====
    a.setStyleSheet(R"(
    QTreeWidget {
        background-color:#f8f9fa;
        border:1px solid #d0d8e0;
        border-radius:7px;
        padding:5px;
    }
    QTreeWidget::item {
        height:27px;
        padding-left:4px;
        border-radius:4px;
    }
    QTreeWidget::item:selected {
        background-color:#3B566A;
        color:#ffffff;
    }
    QTreeWidget::item:hover:!selected {
        background-color:#eaf0f5;
    }
    )");
    return a.exec();
}
