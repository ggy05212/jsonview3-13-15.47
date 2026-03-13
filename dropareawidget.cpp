#include "dropareawidget.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QDataStream>
#include <QMessageBox>
#include <QKeyEvent>
#include <QFrame>
#include <QApplication>
#include <QFileDialog>
#include <QMenu>
#include <QAction>
#include <QDebug>
#include <QStyledItemDelegate>
#include <QPainter>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

namespace
{
    static QTreeWidgetItem* readPathItem(QDataStream& ds)
    {
        QString path;
        int cnt;
        ds >> path >> cnt;

        auto item = new QTreeWidgetItem;
        QString name = path.split('/').last();
        item->setText(1, name);
        item->setText(2, "");


        for (int i = 0; i < cnt; ++i)
            item->addChild(readPathItem(ds));
        return item;
    }

    class DropTree : public QTreeWidget
    {
    public:
        explicit DropTree(QWidget* p = nullptr) : QTreeWidget(p)
        {
            setAcceptDrops(true);
            setDropIndicatorShown(true);
            setDragDropMode(QAbstractItemView::DropOnly);
            setIndentation(18);

            setColumnCount(3);
            setHeaderLabels({"序号", "节点", "值"});
            setColumnWidth(0, 50);
            setColumnWidth(1, 220);
            setAlternatingRowColors(true);

            // 美化树控件
            setStyleSheet(R"(
                QTreeWidget {
                    border: 1px solid #d1d5db;
                    border-radius: 8px;
                    background-color: #ffffff;
                }
                QTreeWidget::item {
                    height: 26px;
                }
                QTreeWidget::item:alternate {
                    background-color: #f9fafb;
                }
                QTreeWidget::item:selected {
                    background-color: #3b82f6;
                    color: white;
                }
                QHeaderView::section {
                    background-color: #f3f4f6;
                    padding: 6px;
                    border: none;
                }
            )");
        }

        void refreshTreeNumbers() {
            int num = 1;
            for (int i = 0; i < topLevelItemCount(); ++i) {
                refreshItemRecursive(topLevelItem(i), num);
            }
        }

    private:
        void refreshItemRecursive(QTreeWidgetItem* item, int& num) {
            if (!item) return;
            item->setText(0, QString::number(num++));
            for (int i = 0; i < item->childCount(); ++i) {
                refreshItemRecursive(item->child(i), num);
            }
        }

    protected:
        bool dropMimeData(QTreeWidgetItem* parent, int idx, const QMimeData* data, Qt::DropAction action) override
        {
            qDebug() << "\n=====================================";
            qDebug() << " 开始处理拖拽";

            if (!data->hasFormat("application/x-treewidget-items")) {
                qDebug() << " 拖拽数据格式不匹配，退出";
                return false;
            }

            QByteArray ba = data->data("application/x-treewidget-items");
            QDataStream ds(&ba, QIODevice::ReadOnly);

            quint8 ver;
            ds >> ver;
            int count;
            ds >> count;

            qDebug() << "拖拽版本：" << ver << "  节点数量：" << count;
            qDebug() << "目标父节点：" << (parent ? parent->text(1) : "顶层");
            qDebug() << "插入索引：" << idx;

            QStringList texts;
            int pos = idx;

            for (int i = 0; i < count; ++i)
            {
                auto item = readPathItem(ds);
                QString nodeName = item->text(1);
                texts << nodeName;

                qDebug() << "   ➡️  拖入节点：" << nodeName;

                if (parent)
                    parent->insertChild(pos++, item);
                else
                    insertTopLevelItem(pos++, item);
            }

            refreshTreeNumbers();
            qDebug() << " 序号已刷新";

            auto owner = qobject_cast<DropAreaWidget*>(parentWidget());
            if (owner) {
                owner->saveDropState(texts, parent, idx);
                qDebug() << " 拖拽状态已保存";
            }

            if (owner) {
                owner->refreshJsonPreview();
                qDebug() << " JSON 预览已刷新";
            }

            qDebug() << "=====================================\n";
            return true;
        }


