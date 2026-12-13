#include "InboundTableModel.h"

InboundTableModel::InboundTableModel(QObject *parent)
    : QAbstractTableModel(parent) {}

// 返回行数
int InboundTableModel::rowCount(const QModelIndex &parent) const {
  if (parent.isValid())
    return 0;
  return cache_.currentRowCount();
}

// 返回列数
int InboundTableModel::columnCount(const QModelIndex &parent) const {
  if (parent.isValid())
    return 0;
  return static_cast<int>(Column::CountColumn);
}

// 返回索引的数据
QVariant InboundTableModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid())
    return {};
  const InboundOrderListItemDto *orderPtr = cache_.itemPtrAt(index.row());
  if (!orderPtr)
    return {};
  const InboundOrderListItemDto &order = *orderPtr;
  if (role == Qt::DisplayRole || role == Qt::EditRole) {
    switch (static_cast<Column>(index.column())) {
    case Column::OrderNoColumn:
      return order.orderNo;
    case Column::SupplierColumn:
      return order.supplier;
    case Column::StatusColumn:
      switch (order.status) {
      case InboundOrderStatus::Draft:
        return QStringLiteral("待处理");
      case InboundOrderStatus::Confirmed:
        return QStringLiteral("已确认");
      case InboundOrderStatus::Cancelled:
        return QStringLiteral("已取消");
      default:
        return {};
      }
    case Column::OperatorNameColumn:
      return order.operatorName;
    case Column::WarehouseNameColumn:
      return order.warehouseName;
    case Column::LineCountColumn:
      return order.lineCount;
    case Column::TotalQuantityColumn:
      return order.totalQuantity;
    case Column::CreateAtColumn:
      return order.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    case Column::UpdateAtColumn:
      return order.updatedAt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    case Column::ConfirmAtColumn:
      if (order.confirmedAt.has_value() &&
          order.status == InboundOrderStatus::Confirmed)
        return order.confirmedAt.value().toString(
            QStringLiteral("yyyy-MM-dd HH:mm:ss"));
      else
        return {};
    default:
      return {};
    }
  }
  return {};
}
// 设置展示的入库订单信息
void InboundTableModel::setPage(
    const PageResult<InboundOrderListItemDto> &page) {
  beginResetModel();
  cache_.setSinglePage(page);
  endResetModel();
}
void InboundTableModel::setWindow(
    const PageResult<InboundOrderListItemDto> &windowPage, int targetPage,
    int displayPageSize) {
  beginResetModel();
  cache_.setWindow(windowPage, targetPage, displayPageSize);
  endResetModel();
}
bool InboundTableModel::switchToPage(int targetPage) {
  if (!cache_.canSwitchTo(targetPage))
    return false;
  beginResetModel();
  cache_.switchToPage(targetPage);
  endResetModel();
  return true;
}
void InboundTableModel::invalidateCache() noexcept { cache_.invalidate(); }
// 返回表头数据
QVariant InboundTableModel::headerData(int section, Qt::Orientation orientation,
                                       int role) const {
  if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
    switch (static_cast<Column>(section)) {
    case Column::OrderNoColumn:
      return QStringLiteral("入库订单编号");
    case Column::SupplierColumn:
      return QStringLiteral("供应商");
    case Column::StatusColumn:
      return QStringLiteral("状态");
    case Column::OperatorNameColumn:
      return QStringLiteral("操作人");
    case Column::WarehouseNameColumn:
      return QStringLiteral("仓库");
    case Column::LineCountColumn:
      return QStringLiteral("订单明细数");
    case Column::TotalQuantityColumn:
      return QStringLiteral("总数量");
    case Column::CreateAtColumn:
      return QStringLiteral("创建时间");
    case Column::UpdateAtColumn:
      return QStringLiteral("更新时间");
    case Column::ConfirmAtColumn:
      return QStringLiteral("确认时间");
    default:
      return {};
    }
  }
  return {};
}
// 清除数据
void InboundTableModel::clear() {
  beginResetModel();
  cache_.clear();
  endResetModel();
}
// 获取指定行的入库订单
InboundOrderListItemDto InboundTableModel::itemAt(int row) const {
  return cache_.itemAt(row);
}
// 获取对应行的入库订单ID
quint32 InboundTableModel::orderIdAt(int row) const {
  if (const InboundOrderListItemDto *order = cache_.itemPtrAt(row))
    return order->id;
  return 0;
}
// 获取总数
int InboundTableModel::total() const noexcept { return cache_.total(); }
// 获取对应行的入库订单操作人ID
quint32 InboundTableModel::operatorIdAt(int row) const {
  if (const InboundOrderListItemDto *order = cache_.itemPtrAt(row))
    return order->operatorId;
  return 0;
}
// 获取对应行的入库订单仓库ID
quint32 InboundTableModel::warehouseIdAt(int row) const {
  if (const InboundOrderListItemDto *order = cache_.itemPtrAt(row))
    return order->warehouseId;
  return 0;
}
// 获取当前页码
int InboundTableModel::page() const noexcept { return cache_.page(); }
// 获取每页的大小
int InboundTableModel::pageSize() const noexcept { return cache_.pageSize(); }
// 获取总页数
int InboundTableModel::totalPages() const noexcept {
  return cache_.totalPages();
}
