// 出库订单页
#pragma once
#include "OutboundDto.h"
#include "PageDto.h"
#include "PagedWindowCache.h"
#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QVariant>
#include <QWidget>
class OutboundTableModel : public QAbstractTableModel {
  Q_OBJECT
public:
  enum class Column {
    OrderNoColumn,       // 订单号
    RecipientColumn,     // 接收人
    StatusColumn,        // 状态
    OperatorNameColumn,  // 操作人名
    WarehouseNameColumn, // 仓库名
    LineCountColumn,     // 订单明细数
    TotalQuantityColumn, // 总数量
    CreateAtColumn,      // 创建时间
    UpdateAtColumn,      // 更新时间
    ConfirmAtColumn,     // 确认时间
    CountColumn,         // 当前列数
  };
  explicit OutboundTableModel(QObject *parent = nullptr);
  ~OutboundTableModel() = default;
  // 返回行数
  int rowCount(const QModelIndex &parent = QModelIndex()) const override;
  // 返回列数
  int columnCount(const QModelIndex &parent = QModelIndex()) const override;
  // 获取数据
  QVariant data(const QModelIndex &index,
                int role = Qt::DisplayRole) const override;
  // 获取表头数据
  QVariant headerData(int section, Qt::Orientation orientation,
                      int role = Qt::DisplayRole) const override;
  void clear(); // 清空当前页的出库订单信息
  void setPage(const PageResult<OutboundOrderListItemDto>
                   &page); // 设置该页展示的出库订单
  void setWindow(const PageResult<OutboundOrderListItemDto> &windowPage,
                 int targetPage, int displayPageSize = PAGESIZE);
  bool switchToPage(int targetPage);
  void invalidateCache() noexcept;
  OutboundOrderListItemDto itemAt(int row) const; // 获取指定行的出库订单信息
  quint32 orderIdAt(int row) const;    // 获取对应行的出库订单ID
  quint32 operatorIdAt(int row) const; // 获取对应行的出库订单操作人ID
  quint32 warehouseIdAt(int row) const; // 获取对应行的出库订单仓库ID
  int total() const noexcept;           // 总记录数
  int page() const noexcept;            // 当前页码
  int pageSize() const noexcept;
  int totalPages() const noexcept; // 总页数

private:
  PagedWindowCache<OutboundOrderListItemDto> cache_; // 分页滑动窗口缓存
};