        QStringList mimeTypes() const override
        {
            return {"application/x-treewidget-items"};
        }
    };
}

DropAreaWidget::DropAreaWidget(QWidget *parent) : QWidget(parent)
{
    // 按钮
    m_exportBtn = new QPushButton("📤 导出 JSON", this);
    m_clearBtn = new QPushButton("🗑️ 清空所有数据", this);

    // 全局窗口美化
    setStyleSheet("background-color: #ffffff;");

    QHBoxLayout* mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(2);

    m_tree = new DropTree(this);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);

    // ====================== 左侧：拖放区域 ======================
    QVBoxLayout* dropLayout = new QVBoxLayout;
    dropLayout->setContentsMargins(0, 0, 0, 0);
    dropLayout->setSpacing(2);
    QLabel* title1 = new QLabel("📂 拖放区域");
    title1->setStyleSheet("font-size:16px; font-weight:bold; color:#222;");
    dropLayout->addWidget(title1);

    QHBoxLayout* btnLayout = new QHBoxLayout;
    btnLayout->setContentsMargins(0,0,0,0);
    btnLayout->setSpacing(2);
    btnLayout->addWidget(m_exportBtn);
    btnLayout->addWidget(m_clearBtn);
    dropLayout->addLayout(btnLayout);
    dropLayout->addWidget(m_tree);
    mainLayout->addLayout(dropLayout, 6);

    // ====================== 右侧：JSON + 设置（垂直拆分，各占50%） ======================
    QVBoxLayout* rightLayout = new QVBoxLayout;
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(2);

    // ========== 右侧上半部分：JSON 实时预览（占 50% 高度） ==========
    QLabel* titleJson = new QLabel("📄 JSON 实时预览");
    titleJson->setStyleSheet("font-size:16px; font-weight:bold; color:#222;");

    m_jsonPreviewEdit = new QTextEdit(this);
    m_jsonPreviewEdit->setReadOnly(true);
    m_jsonPreviewEdit->setStyleSheet(R"(
        QTextEdit {
            background-color: #f9fafb;
            border: 1px solid #d1d5db;
            font-family: Consolas;
            font-size: 18px;
            padding: 8px;
            margin:0;
        }
    )");

    QVBoxLayout* jsonLayout = new QVBoxLayout;
    jsonLayout->setContentsMargins(0,0,0,0);
    jsonLayout->setSpacing(2);
    jsonLayout->addWidget(titleJson);
    jsonLayout->addWidget(m_jsonPreviewEdit);
    jsonLayout->setStretch(1, 1);

    // ========== 右侧下半部分：节点值设置（占 50% 高度，撑满） ==========
    QLabel* titleValue = new QLabel("⚙️ 节点值设置");
    titleValue->setStyleSheet("font-size:16px; font-weight:bold; color:#222;");

    QLabel* labelNode = new QLabel("当前节点：");
    labelNode->setStyleSheet("font-size:15px;");
    m_nodeNameLabel = new QLabel("未选中节点", this);
    m_nodeNameLabel->setStyleSheet("font-weight:bold; color:#3b82f6; font-size:16px;");

    QLabel* labelValue = new QLabel("设置值：");
    labelValue->setStyleSheet("font-size:15px;");
    m_valueEdit = new QLineEdit(this);
    m_valueEdit->setStyleSheet(R"(
        QLineEdit {
            border: 1px solid #d1d5db;
            padding: 12px;
            font-size: 16px;
            min-height: 36px;
        }
        QLineEdit:focus {
            border: 1px solid #3b82f6;
        }
    )");

    QVBoxLayout* valueLayout = new QVBoxLayout;
    valueLayout->setContentsMargins(0,0,0,0);
    valueLayout->setSpacing(8);
    valueLayout->addWidget(titleValue);
    valueLayout->addWidget(labelNode);
    valueLayout->addWidget(m_nodeNameLabel);
    valueLayout->addWidget(labelValue);
    valueLayout->addWidget(m_valueEdit);
    valueLayout->setStretch(4, 1);

    // 1:1 等高
    rightLayout->addLayout(jsonLayout, 1);
    rightLayout->addLayout(valueLayout, 1);

    mainLayout->addLayout(rightLayout, 4);

    // 按钮样式
    m_exportBtn->setStyleSheet("font-size:15px; background-color:#3b82f6; color:white; border:none; padding:10px; border-radius:4px;");
    m_clearBtn->setStyleSheet("font-size:15px; background-color:#ef4444; color:white; border:none; padding:10px; border-radius:4px;");

    connect(m_clearBtn, &QPushButton::clicked, this, &DropAreaWidget::clearAllData);
    connect(m_exportBtn, &QPushButton::clicked, this, &DropAreaWidget::exportJson);

    // 右键菜单
    m_menu = new QMenu(this);
    m_menu->setStyleSheet(R"(
        QMenu {
            background-color: #ffffff;
            border: 1px solid #d1d5db;
            font-size:14px;
        }
        QMenu::item {
            padding: 6px 20px;
        }
        QMenu::item:selected {
            background-color: #3b82f6;
            color: white;
        }
    )");

    QAction* del = new QAction("删除节点", this);
    connect(del, &QAction::triggered, this, &DropAreaWidget::deleteSelectedNode);
    m_menu->addAction(del);

    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, [this](QPoint p) {
        auto item = m_tree->itemAt(p);
        if (!item) return;
        m_tree->setCurrentItem(item);
        m_nodeNameLabel->setText(item->text(1));
        m_valueEdit->setText(item->text(2));
        m_menu->exec(m_tree->mapToGlobal(p));
    });

    connect(m_tree, &QTreeWidget::itemClicked, [this](QTreeWidgetItem* item) {
        if (!item) return;
        QString name = item->text(1);
        QStringList locked = {"data", "byt", "bit", "Message"};
        m_valueEdit->setEnabled(!locked.contains(name));
        m_nodeNameLabel->setText(name);
        m_valueEdit->setText(item->text(2));
    });

    connect(m_valueEdit, &QLineEdit::returnPressed, this, &DropAreaWidget::saveNodeValue);
    qApp->installEventFilter(this);
    refreshJsonPreview();
}
void DropAreaWidget::refreshJsonPreview()
{
    if (!m_jsonPreviewEdit) return;
    auto& root = DataManager::instance()->getRoot();
    bool hasDataInTree = (m_tree->topLevelItemCount() > 0);

    // 如果完全没数据，清空预览
    if (!hasDataInTree && root.data.isEmpty() && root.id.isEmpty() && root.name.isEmpty()) {
        m_jsonPreviewEdit->clear();
        return;
    }

    QString json;
    json += "{\n";

    // ======================
    // 智能输出：有值才显示
    // ======================
    QStringList topFields;

    if (!root.id.isEmpty())
        topFields.append("    \"id\": \"" + root.id + "\"");

    if (!root.name.isEmpty())
        topFields.append("    \"name\": \"" + root.name + "\"");

    // 输出顶层字段
    for (int i = 0; i < topFields.size(); ++i) {
        json += topFields[i];
        if (i != topFields.size() - 1 || !root.data.isEmpty())
            json += ",";
        json += "\n";
    }

    // ======================
    // data 有值才显示
    // ======================
    if (!root.data.isEmpty()) {
        json += "    \"data\": [\n";

        int realOutputCount = 0;
        for (int i = 0; i < root.data.size(); i++) {
            const auto& item = root.data[i];
            if (item.code.isEmpty() && item.name.isEmpty() && item.byt.isEmpty() && item.bit.isEmpty())
                continue;

            if (realOutputCount > 0) json += ",\n";

            json += "        {\n";
            json += "            \"code\": \"" + item.code + "\",\n";
            json += "            \"name\": \"" + item.name + "\",\n";
            json += "            \"dataType\": \"" + item.dataType + "\",\n";
            json += "            \"start\": " + QString::number(item.start) + ",\n";
            json += "            \"length\": " + QString::number(item.length) + ",\n";
            json += "            \"switch_bytbit\": " + QString::number(item.switch_bytbit) + ",\n";

            json += "            \"byt\": [\n";
            int bytCount = item.byt.size();
            for (int j = 0; j < bytCount; j++) {
                const auto& b = item.byt[j];
                json += "                {\n";
                json += "                    \"code\": \"" + b.code + "\",\n";
                json += "                    \"min\": \"" + b.min + "\",\n";
                json += "                    \"max\": \"" + b.max + "\",\n";
                json += "                    \"unit\": \"" + b.unit + "\",\n";
                json += "                    \"Offset\": \"" + b.Offset + "\",\n";
                json += "                    \"factor\": \"" + b.factor + "\",\n";
                json += "                    \"switch_result\": " + QString::number(b.switch_result) + ",\n";
                json += "                    \"result\": \"\"\n";
                json += "                }";
                if (j != bytCount-1) json += ",";
                json += "\n";
            }
            json += "            ],\n";

            json += "            \"bit\": [\n";
            int bitCount = item.bit.size();
            for (int k = 0; k < bitCount; k++) {
                const auto& b = item.bit[k];
                json += "                {\n";
                json += "                    \"name\": \"" + b.name + "\",\n";
                json += "                    \"bit_start\": " + QString::number(b.bit_start) + ",\n";
                json += "                    \"bit_length\": " + QString::number(b.bit_length) + ",\n";
                json += "                    \"Message\": [\n";

                int msgCount = b.Message.size();
                for (int m = 0; m < msgCount; m++) {
                    const auto& msg = b.Message[m];
                    json += "                        {\n";
                    json += "                            \"code\": \"" + msg.code + "\",\n";
                    json += "                            \"min\": \"" + msg.min + "\",\n";
                    json += "                            \"max\": \"" + msg.max + "\",\n";
                    json += "                            \"unit\": \"" + msg.unit + "\",\n";
                    json += "                            \"Offset\": \"" + msg.Offset + "\",\n";
                    json += "                            \"factor\": \"" + msg.factor + "\",\n";
                    json += "                            \"switch_result\": " + QString::number(msg.switch_result) + ",\n";
                    json += "                            \"result\": \"\"\n";
                    json += "                        }";
                    if (m != msgCount-1) json += ",";
                    json += "\n";
                }
                json += "                    ]\n";
                json += "                }";
                if (k != bitCount-1) json += ",";
                json += "\n";
            }
            json += "            ]\n";
            json += "        }";
            realOutputCount++;
        }

        json += "\n    ]\n";
    }

    json += "}";

    m_jsonPreviewEdit->setPlainText(json);
}

