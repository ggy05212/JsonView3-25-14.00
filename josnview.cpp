#include "josnview.h"
#include "ui_josnview.h"
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QFileDialog>
#include <QRegularExpression>
#include <QSizeGrip>
#include<QDebug>
#include <QMenu>          // 新增
#include <QAction>        // 新增

#include <QIcon>
#include <QStyle>
#include <QApplication>

josnview::josnview(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::josnview),
    m_structureData(nullptr)
{
    ui->setupUi(this);
    initTreeWidget();
    initDropArea();
    initTreeCopy();
    initConnections();
    initJsonPreview();
}

josnview::~josnview()
{
    delete m_structureData;
    delete ui;
}

void josnview::parseNameIndex(const QString &fullName, QString &outName, int &outIndex)
{
    QRegularExpression re(R"((\w+)\[(\d+)\])");
    QRegularExpressionMatch match = re.match(fullName);
    if (match.hasMatch()) {
        outName = match.captured(1);
        outIndex = match.captured(2).toInt();
    } else {
        outName = fullName;
        outIndex = -1;
    }
}

JsonTreeNode* josnview::traverseTreeItem(QTreeWidgetItem* item)
{
    if (!item) return nullptr;

    JsonTreeNode* node = new JsonTreeNode();
    parseNameIndex(item->text(0), node->name, node->index);
    node->value = item->text(1);

    for (int i = 0; i < item->childCount(); ++i) {
        node->children.append(traverseTreeItem(item->child(i)));
    }
    return node;
}

JsonTreeNode* josnview::getTreeData()
{
    return traverseTreeItem(ui->treeCopy->invisibleRootItem());
}

// 删除选中节点（你原有函数）
void josnview::deleteSelectedItem()
{
    QTreeWidgetItem *item = ui->dropArea->currentItem();
    if (!item) return;
    delete item;
    syncDropToCopy();
}

void josnview::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Delete) deleteSelectedItem();
}

// 右键菜单槽函数（新增）
void josnview::onDropAreaContextMenu(const QPoint &pos)
{
    QTreeWidgetItem *item = ui->dropArea->itemAt(pos);
    if (!item) return;

    // 选中右键点击的项
    ui->dropArea->setCurrentItem(item);

    QMenu menu(this);
    QAction *delAction = menu.addAction("删除节点");

    connect(delAction, &QAction::triggered, this, &josnview::deleteSelectedItem);

    // 显示菜单
    menu.exec(ui->dropArea->viewport()->mapToGlobal(pos));
}

void josnview::copyTree(QTreeWidgetItem *src, QTreeWidgetItem *dst)
{
    for (int i = 0; i < src->childCount(); i++) {
        QTreeWidgetItem *c = src->child(i);
        QTreeWidgetItem *n = new QTreeWidgetItem;
        n->setText(0, c->text(0));
        n->setText(1, c->text(1));

        // ===================== 关键：父节点不可编辑，子节点可编辑 =====================
        if (c->childCount() > 0) {
            // 有子节点 = 父节点 → 不可编辑
            n->setFlags(n->flags() & ~Qt::ItemIsEditable);
        } else {
            // 无子节点 = 叶子节点 → 可编辑
            n->setFlags(n->flags() | Qt::ItemIsEditable);
        }

        dst->addChild(n);
        copyTree(c, n);
    }
}

void josnview::syncDropToCopy()
{
    ui->treeCopy->clear();
    copyTree(ui->dropArea->invisibleRootItem(), ui->treeCopy->invisibleRootItem());

    if (m_structureData) {
        delete m_structureData;
        m_structureData = nullptr;
    }
    m_structureData = getTreeData();
    printDropAreaTree();
    updateJsonPreview();


    refreshItemTextColor(ui->dropArea->invisibleRootItem());

}


void josnview::saveTreeEditToStruct()
{
    if (m_structureData) {
        delete m_structureData;
        m_structureData = nullptr;
    }
    m_structureData = getTreeData();
    updateJsonPreview();
}

QJsonObject josnview::parseBytNode(JsonTreeNode* bytRoot)
{
    QJsonObject obj;
    obj["code"] = ""; obj["min"] = ""; obj["max"] = ""; obj["unit"] = "";
    obj["Offset"] = ""; obj["factor"] = ""; obj["switch_result"] = ""; obj["result"] = "";

    for (auto c : bytRoot->children) {
        if (c->name == "code") obj["code"] = c->value;
        else if (c->name == "min") obj["min"] = c->value;
        else if (c->name == "max") obj["max"] = c->value;
        else if (c->name == "unit") obj["unit"] = c->value;
        else if (c->name == "Offset") obj["Offset"] = c->value;
        else if (c->name == "factor") obj["factor"] = c->value;
        else if (c->name == "switch_result") obj["switch_result"] = c->value;
        else if (c->name == "result") obj["result"] = c->value;
    }
    return obj;
}

