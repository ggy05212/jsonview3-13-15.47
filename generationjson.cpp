#include "generationjson.h"
#include "ui_generationjson.h"

generationJson::generationJson(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::generationJson)
{
    ui->setupUi(this);
    ui->label->setText("🎯可拖动节点");
    ui->label->setStyleSheet(R"(
        QLabel{
            font-size:16px;
            font-weight:bold;
            color:#222;
            background-color:#FFFFFF;  /* 底色 */
            padding:4px;
        }
    )");
    ui->label->setAutoFillBackground(true); // 核心！

}

generationJson::~generationJson()
{
    delete ui;
}