bool DropAreaWidget::eventFilter(QObject* w, QEvent* e)
{
    if (e->type() == QKeyEvent::KeyPress)
    {
        QKeyEvent* ke = static_cast<QKeyEvent*>(e);
        if (ke->matches(QKeySequence::Undo))
        {
            undoLastAction();
            return true;
        }
    }
    return QWidget::eventFilter(w,e);
}

void DropAreaWidget::saveNodeValue()
{
    qDebug() << "\n=====================================";
    qDebug() << " 触发保存：saveNodeValue()";

    auto item = m_tree->currentItem();
    if (!item)
    {
        QMessageBox::warning(this,"提示","请先选中节点！");
        qDebug() << " 错误：未选中节点！";
        return;
    }

    QString oldVal = item->text(2);
    QString newVal = m_valueEdit->text().trimmed();
    QString path = getItemPath(item);

    qDebug() << " 旧值：" << oldVal;
    qDebug() << " 新值：" << newVal;
    qDebug() << " 节点路径：" << path;

    if (oldVal == newVal) {
        qDebug() << " 值未变化，跳过保存";
        return;
    }

    updateDataManagerByPath(path, newVal);
    saveEditState(item, oldVal, newVal);
    item->setText(2, newVal);
    refreshJsonPreview();

    qDebug() << " 节点界面值已更新";
    qDebug() << " JSON 预览已刷新";
}

