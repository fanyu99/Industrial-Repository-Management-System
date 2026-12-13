#pragma once
#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QVariant>
#include <QWidget>
#include "AuditLogDto.h"
#include "PageDto.h"
#include "PagedWindowCache.h"
class AuditLogTableModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum class Column {
        IdColumn,         // 审计ID
        CreateAtColumn,   // 时间
        UserNameColumn,   // 操作人
        ActionColumn,     // 操作
        TargetTypeColumn, // 目标类型
        TargetIdColumn,   // 目标ID
        JsonDetailColumn, // 详情摘要
        CountColumn,      // 列数
    };
    explicit AuditLogTableModel(QObject *parent = nullptr);
    ~AuditLogTableModel() = default;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section,
                        Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;
    void clear();
    void setPage(const PageResult<AuditLogListItemDto> &page);
    void setWindow(const PageResult<AuditLogListItemDto> &windowPage, int targetPage, int displayPageSize = PAGESIZE);
    bool switchToPage(int targetPage);
    void invalidateCache() noexcept;
    // 获取指定行的审计信息
    AuditLogListItemDto itemAt(int row) const;
    // 获取审计ID
    quint64 IdAt(int row) const;
    // 获取操作人id
    quint32 OperatorIdAt(int row) const;
    int total() const noexcept;
    int page() const noexcept;
    int pageSize() const noexcept;
    int totalPages() const noexcept;

private:
    PagedWindowCache<AuditLogListItemDto> cache_;
};

