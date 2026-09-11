#include "InventoryMovementDetailDialog.h"
#include <QAbstractItemView>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

InventoryMovementDetailDialog::InventoryMovementDetailDialog(QWidget* parent)
    : QDialog(parent)
{
    this->setObjectName(QStringLiteral("InventoryMovementDetailDialog"));
    this->setAttribute(Qt::WA_DeleteOnClose);

    mainLayout = new QVBoxLayout(this);
    formLayout = new QFormLayout();

    // 产品信息
    productCodeLabel = new QLabel(this);
    productCodeLabel->setObjectName(QStringLiteral("InventoryMovementDetailDialog_productCodeLabel"));
    productNameLabel = new QLabel(this);
    productNameLabel->setObjectName(QStringLiteral("InventoryMovementDetailDialog_productNameLabel"));
    formLayout->addRow(QStringLiteral("物品编码"), productCodeLabel);
    formLayout->addRow(QStringLiteral("物品名称"), productNameLabel);

    // 仓库信息
    warehouseCodeLabel = new QLabel(this);
    warehouseCodeLabel->setObjectName(QStringLiteral("InventoryMovementDetailDialog_warehouseCodeLabel"));
    warehouseNameLabel = new QLabel(this);
    warehouseNameLabel->setObjectName(QStringLiteral("InventoryMovementDetailDialog_warehouseNameLabel"));
    formLayout->addRow(QStringLiteral("仓库编码"), warehouseCodeLabel);
    formLayout->addRow(QStringLiteral("仓库名称"), warehouseNameLabel);

    // 流水表格: 流水号 | 流水类型 | 变化量 | 来源类型 | 来源单号 | 操作人 | 原因 | 创建时间
    movementsTable = new QTableWidget(this);
    movementsTable->setObjectName(QStringLiteral("InventoryMovementDetailDialog_movementsTable"));
    movementsTable->setColumnCount(8);
    movementsTable->setHorizontalHeaderLabels({
        QStringLiteral("流水号"),
        QStringLiteral("流水类型"),
        QStringLiteral("变化量"),
        QStringLiteral("来源类型"),
        QStringLiteral("来源单号"),
        QStringLiteral("操作人"),
        QStringLiteral("原因"),
        QStringLiteral("创建时间"),
    });
    movementsTable->setSelectionMode(QAbstractItemView::NoSelection);
    movementsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    movementsTable->horizontalHeader()->setStretchLastSection(true);
    movementsTable->setAlternatingRowColors(true);

    // 关闭按钮
    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttonBox->setObjectName(QStringLiteral("InventoryMovementDetailDialog_buttonBox"));
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    // 添加到布局
    mainLayout->addLayout(formLayout);
    mainLayout->addWidget(movementsTable);
    mainLayout->addWidget(buttonBox);
    setLayout(mainLayout);
}

// 使用查询参数和分页数据构造
InventoryMovementDetailDialog::InventoryMovementDetailDialog(
    const InventoryMovementQuery& query,
    const PageResult<InventoryMovementListItemDto>& page,
    QWidget* parent)
    : InventoryMovementDetailDialog(parent)
{
    setMovements(query, page);
}

// 映射流水类型为字符串
QString InventoryMovementDetailDialog::mapMovementTypeToString(MovementType type)
{
    switch (type) {
    case MovementType::Inbound:
        return QStringLiteral("入库");
    case MovementType::Outbound:
        return QStringLiteral("出库");
    case MovementType::Adjust:
        return QStringLiteral("调整");
    case MovementType::Reversal:
        return QStringLiteral("冲销");
    case MovementType::Transfer:
        return QStringLiteral("调拨");
    default:
        return QStringLiteral("未知");
    }
}

// 设置流水数据(从service的listMovements回调中传入)
void InventoryMovementDetailDialog::setMovements(
    const InventoryMovementQuery& query,
    const PageResult<InventoryMovementListItemDto>& page)
{
    query_ = query;
    page_ = page;
    updateUI();
    // 设置窗口标题
    setWindowTitle(QStringLiteral("库存流水详情(产品%1-仓库%2)")
                       .arg(query_.productId)
                       .arg(query_.warehouseId));
}

// 更新UI
void InventoryMovementDetailDialog::updateUI()
{
    // 从 page_.items 中取第一条记录获取产品/仓库显示名称
    if (!page_.items.isEmpty()) {
        const auto& first = page_.items.constFirst();

        if (productCodeLabel) {
            productCodeLabel->setText(first.productCode);
            productCodeLabel->setProperty("productId", first.productId);
        }
        if (productNameLabel) {
            productNameLabel->setText(first.productName);
        }
        if (warehouseCodeLabel) {
            warehouseCodeLabel->setText(first.warehouseCode);
            warehouseCodeLabel->setProperty("warehouseId", first.warehouseId);
        }
        if (warehouseNameLabel) {
            warehouseNameLabel->setText(first.warehouseName);
        }
    } else {
        // 无流水记录时,使用查询参数中的ID回显
        if (productCodeLabel)
            productCodeLabel->setText(QString::number(query_.productId));
        if (warehouseCodeLabel)
            warehouseCodeLabel->setText(QString::number(query_.warehouseId));
    }

    // 流水表格
    if (movementsTable) {
        movementsTable->setRowCount(page_.items.size());
        for (int i = 0; i < page_.items.size(); ++i) {
            const auto& m = page_.items[i];
            // 流水号
            auto* movementNoItem = new QTableWidgetItem(m.movementNo);
            movementNoItem->setData(Qt::UserRole, m.movementNo);
            movementsTable->setItem(i, 0, movementNoItem);
            // 流水类型
            movementsTable->setItem(i, 1, new QTableWidgetItem(mapMovementTypeToString(m.movementType_)));
            // 变化量
            movementsTable->setItem(i, 2, new QTableWidgetItem(QString::number(m.quantityDelta)));
            // 来源类型
            movementsTable->setItem(i, 3, new QTableWidgetItem(m.sourceType));
            // 来源单号
            auto* sourceIdItem = new QTableWidgetItem(QString::number(m.sourceId));
            sourceIdItem->setData(Qt::UserRole, m.sourceId);
            movementsTable->setItem(i, 4, sourceIdItem);
            // 操作人
            movementsTable->setItem(i, 5, new QTableWidgetItem(m.operatorName));
            // 原因
            movementsTable->setItem(i, 6, new QTableWidgetItem(m.reason));
            // 创建时间
            movementsTable->setItem(i, 7, new QTableWidgetItem(m.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));
        }
        movementsTable->resizeColumnsToContents();
    }
}