void DropAreaWidget::updateDataManagerByPath(const QString& path, const QString& value)
{
    qDebug() << "\n=====================================";
    qDebug() << " 进入数据更新：updateDataManagerByPath()";
    qDebug() << " 路径：" << path;
    qDebug() << " 写入值：" << value;

    auto& root = DataManager::instance()->getRoot();
    QString fullPath = path;
    if (!path.startsWith("data/") && path != "id" && path != "name") {
        fullPath = "data/" + path;
    }

    QStringList parts = fullPath.split('/');
    qDebug() << " 分割后路径：" << parts;

    if (path == "id") {
        root.id = value;
        qDebug() << " 成功写入 root.id = " << value;
        return;
    }
    if (path == "name") {
        if (root.data.isEmpty()) {
            root.name = value;
            qDebug() << " 成功写入 root.name = " << value;
            return;
        } else {
            fullPath = "data/name";
            parts = fullPath.split('/');
        }
    }

    if (parts.size() < 2 || parts[0] != "data") {
        qDebug() << " 路径格式错误，退出";
        return;
    }

    DataItem* targetData = nullptr;

    if (parts[1] == "code") {
        qDebug() << " 处理字段：code";

        for (auto& d : root.data) {
            if (d.code == value) {
                targetData = &d;
                break;
            }
        }

        if (!targetData) {
            for (auto& d : root.data) {
                if (d.code.isEmpty()) {
                    targetData = &d;
                    break;
                }
            }
        }

        if (!targetData) {
            root.data.append(DataItem());
            targetData = &root.data.last();
            qDebug() << " 新建 data 项";
        }

        targetData->code = value;
        qDebug() << " 成功设置 code = " << value;
        return;
    }

    if (!targetData) {
        if (root.data.isEmpty()) {
            root.data.append(DataItem());
            qDebug() << " data 为空，自动新建";
        }
        targetData = &root.data.last();
        qDebug() << " 使用最后一个 data 项";
    }

    if (parts.size() == 2) {
        QString f = parts[1];
        qDebug() << " 处理 data 顶层字段：" << f;

        if (f == "code") targetData->code = value;
        else if (f == "name") targetData->name = value;
        else if (f == "dataType") targetData->dataType = value;
        else if (f == "start") targetData->start = value.toInt();
        else if (f == "length") targetData->length = value.toInt();
        else if (f == "switch_bytbit") targetData->switch_bytbit = value.toInt();
        return;
    }

    if (parts[1] == "byt") {
        qDebug() << " 处理 byt";

        if (targetData->byt.isEmpty())
            targetData->byt.append(BytItem());

        BytItem& byt = targetData->byt.last();
        QString f = parts[2];
        qDebug() << " byt 字段：" << f;

        if (f == "code")   byt.code = value;
        else if (f == "min")    byt.min = value;
        else if (f == "max")    byt.max = value;
        else if (f == "unit")   byt.unit = value;
        else if (f == "Offset") byt.Offset = value;
        else if (f == "factor") byt.factor = value;
        else if (f == "switch_result") byt.switch_result = value.toInt();
        else if (f == "result") byt.result = value;
        return;
    }

    if (parts[1] == "bit") {
        qDebug() << " 处理 bit";

        if (parts.size() == 3 && parts[2] == "name") {
            targetData->bit.append(BitItem());
            qDebug() << " 追加新 BitItem";
        }

        if (targetData->bit.isEmpty())
            targetData->bit.append(BitItem());

        BitItem& bit = targetData->bit.last();

        if (parts.size() == 3) {
            QString f = parts[2];
            qDebug() << " bit 字段：" << f;

            if (f == "name") bit.name = value;
            else if (f == "bit_start") bit.bit_start = value.toInt();
            else if (f == "bit_length") bit.bit_length = value.toInt();
            return;
        }

        if (parts.size() >= 4 && parts[2] == "Message") {
            qDebug() << " 处理 Message";

            if (bit.Message.isEmpty())
                bit.Message.append(BitMessageItem());

            BitMessageItem& msg = bit.Message.last();
            QString f = parts[3];

            if (f == "code")   msg.code = value;
            else if (f == "min")    msg.min = value;
            else if (f == "max")    msg.max = value;
            else if (f == "unit")   msg.unit = value;
            else if (f == "Offset") msg.Offset = value;
            else if (f == "factor") msg.factor = value;
            else if (f == "switch_result") msg.switch_result = value.toInt();
            else if (f == "result") msg.result = value;
            return;
        }
    }
}