QJsonObject josnview::parseMessageNode(JsonTreeNode* msgRoot)
{
    QJsonObject obj;
    obj["code"] = ""; obj["min"] = ""; obj["max"] = ""; obj["unit"] = "";
    obj["Offset"] = ""; obj["factor"] = ""; obj["switch_result"] = ""; obj["result"] = "";

    for (auto c : msgRoot->children) {
        if (c->name == "code") obj["code"] = c->value;
        else if (c->name == "min") obj["min"] = c->value;
        else if (c->name == "max") obj["max"] = c->value;
        else if (c->name == "unit") obj["unit"] = c->value;
        else if (c->name == "Offset") obj["Offset"] = c->value;
        else if (c->name == "factor") obj["factor"] = c->value;
        else if (c->name == "switch_result") obj["switch_result"] = c->value;
        else if (c->name == "result") obj["result"] = c->value;
    }
    return obj;
}

QJsonObject josnview::parseBitNode(JsonTreeNode* bitRoot)
{
    QJsonObject obj;
    obj["name"] = ""; obj["bit_start"] = 0; obj["bit_length"] = 0;
    QJsonArray msgArr;

    QList<JsonTreeNode*> msgNodes;
    for (auto c : bitRoot->children) if (c->name == "Message") msgNodes << c;
    for (auto n : msgNodes) msgArr.append(parseMessageNode(n));

    for (auto c : bitRoot->children) {
        if (c->name == "name") obj["name"] = c->value;
        else if (c->name == "bit_start") obj["bit_start"] = c->value.toInt();
        else if (c->name == "bit_length") obj["bit_length"] = c->value.toInt();
    }

    obj["Message"] = msgArr;
    return obj;
}

QJsonObject josnview::parseDataNode(JsonTreeNode* dataRoot)
{
    QJsonObject obj;
    obj["code"] = ""; obj["name"] = ""; obj["dataType"] = "";
    obj["start"] = 0; obj["length"] = 0; obj["switch_bytbit"] = 0;

    QList<JsonTreeNode*> bytNodes;
    for (auto c : dataRoot->children) if (c->name == "byt") bytNodes << c;
    QJsonArray bytArr;
    for (auto n : bytNodes) bytArr.append(parseBytNode(n));

    QList<JsonTreeNode*> bitNodes;
    for (auto c : dataRoot->children) if (c->name == "bit") bitNodes << c;
    QJsonArray bitArr;
    for (auto n : bitNodes) bitArr.append(parseBitNode(n));

    for (auto c : dataRoot->children) {
        if (c->name == "code") obj["code"] = c->value;
        else if (c->name == "name") obj["name"] = c->value;
        else if (c->name == "dataType") obj["dataType"] = c->value;
        else if (c->name == "start") obj["start"] = c->value.toInt();
        else if (c->name == "length") obj["length"] = c->value.toInt();
        else if (c->name == "switch_bytbit") obj["switch_bytbit"] = c->value.toInt();
    }

    obj["byt"] = bytArr;
    obj["bit"] = bitArr;
    return obj;
}

QJsonDocument josnview::buildCorrectJson()
{
    QJsonObject root;
    if (!m_structureData) return QJsonDocument(root);

    QString id, name;
    for (auto c : m_structureData->children) {
        if (c->name == "id") id = c->value;
        if (c->name == "name") name = c->value;
    }
    root["id"] = id;
    root["name"] = name;

    QList<JsonTreeNode*> dataNodes;
    for (auto c : m_structureData->children) {
        if (c->name == "data") dataNodes << c;
    }

    QJsonArray dataArr;
    for (auto n : dataNodes) dataArr.append(parseDataNode(n));

    root["data"] = dataArr;
    return QJsonDocument(root);
}

void josnview::saveToJsonFile()
{
    if (!m_structureData) return;
    QString path = QFileDialog::getSaveFileName(this, "保存JSON", "", "JSON (*.json)");
    if (path.isEmpty()) return;

    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(buildCorrectJson().toJson(QJsonDocument::Indented));
        f.close();
    }
}


