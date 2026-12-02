#include "InventoryTableModel.h"
#include <QPainter>
#include <QPixmap>
InventoryTableModel::InventoryTableModel(QObject* parent)
    : QAbstractTableModel(parent)
    , lowStockIcon(QIcon(createDotPixmap(16, Qt::red)))
    , normalBalanceIcon(QIcon(createDotPixmap(16, Qt::green)))
{
}
// 创建图标
QPixmap InventoryTableModel::createDotPixmap(int size, const QColor& color)
{
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QBrush(color));
    int margin = size / 5;
    painter.drawEllipse(margin, margin, size - 2 * margin, size - 2 * margin);
    return pix;
}
// 返回行数
int InventoryTableModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;
    return page_.items.size();
}

// 返回列数
int InventoryTableModel::columnCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;
    return static_cast<int>(Column::CountColumn);
}

// 返回索引的数据
QVariant InventoryTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid())
        return {};
    if (index.row() < 0 || index.row() >= page_.items.size())
        return {};
    const InventoryBalanceListItemDto& item = page_.items[index.row()];
    if (index.column() == 0) {
        bool isLow = item.safetyStock >= item.currentInventory;
        if (role == Qt::DecorationRole) {
            return isLow ? lowStockIcon : normalBalanceIcon;
        }
        if (role == Qt::DisplayRole) {
            return {};
        }
        if (role == Qt::ToolTipRole) {
            return isLow ? QStringLiteral("低库存!") : QStringLiteral("库存正常");
        }
    }
    if (role == Qt::DisplayRole || role == Qt::EditRole) {
        switch (static_cast<Column>(index.column())) {
        case Column::ProductCodeColumn:
            return item.productCode;
        case Column::ProductNameColumn:
            return item.productName;
        case Column::SafetyStockColumn:
            return item.safetyStock;
        case Column::WarehouseCodeColumn:
            return item.warehouseCode;
        case Column::WarehouseNameColumn:
            return item.warehouseName;
        case Column::CurrentInventoryColumn:
            return item.currentInventory;
        case Column::UpdatedAtColumn:
            return item.updatedAt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
        default:
            return {};
        }
    }
    return {};
}

// 设置列表头
QVariant InventoryTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        switch (static_cast<Column>(section)) {
        case Column::StatusColumn:
            return QStringLiteral("状态");
        case Column::ProductCodeColumn:
            return QStringLiteral("物品编码");
        case Column::ProductNameColumn:
            return QStringLiteral("物品名称");
        case Column::WarehouseCodeColumn:
            return QStringLiteral("仓库编码");
        case Column::WarehouseNameColumn:
            return QStringLiteral("仓库名称");
        case Column::CurrentInventoryColumn:
            return QStringLiteral("当前库存");
        case Column::SafetyStockColumn:
            return QStringLiteral("安全库存");
        case Column::UpdatedAtColumn:
            return QStringLiteral("更新时间");
        default:
            return {};
        }
    }
    return {};
}

// 清除数据
void InventoryTableModel::clear()
{
    beginResetModel();
    this->page_ = {};
    endResetModel();
}

// 设置该页展示的库存余额
void InventoryTableModel::setPage(const PageResult<InventoryBalanceListItemDto>& page)
{
    beginResetModel();
    this->page_ = page;
    endResetModel();
}

// 获取指定行的库存余额信息
InventoryBalanceListItemDto InventoryTableModel::itemAt(int row) const
{
    if (row >= 0 && row < page_.items.size()) {
        return page_.items[row];
    }
    return {};
}

// 获取对应行的产品ID
quint32 InventoryTableModel::productIdAt(int row) const
{
    if (row >= 0 && row < page_.items.size()) {
        return page_.items[row].productId;
    }
    return 0;
}

// 获取对应行的仓库ID
quint32 InventoryTableModel::warehouseIdAt(int row) const
{
    if (row >= 0 && row < page_.items.size()) {
        return page_.items[row].warehouseId;
    }
    return 0;
}

// 获取总数
int InventoryTableModel::total() const noexcept
{
    return page_.total;
}

// 获取当前页码
int InventoryTableModel::page() const noexcept
{
    return page_.page;
}

// 获取每页大小
int InventoryTableModel::pageSize() const noexcept
{
    return page_.pageSize;
}

// 获取总页数
int InventoryTableModel::totalPages() const noexcept
{
    return page_.totalPages();
}
