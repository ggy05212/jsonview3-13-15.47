#include "dragdroptreewidget.h"
#include "datamanager.h"
#include <QMimeData>
#include <QDrag>
#include <QDataStream>
#include <QAbstractItemView>
#include <QFont>
#include <QPalette>
#include <QHeaderView>

static void writePathRecursive(QDataStream& ds, QTreeWidgetItem* item) {
    if (!item) return;

    QString path;
    for (auto p = item; p; p = p->parent()) {
        path.prepend(p->text(0) + "/");
    }

    if (path.endsWith("/"))
        path.chop(1);

    ds << path << item->childCount();

    for (int i = 0; i < item->childCount(); ++i) {
        writePathRecursive(ds, item->child(i));
    }
}

dragdroptreewidget::dragdroptreewidget(QWidget* parent)
    : QTreeWidget(parent)
{
    // ====================== 拖拽功能 ======================
    setDragEnabled(true);
    setDropIndicatorShown(true);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setDragDropMode(QAbstractItemView::DragOnly);

    // ====================== 界面美化 ======================
    QFont font = this->font();
    font.setPointSize(10);
    setFont(font);

    setAnimated(true);
    setIndentation(18);
    setAlternatingRowColors(true);
    setRootIsDecorated(true);

    // 选中高亮颜色
    QPalette pal = palette();
    pal.setColor(QPalette::Highlight, QColor(33, 150, 243));
    pal.setColor(QPalette::HighlightedText, Qt::white);
    setPalette(pal);

    // 表头
    setHeaderLabel(" 可拖动字段节点");
    header()->setStyleSheet("QHeaderView::section { background-color: #f3f4f6; }");

    initTestData();
    expandAll();
}

void dragdroptreewidget::initTestData() {
    setColumnCount(1);

    QTreeWidgetItem *id     = new QTreeWidgetItem(this, {"id"});
    QTreeWidgetItem *name   = new QTreeWidgetItem(this, {"name"});
    QTreeWidgetItem *data   = new QTreeWidgetItem(this, {"data"});

    new QTreeWidgetItem(data, {"code"});
    new QTreeWidgetItem(data, {"name"});
    new QTreeWidgetItem(data, {"dataType"});
    new QTreeWidgetItem(data, {"start"});
    new QTreeWidgetItem(data, {"length"});
    new QTreeWidgetItem(data, {"switch_bytbit"});

    QTreeWidgetItem *byt = new QTreeWidgetItem(data, {"byt"});
    new QTreeWidgetItem(byt, {"code"});
    new QTreeWidgetItem(byt, {"min"});
    new QTreeWidgetItem(byt, {"max"});
    new QTreeWidgetItem(byt, {"unit"});
    new QTreeWidgetItem(byt, {"Offset"});
    new QTreeWidgetItem(byt, {"factor"});
    new QTreeWidgetItem(byt, {"switch_result"});
    new QTreeWidgetItem(byt, {"result"});

    QTreeWidgetItem *bit = new QTreeWidgetItem(data, {"bit"});
    new QTreeWidgetItem(bit, {"name"});
    new QTreeWidgetItem(bit, {"bit_start"});
    new QTreeWidgetItem(bit, {"bit_length"});

    QTreeWidgetItem *msg = new QTreeWidgetItem(bit, {"Message"});
    new QTreeWidgetItem(msg, {"code"});
    new QTreeWidgetItem(msg, {"min"});
    new QTreeWidgetItem(msg, {"max"});
    new QTreeWidgetItem(msg, {"unit"});
    new QTreeWidgetItem(msg, {"Offset"});
    new QTreeWidgetItem(msg, {"factor"});
    new QTreeWidgetItem(msg, {"switch_result"});
    new QTreeWidgetItem(msg, {"result"});
}

void dragdroptreewidget::startDrag(Qt::DropActions) {
    QList<QTreeWidgetItem*> items = selectedItems();
    if (items.isEmpty()) return;

    QByteArray ba;
    QDataStream ds(&ba, QIODevice::WriteOnly);

    ds << static_cast<quint8>(1) << items.size();

    for (auto* item : items) {
        writePathRecursive(ds, item);
    }

    QMimeData* mime = new QMimeData;
    mime->setData("application/x-treewidget-items", ba);

    QDrag drag(this);
    drag.setMimeData(mime);
    drag.exec(Qt::CopyAction);
}

void dragdroptreewidget::dragMoveEvent(QDragMoveEvent* e) {
    e->accept();
}

void dragdroptreewidget::dropEvent(QDropEvent* e) {
    e->ignore();
}
