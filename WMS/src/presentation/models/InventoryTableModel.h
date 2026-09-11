// 库存表格模型 InventoryTableModel
// 用于展示库存余额列表
#pragma once
#include "InventoryDto.h"
#include "ProductDto.h"
#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <QVector>

class InventoryTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    // 列枚举
    enum class Column {
        ProductCodeColumn, // 物品编码
        ProductNameColumn, // 物品名称
        WarehouseCodeColumn, // 仓库编码
        WarehouseNameColumn, // 仓库名称
        CurrentInventoryColumn, // 当前库存
        UpdatedAtColumn, // 更新时间
        CountColumn, // 当前列数
    };

    explicit InventoryTableModel(QObject* parent = nullptr);
    ~InventoryTableModel() = default;

    // 重写rowCount, columnCount, data, headerData
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    void clear(); // 清空当前页的库存余额信息
    void setPage(const PageResult<InventoryBalanceListItemDto>& page); // 设置该页展示的库存余额
    InventoryBalanceListItemDto itemAt(int row) const; // 获取指定行的库存余额信息
    quint32 productIdAt(int row) const; // 获取对应行的产品ID
    quint32 warehouseIdAt(int row) const; // 获取对应行的仓库ID
    int total() const noexcept;
    int page() const noexcept;
    int pageSize() const noexcept;
    int totalPages() const noexcept;

private:
    PageResult<InventoryBalanceListItemDto> page_; // 当前页,存储库存余额分页信息
};