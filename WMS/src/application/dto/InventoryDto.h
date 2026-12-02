#pragma once
#include <QDateTime>
#include <QString>
// 流水类型
enum class MovementType { Inbound = 0,
    Outbound,
    Adjust,
    Reversal,
    Transfer };
// 库存余额列表项
struct InventoryBalanceListItemDto {
    quint32 productId;
    QString productCode;
    QString productName;
    quint32 warehouseId;
    QString warehouseCode;
    QString warehouseName;
    int currentInventory; // 当前的库存数量
    int safetyStock; // 安全库存量
    QDateTime updatedAt; // 最近更新时间
};
// 库存查询状态筛选
enum class InventoryStatusFilter { All, lowStockOnly };
// 库存余额查询筛选器
struct InventoryBalanceFilter {
    QString productKeyword;
    std::optional<quint32> warehouseId; // 仓库id
    InventoryStatusFilter status{InventoryStatusFilter::All};
};
// 库存流水列表项
struct InventoryMovementListItemDto {
    QString movementNo; // 流水号
    // 产品信息
    quint32 productId;
    QString productCode;
    QString productName;
    // 仓库信息
    quint32 warehouseId;
    QString warehouseCode;
    QString warehouseName;
    // 流水信息
    MovementType movementType_;
    int quantityDelta; // 变化量
    // 来源信息
    QString sourceType;
    quint32 sourceId;
    quint64 sourceLineId;
    // 其他信息
    quint32 operatorId;
    QString operatorName; // 操作人
    QString reason;
    QDateTime createdAt; // 创建时间
};
// 流水查询:productId+warehouseId
struct InventoryMovementQuery {
    quint32 productId;
    quint32 warehouseId;
};