void josnview::updateJsonPreview()
{
    if (!m_structureData) {
        ui->jsonPreviewEdit->setPlainText("{}");
        return;
    }

    QJsonDocument doc = buildCorrectJson();
    QString jsonStr = doc.toJson(QJsonDocument::Indented);

    ui->jsonPreviewEdit->setPlainText(jsonStr);
}


void josnview::initTreeWidget()
{
    ui->treeWidget->setColumnCount(1);
    ui->treeWidget->setHeaderLabels({"名称"});
    ui->treeWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    ui->treeWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->treeWidget->setDragEnabled(true);
    ui->treeWidget->setDragDropMode(QAbstractItemView::DragOnly);
    ui->treeWidget->setDefaultDropAction(Qt::CopyAction);
    ui->treeWidget->setAlternatingRowColors(true);
    ui->treeWidget->setAnimated(true);
    ui->treeWidget->setMouseTracking(true);

    ui->treeWidget->header()->setSectionResizeMode(QHeaderView::Stretch);

    // 完全兼容 Qt5 所有版本的样式表
    ui->treeWidget->setStyleSheet(
        "QTreeWidget {"
        "    background-color: #FFFFFF;"
        "    alternate-background-color: #F8F9FA;"
        "    border: 1px solid #E0E0E0;"
        "    font-size: 14px;"
        "}"

        "QTreeWidget::item {"
        "    height: 30px;"
        "    padding-left: 6px;"
        "    border-right: 1px solid #EAEAEA;"
        "}"

        "QTreeWidget::item:has-children {"
        "    background-color: #F0F5FF;"
        "    border: 1px solid #D0E0FF;"
        "    border-radius: 4px;"
        "    margin: 2px 4px;"
        "    font-weight: 550;"
        "    color: #2B579A;"
        "}"

        "QTreeWidget::item:has-children:hover {"
        "    background-color: #E0EDFF;"
        "}"

        "QTreeWidget::item:has-children:selected {"
        "    background-color: #3B7DFF;"
        "    color: #FFFFFF;"
        "}"

        "QTreeWidget::item:!has-children {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: #333333;"
        "}"

        "QTreeWidget::item:!has-children:hover {"
        "    background-color: #E8F2FF;"
        "}"

        "QTreeWidget::item:!has-children:selected {"
        "    background-color: #5A9BFF;"
        "    color: #FFFFFF;"
        "    border-radius: 3px;"
        "}"

        "QHeaderView::section {"
        "    background-color: #F5F7FA;"
        "    border: 1px solid #E0E0E0;"
        "    padding: 6px;"
        "    font-weight: bold;"
        "}"

        "QScrollBar:vertical {"
        "    width: 10px;"
        "    background-color: #F5F5F5;"
        "}"

        "QScrollBar::handle:vertical {"
        "    background-color: #C0C4CC;"
        "    border-radius: 5px;"
        "    min-height: 20px;"
        "}"
    );

    // 图标
    QIcon iconFolder = qApp->style()->standardIcon(QStyle::SP_DirIcon);
    QIcon iconItem  = qApp->style()->standardIcon(QStyle::SP_FileIcon);

    auto setParentCenter = [](QTreeWidgetItem *item) {
        item->setTextAlignment(0, Qt::AlignCenter);
    };

    // ===================== 节点结构=====================
    QTreeWidgetItem *basicInfo = new QTreeWidgetItem(ui->treeWidget, {"基础信息"});
    basicInfo->setIcon(0, iconFolder);
    setParentCenter(basicInfo);

    QTreeWidgetItem *id     = new QTreeWidgetItem(basicInfo, {"id"});
    id->setIcon(0, iconItem);

    QTreeWidgetItem *name   = new QTreeWidgetItem(basicInfo, {"name"});
    name->setIcon(0, iconItem);

    QTreeWidgetItem *data   = new QTreeWidgetItem(ui->treeWidget, {"data"});
    data->setIcon(0, iconFolder);
    setParentCenter(data);

    QTreeWidgetItem *byt = new QTreeWidgetItem(ui->treeWidget, {"byt"});
    byt->setIcon(0, iconFolder);
    setParentCenter(byt);

    QTreeWidgetItem *bit = new QTreeWidgetItem(ui->treeWidget, {"bit"});
    bit->setIcon(0, iconFolder);
    setParentCenter(bit);

    // data 子项
    QTreeWidgetItem *data_code = new QTreeWidgetItem(data, {"code"});
    data_code->setIcon(0, iconItem);

    QTreeWidgetItem *data_name = new QTreeWidgetItem(data, {"name"});
    data_name->setIcon(0, iconItem);

    QTreeWidgetItem *data_type = new QTreeWidgetItem(data, {"dataType"});
    data_type->setIcon(0, iconItem);

    QTreeWidgetItem *data_start = new QTreeWidgetItem(data, {"start"});
    data_start->setIcon(0, iconItem);

    QTreeWidgetItem *data_len = new QTreeWidgetItem(data, {"length"});
    data_len->setIcon(0, iconItem);

    QTreeWidgetItem *data_switch = new QTreeWidgetItem(data, {"switch_bytbit"});
    data_switch->setIcon(0, iconItem);

    // byt 子项
    QTreeWidgetItem *byt_code = new QTreeWidgetItem(byt, {"code"});
    byt_code->setIcon(0, iconItem);

    QTreeWidgetItem *byt_min = new QTreeWidgetItem(byt, {"min"});
    byt_min->setIcon(0, iconItem);

    QTreeWidgetItem *byt_max = new QTreeWidgetItem(byt, {"max"});
    byt_max->setIcon(0, iconItem);

    QTreeWidgetItem *byt_unit = new QTreeWidgetItem(byt, {"unit"});
    byt_unit->setIcon(0, iconItem);

    QTreeWidgetItem *byt_offset = new QTreeWidgetItem(byt, {"Offset"});
    byt_offset->setIcon(0, iconItem);

    QTreeWidgetItem *byt_factor = new QTreeWidgetItem(byt, {"factor"});
    byt_factor->setIcon(0, iconItem);

    QTreeWidgetItem *byt_switch = new QTreeWidgetItem(byt, {"switch_result"});
    byt_switch->setIcon(0, iconItem);

    QTreeWidgetItem *byt_result = new QTreeWidgetItem(byt, {"result"});
    byt_result->setIcon(0, iconItem);

    // bit 子项
    QTreeWidgetItem *bit_name = new QTreeWidgetItem(bit, {"name"});
    bit_name->setIcon(0, iconItem);

    QTreeWidgetItem *bit_start = new QTreeWidgetItem(bit, {"bit_start"});
    bit_start->setIcon(0, iconItem);

    QTreeWidgetItem *bit_len = new QTreeWidgetItem(bit, {"bit_length"});
    bit_len->setIcon(0, iconItem);

    // Message
    QTreeWidgetItem *msg = new QTreeWidgetItem(bit, {"Message"});
    msg->setIcon(0, iconFolder);

    QTreeWidgetItem *msg_code = new QTreeWidgetItem(msg, {"code"});
    msg_code->setIcon(0, iconItem);

    QTreeWidgetItem *msg_min = new QTreeWidgetItem(msg, {"min"});
    msg_min->setIcon(0, iconItem);

    QTreeWidgetItem *msg_max = new QTreeWidgetItem(msg, {"max"});
    msg_max->setIcon(0, iconItem);

    QTreeWidgetItem *msg_unit = new QTreeWidgetItem(msg, {"unit"});
    msg_unit->setIcon(0, iconItem);

    QTreeWidgetItem *msg_offset = new QTreeWidgetItem(msg, {"Offset"});
    msg_offset->setIcon(0, iconItem);

    QTreeWidgetItem *msg_factor = new QTreeWidgetItem(msg, {"factor"});
    msg_factor->setIcon(0, iconItem);

    QTreeWidgetItem *msg_switch = new QTreeWidgetItem(msg, {"switch_result"});
    msg_switch->setIcon(0, iconItem);

    QTreeWidgetItem *msg_result = new QTreeWidgetItem(msg, {"result"});
    msg_result->setIcon(0, iconItem);

    ui->treeWidget->expandAll();
}