void DropAreaWidget::deleteSelectedNode()
{
    auto item = m_tree->currentItem();
    if (!item) return;

    if (QMessageBox::question(this,"确认","确认删除该节点？") != QMessageBox::Yes)
        return;

    QString nodeCode = item->text(1);
    QString path = getItemPath(item); // 关键：获取完整路径，如 data/code
    saveDeleteState(item);

    delete item;
    item = nullptr;

    static_cast<DropTree*>(m_tree)->refreshTreeNumbers();

    auto& root = DataManager::instance()->getRoot();

    // ==============================================
    // 【修复 1】删除顶层 id / name
    // ==============================================
    if (path == "id") {
        root.id.clear();
    }
    else if (path == "name") {
        root.name.clear();
    }

    // ==============================================
    // 【修复 2】删除 data 下的字段：code / name / start / length 等
    // ==============================================
    else if (path.startsWith("data/")) {
        if (root.data.isEmpty()) return;

        DataItem& item = root.data.last(); // 取当前正在编辑的 data 项
        QString field = path.split("/").last();

        // 清空对应字段
        if (field == "code") item.code.clear();
        else if (field == "name") item.name.clear();
        else if (field == "dataType") item.dataType.clear();
        else if (field == "start") item.start = 0;
        else if (field == "length") item.length = 0;
        else if (field == "switch_bytbit") item.switch_bytbit = 0;

        // byt / bit 子项删除
        else if (path.startsWith("data/byt/")) {
            if (!item.byt.isEmpty()) {
                BytItem& b = item.byt.last();
                if (field == "code") b.code.clear();
                else if (field == "min") b.min.clear();
                else if (field == "max") b.max.clear();
                else if (field == "unit") b.unit.clear();
                else if (field == "Offset") b.Offset.clear();
                else if (field == "factor") b.factor.clear();
            }
        }
        else if (path.startsWith("data/bit/")) {
            if (!item.bit.isEmpty()) {
                BitItem& b = item.bit.last();
                if (field == "name") b.name.clear();
                else if (field == "bit_start") b.bit_start = 0;
                else if (field == "bit_length") b.bit_length = 0;
            }
        }
    }

    // ==============================================
    // 【原来逻辑】删除整条 data
    // ==============================================
    else {
        for (auto it = root.data.begin(); it != root.data.end(); ) {
            if (it->code == nodeCode) {
                it = root.data.erase(it);
            } else {
                ++it;
            }
        }
    }

    m_nodeNameLabel->setText("未选中节点");
    m_valueEdit->clear();
    refreshJsonPreview();
}

