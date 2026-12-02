#include "AuditLogTableModel.h"
#include <QJsonDocument>

namespace {
// 将详情JSON压缩为单行摘要,过长时截断
QString detailSummary(const QJsonObject& json)
{
    if (json.isEmpty())
        return {};
    const QString compact
        = QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact));
    constexpr int maxLen = 60;
    return compact.size() <= maxLen ? compact : compact.left(maxLen) + QStringLiteral("…");
}
} // namespace

AuditLogTableModel::AuditLogTableModel(QObject *parent)
    : QAbstractTableModel{parent}
{ }

int AuditLogTableModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return page_.items.size();
}

int AuditLogTableModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return static_cast<int>(Column::CountColumn);
}

QVariant AuditLogTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};
    if (index.row() < 0 || index.row() >= page_.items.size())
        return {};
    const AuditLogListItemDto &item = page_.items[index.row()];
    if (role == Qt::DisplayRole || role == Qt::EditRole) {
        switch (static_cast<Column>(index.column())) {
        case Column::ActionColumn:
            return item.action;
        case Column::CreateAtColumn:
            return item.createdAt;
        case Column::JsonDetailColumn:
            return detailSummary(item.jsonDetail);
        case Column::TargetIdColumn:
            return item.targetId;
        case Column::TargetTypeColumn:
            return item.targetType;
        case Column::UserNameColumn:
            return item.userName;
        case Column::IdColumn:
            return item.id;
        default:
            return {};
        }
    }
    return {};
}

QVariant AuditLogTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        switch (static_cast<Column>(section)) {
        case Column::IdColumn:
            return QStringLiteral("审计ID");
        case Column::ActionColumn:
            return QStringLiteral("操作");
        case Column::CreateAtColumn:
            return QStringLiteral("创建时间");
        case Column::JsonDetailColumn:
            return QStringLiteral("详情");
        case Column::TargetIdColumn:
            return QStringLiteral("目标ID");
        case Column::UserNameColumn:
            return QStringLiteral("操作人");
        case Column::TargetTypeColumn:
            return QStringLiteral("目标类型");
        default:
            return {};
        }
    }
    return {};
}

void AuditLogTableModel::clear()
{
    beginResetModel();
    this->page_ = {};
    endResetModel();
}

void AuditLogTableModel::setPage(const PageResult<AuditLogListItemDto> &page)
{
    beginResetModel();
    this->page_ = page;
    endResetModel();
}

AuditLogListItemDto AuditLogTableModel::itemAt(int row) const
{
    if (row >= 0 && row < page_.items.size()) {
        return page_.items[row];
    }
    return {};
}

quint64 AuditLogTableModel::IdAt(int row) const
{
    if (row >= 0 && row < page_.items.size()) {
        return page_.items[row].id;
    }
    return 0;
}

quint32 AuditLogTableModel::OperatorIdAt(int row) const
{
    if (row >= 0 && row < page_.items.size()) {
        return page_.items[row].operatorId;
    }
    return 0;
}

int AuditLogTableModel::total() const noexcept
{
    return page_.total;
}

int AuditLogTableModel::page() const noexcept
{
    return page_.page;
}
int AuditLogTableModel::pageSize() const noexcept
{
    return page_.pageSize;
}
int AuditLogTableModel::totalPages() const noexcept
{
    return page_.totalPages();
}