void josnview::initDropArea()
{
    ui->dropArea->setAcceptDrops(false);
    ui->dropArea->setColumnCount(2);
    ui->dropArea->setHeaderLabels({ "名称", "数据" });
    ui->dropArea->setAcceptDrops(true);
    ui->dropArea->setAlternatingRowColors(true);
    ui->dropArea->setAnimated(true);
    ui->dropArea->setMouseTracking(true);
    ui->dropArea->header()->setSectionResizeMode(QHeaderView::Stretch);


    // 开启右键菜单
    ui->dropArea->setContextMenuPolicy(Qt::CustomContextMenu);

    // ===================== 与左侧 treeWidget 完全统一的高级样式 =====================
    ui->dropArea->setStyleSheet(R"(
        QTreeWidget {
            background-color: #FFFFFF;
            alternate-background-color: #F8F9FA;
            border: 1px solid #E0E0E0;
            font-size: 14px;
        }

        QTreeWidget::item {
            height: 30px;
            padding-left: 6px;
            border-right: 1px solid #EAEAEA;
        }

        QTreeWidget::item:hover {
            background-color: #E8F2FF;
            border-radius: 3px;
        }

        QTreeWidget::item:selected {
            background-color: #5A9BFF;
            color: #FFFFFF;
            border-radius: 3px;
        }

        QHeaderView::section {
            background-color: #F5F7FA;
            border: 1px solid #E0E0E0;
            padding: 6px;
            font-weight: bold;
            font-size: 14px;
        }

        QScrollBar:vertical {
            width: 10px;
            background-color: #F5F5F5;
        }

        QScrollBar::handle:vertical {
            background-color: #C0C4CC;
            border-radius: 5px;
            min-height: 20px;
        }
    )");
}