void DropAreaWidget::exportJson()
{
    DataManager::instance()->saveJsonFile();
    refreshJsonPreview();
}

void DropAreaWidget::undoLastAction()
{
    if (m_undoStack.isEmpty()) { QMessageBox::information(this,"提示","无操作可撤销"); return; }
    auto act = m_undoStack.last();
    m_undoStack.pop_back();

    if (act.type == Drop) {
        auto parent = getItemByPath(act.parentPath);
        for (int i=0;i<act.texts.size();++i) {
            if (parent) delete parent->takeChild(act.index+i);
            else delete m_tree->takeTopLevelItem(act.index+i);
        }
    } else if (act.type == Delete) {
        auto parent = getItemByPath(act.parentPath);
        auto item = new QTreeWidgetItem;
        item->setText(1, act.texts[0]);
        if (parent) parent->insertChild(act.index, item);
        else m_tree->insertTopLevelItem(act.index, item);
    } else if (act.type == EditValue) {
        auto item = getItemByPath(act.parentPath);
        if (item) {
            item->setText(2, act.oldValue);
            m_valueEdit->setText(act.oldValue);
            updateDataManagerByPath(act.parentPath, act.oldValue);
        }
    }

    static_cast<DropTree*>(m_tree)->refreshTreeNumbers();
    refreshJsonPreview();
}

QString DropAreaWidget::getItemPath(QTreeWidgetItem* item)
{
    if (!item) return "";
    QString path = item->text(1);
    while (item->parent()) {
        item = item->parent();
        path = item->text(1) + "/" + path;
    }
    return path;
}

QTreeWidgetItem* DropAreaWidget::getItemByPath(const QString& path)
{
    if (path.isEmpty()) return nullptr;
    auto parts = path.split('/');
    QTreeWidgetItem* cur = nullptr;

    for (int i=0;i<m_tree->topLevelItemCount();++i) {
        if (m_tree->topLevelItem(i)->text(1) == parts[0]) {
            cur = m_tree->topLevelItem(i);
            break;
        }
    }
    if (!cur) return nullptr;

    for (int i=1;i<parts.size();++i) {
        bool ok = false;
        for (int k=0;k<cur->childCount();++k) {
            if (cur->child(k)->text(1) == parts[i]) {
                cur = cur->child(k);
                ok = true;
                break;
            }
        }
        if (!ok) return nullptr;
    }
    return cur;
}

void DropAreaWidget::saveDropState(const QStringList& t, QTreeWidgetItem* p, int i)
{
    UndoAction act;
    act.type = Drop;
    act.texts = t;
    act.parentPath = getItemPath(p);
    act.index = i;
    m_undoStack.append(act);
}

void DropAreaWidget::saveDeleteState(QTreeWidgetItem* item)
{
    UndoAction act;
    act.type = Delete;
    act.texts << item->text(1);
    act.parentPath = getItemPath(item->parent());
    act.index = item->parent() ? item->parent()->indexOfChild(item)
                              : m_tree->indexOfTopLevelItem(item);
    m_undoStack.append(act);
}

void DropAreaWidget::saveEditState(QTreeWidgetItem* item, const QString& oldValue, const QString& newValue)
{
    UndoAction act;
    act.type = EditValue;
    act.parentPath = getItemPath(item);
    act.oldValue = oldValue;
    act.newValue = newValue;
    m_undoStack.append(act);
}

void DropAreaWidget::clearAllData()
{
    if (QMessageBox::question(this, "确认清空", "确定要清空树节点和所有数据吗？") != QMessageBox::Yes)
        return;

    m_tree->clear();
    auto& root = DataManager::instance()->getRoot();
    root.data.clear();
    root.id.clear();      // 清空顶层 id ✅
    root.name.clear();    // 清空顶层 name ✅
    m_nodeNameLabel->setText("未选中节点");
    m_valueEdit->clear();
    m_undoStack.clear();
    refreshJsonPreview();

    QMessageBox::information(this, "成功", "已清空所有数据！");
}