// 初始化复制同步树
void josnview::initTreeCopy()
{
    ui->treeCopy->setColumnCount(2);
    ui->treeCopy->setHeaderLabels({"名称", "值"});
    ui->treeCopy->setAlternatingRowColors(true);
    ui->treeCopy->header()->setSectionResizeMode(QHeaderView::Stretch);
//    ui->treeCopy->setEditTriggers(QTreeWidget::DoubleClicked | QTreeWidget::EditKeyPressed);
    ui->treeCopy->setStyleSheet(R"(
        QTreeWidget::item { border-right: 1px solid #d0d0d0; }
        QHeaderView::section { border: 1px solid #d0d0d0; }
        QTreeWidget::item:selected { color: white; background: #3B566A; }
    )");
}

// 初始化信号槽（已绑定右键菜单）
void josnview::initConnections()
{
    connect(ui->dropArea, &QTreeWidget::itemChanged, this, &josnview::syncDropToCopy);
    connect(ui->treeCopy, &QTreeWidget::itemChanged, this, &josnview::saveTreeEditToStruct);
    connect(ui->pushButton, &QPushButton::clicked, this, &josnview::saveToJsonFile);
    connect(ui->dropArea, &DropTreeWidget::itemDropped, this, &josnview::syncDropToCopy);

    // 绑定右键菜单信号（新增）
    connect(ui->dropArea, &QTreeWidget::customContextMenuRequested,
            this, &josnview::onDropAreaContextMenu);
    connect(ui->treeCopy, &QTreeWidget::itemChanged, this, &josnview::onTreeCopyItemChanged);
    connect(ui->dropArea, &QTreeWidget::itemSelectionChanged,
            this, &josnview::syncSelectionToCopy);

    connect(ui->dropArea, &QTreeWidget::itemChanged, this, &josnview::onDropAreaItemChanged);


}

// 初始化JSON预览框
void josnview::initJsonPreview()
{
    ui->jsonPreviewEdit->setReadOnly(true);
    ui->jsonPreviewEdit->setStyleSheet("background-color:#f5f5f5; font-family:Consolas; font-size:12px;");
    updateJsonPreview();
}

// 递归打印
void josnview::printTreeItem(QTreeWidgetItem *item, const QString &prefix, bool isLastChild)
{
    if (!item) return;

    QString branch = isLastChild ? "└── " : "├── ";
    QString name = item->text(0);
    QString value = item->text(1);

    qDebug() << prefix + branch + QString("[%1]  =  %2").arg(name).arg(value);

    int childCount = item->childCount();
    for (int i = 0; i < childCount; ++i) {
        bool last = (i == childCount - 1);
        QString newPrefix = prefix + (isLastChild ? "    " : "│   ");
        printTreeItem(item->child(i), newPrefix, last);
    }
}

// 打印拖放区域
void josnview::printDropAreaTree()
{
    qDebug() << "\n==================== 打印 DropArea 树形结构 ====================";
    QTreeWidgetItem *root = ui->dropArea->invisibleRootItem();
    int childCount = root->childCount();
    for (int i = 0; i < childCount; ++i) {
        printTreeItem(root->child(i), "", (i == childCount - 1));
    }
    qDebug() << "=================================================================\n";
}

// 打印复制树
void josnview::printTreeCopyTree()
{
    qDebug() << "\n==================== 打印 TreeCopy 树形结构 =====================";
    QTreeWidgetItem *root = ui->treeCopy->invisibleRootItem();
    int childCount = root->childCount();
    for (int i = 0; i < childCount; ++i) {
        printTreeItem(root->child(i), "", (i == childCount - 1));
    }
    qDebug() << "=================================================================\n";
}




// ========================= 修复：treeCopy 编辑后同步到 dropArea（支持多 data 不覆盖） =========================
void josnview::onTreeCopyItemChanged(QTreeWidgetItem *item, int column)
{
    if (!item || column != 1) return; // 只同步“值”列

    // 生成当前节点的【完整路径】，用来唯一识别节点
    QStringList fullPath;
    QTreeWidgetItem *iter = item;
    while (iter) {
        fullPath.prepend(iter->text(0));
        iter = iter->parent();
    }

    QString newValue = item->text(1);

    // 递归：按【完整路径】精准匹配，不按名称匹配
    std::function<QTreeWidgetItem*(QTreeWidgetItem*, QStringList)> findItemByPath;
    findItemByPath = [&](QTreeWidgetItem *root, QStringList path) -> QTreeWidgetItem* {
        if (!root || path.isEmpty()) return nullptr;



        QString current = path.takeFirst();
        if (root->text(0) != current) return nullptr;

        if (path.isEmpty()) return root; // 路径走完，找到目标

        for (int i = 0; i < root->childCount(); ++i) {
            auto res = findItemByPath(root->child(i), path);
            if (res) return res;
        }
        return nullptr;
    };

    // 用完整路径查找，精准定位
    QTreeWidgetItem *dropItem = findItemByPath(ui->dropArea->invisibleRootItem(), fullPath);
    if (dropItem) {
        dropItem->setText(1, newValue);
    }
}

void josnview::syncSelectionToCopy()
{

    // 1. 先隐藏 treeCopy 所有节点
    std::function<void(QTreeWidgetItem*)> hideAll;
    hideAll = [&](QTreeWidgetItem* item) {
        if (!item) return;
        item->setHidden(true);
        for (int i = 0; i < item->childCount(); ++i) {
            hideAll(item->child(i));
        }
    };
    hideAll(ui->treeCopy->invisibleRootItem());

    // 2. 获取选中节点
    QList<QTreeWidgetItem*> selectedItems = ui->dropArea->selectedItems();
    if (selectedItems.isEmpty())
        return;

    QTreeWidgetItem* targetDropItem = selectedItems.first();

    // 3. 收集需要显示的节点路径（名称）
    QSet<QString> pathSet;
    QTreeWidgetItem* iter = targetDropItem;
    while (iter) {
        pathSet.insert(iter->text(0));
        iter = iter->parent();
    }

    // 4. 只显示路径上的节点
    std::function<bool(QTreeWidgetItem*)> showPath;
    showPath = [&](QTreeWidgetItem* item) -> bool {
        if (!item) return false;

        bool inPath = pathSet.contains(item->text(0));
        bool hasChildInPath = false;

        for (int i = 0; i < item->childCount(); ++i) {
            if (showPath(item->child(i))) {
                hasChildInPath = true;
            }
        }

        if (inPath || hasChildInPath) {
            item->setHidden(false);
        }
        return inPath || hasChildInPath;
    };
    showPath(ui->treeCopy->invisibleRootItem());
    // 5. 展开可见路径
    std::function<void(QTreeWidgetItem*)> expandPath;
    expandPath = [&](QTreeWidgetItem* item) {
        if (!item || item->isHidden()) return;
        item->setExpanded(true);
        for (int i = 0; i < item->childCount(); ++i) {
            expandPath(item->child(i));
        }
    };
    expandPath(ui->treeCopy->invisibleRootItem());

}


// 新加：遍历所有节点，数据为空则名称变红
void josnview::refreshItemTextColor(QTreeWidgetItem *item)
{
    if (!item) return;

    // 数据为空 → 名称红色
    if (item->text(1).isEmpty()) {
        item->setForeground(0, QColor(Qt::red));
    }
    // 数据不为空 → 名称黑色
    else {
        item->setForeground(0, QColor(Qt::black));
    }

    // 递归子节点
    for (int i = 0; i < item->childCount(); ++i) {
        refreshItemTextColor(item->child(i));
    }
}



// 编辑数据后自动切换颜色
void josnview::onDropAreaItemChanged(QTreeWidgetItem *item, int column)
{
    if (!item || column != 1) return; // 只处理数据列编辑

    if (item->text(1).isEmpty()) {
        item->setForeground(0, QColor(Qt::red));    // 空 → 红
    } else {
        item->setForeground(0, QColor(Qt::black));  // 非空 → 黑
    }
}


