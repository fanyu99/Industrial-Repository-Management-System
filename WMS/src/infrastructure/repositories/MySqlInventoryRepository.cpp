#include "MySqlInventoryRepository.h"
#include <QPointer>
#include <QStringList>
#include <QUuid>
#include <QVariantMap>

int MySqlInventoryRepository::balanceHeaderColumns = 8;
int MySqlInventoryRepository::movementHeaderColumns = 16;

MySqlInventoryRepository::MySqlInventoryRepository(DatabaseExecutor& executor_, QObject* parent)
    : QObject(parent)
    , executor(executor_)
{
    // 连接信号槽
    connect(&executor_,
        &DatabaseExecutor::taskFinished,
        this,
        &MySqlInventoryRepository::onTaskFinished);
}
// 任务完成,处理结果
void MySqlInventoryRepository::onTaskFinished(const DatabaseResult& result)
{
    auto ite = pending_.find(result.requestId);
    if (ite == pending_.end()) {
        return;
    }
    auto pending = std::move(ite.value());
    pending_.erase(ite);
    if (pending.owner.isNull())
        return;
    if (pending.handler)
        pending.handler(result);
}
// 列出余额
void MySqlInventoryRepository::listBalances(const InventoryBalanceFilter& filter,
    const PageRequest& request,
    QObject* owner,
    BalancePageCallback callback)
{
    // 校验参数
    QPointer<QObject> ownerPtr(owner);
    if (ownerPtr.isNull() || !callback)
        return;
    if (request.page <= 0 || request.pageSize <= 0) {
        callback(BalancePageResult { false,
            PageResult<InventoryBalanceListItemDto> {},
            AppError::repositoryFailure(
                QStringLiteral("分页查询库存余额失败,分页参数错误")) });
        return;
    }
    // 创建事务型任务
    DatabaseTask task;
    task.type = DatabaseTaskType::Transaction;
    task.requestId = QUuid::createUuid();
    // from 语句
    const QString fromSql = QStringLiteral(R"(
FROM  stock_balance s
JOIN warehouses w ON w.id = s.warehouse_id
JOIN products p ON p.id = s.product_id
)");
    // 构建where条件
    QStringList whereConditions;
    QVariantMap parametersMap;
    if (!filter.productKeyword.trimmed().isEmpty()) {
        whereConditions << QStringLiteral("(p.id LIKE :keyword OR p.code LIKE "
                                          ":keyword OR p.name LIKE :keyword ) ");
        parametersMap.insert("keyword", "%" + filter.productKeyword.trimmed() + "%");
    }
    if (filter.warehouseId.has_value()) {
        whereConditions << QStringLiteral("w.id = :warehouseId");
        parametersMap.insert("warehouseId", filter.warehouseId.value());
    }
    if (filter.status == InventoryStatusFilter::lowStockOnly)
        whereConditions << QStringLiteral("p.safety_stock <= s.quantity ");
    QString whereResult = whereConditions.isEmpty()
        ? QStringLiteral("")
        : QStringLiteral("WHERE ")
            + whereConditions.join(QStringLiteral(" AND "));
    // 查询总记录数
    DatabaseStatement statement1;
    statement1.type = StatementType::Query;
    statement1.sql = QStringLiteral("SELECT COUNT(*) as total ") + fromSql + whereResult;
    statement1.parameters = parametersMap;
    task.statements.append(statement1);
    // 查询分页数据
    DatabaseStatement statement2;
    statement2.type = StatementType::Query;
    statement2
        .sql = QStringLiteral(R"(
SELECT
p.id AS productId,
p.code AS productCode,
p.name AS productName,
p.safety_stock AS safetyStock,
w.id AS warehouseId,
w.code AS warehouseCode,
w.name AS warehouseName,
s.quantity AS currentInventory,
s.updated_at AS updatedAt
)") + fromSql + whereResult
               + QStringLiteral(
                   R"( ORDER BY s.updated_at DESC,productId ASC LIMIT :limit OFFSET :offset  )");
    statement2.parameters = parametersMap;
    statement2.parameters.insert("offset", (request.page - 1) * request.pageSize);
    statement2.parameters.insert("limit", request.pageSize);
    task.statements.append(statement2);
    // 包装回调函数
    pending_.insert(task.requestId,
        PendingRequest { ownerPtr,
            [ownerPtr, request, callback = std::move(callback), this](
                const DatabaseResult& result) {
                if (ownerPtr.isNull() || !callback)
                    return;
                if (!result.isSucceeded()) {
                    log_.error(QStringLiteral("查询库存余额数据库任务失败: %1 %2")
                                   .arg(result.error.message, result.error.databaseText));
                    callback(BalancePageResult { false,
                        {},
                        mapDatabaseErrorToAppError(
                            result.error) });
                    return;
                }
                if (result.statementResults.size() != 2) {
                    callback(BalancePageResult { false,
                        {},
                        AppError::repositoryFailure(
                            "查询库存分页数据失败") });
                    return;
                }
                // 1. 总记录数
                const auto& countResult = result.statementResults[0];
                if (countResult.rows.isEmpty()
                    || countResult.columns.size() != 1
                    || countResult.rows.constFirst().isEmpty()) {
                    callback(BalancePageResult { false,
                        {},
                        AppError::repositoryFailure(
                            "查询库存分页数据为空") });
                    return;
                }
                int total = countResult.rows.constFirst().value(0).toInt();
                // 获取分页数据
                const auto& pageResult = result.statementResults[1];
                QVector<InventoryBalanceListItemDto> items;
                for (int i = 0; i < pageResult.rows.size(); ++i) {
                    const auto& row = pageResult.rows[i];
                    InventoryBalanceListItemDto dto;
                    if (row.size() != pageResult.columns.size()) {
                        callback(BalancePageResult { false,
                            {},
                            AppError::repositoryFailure(
                                QStringLiteral("查询库存余额分页数据列数不匹配")) });
                        return;
                    }
                    for (int j = 0; j < pageResult.columns.size(); ++j) {
                        const QString& colName = pageResult.columns[j];
                        if (colName == "productId")
                            dto.productId = row.value(j).toUInt();
                        else if (colName == "productCode")
                            dto.productCode = row.value(j).toString();
                        else if (colName == "productName")
                            dto.productName = row.value(j).toString();
                        else if (colName == "safetyStock")
                            dto.safetyStock = row.value(j).toInt();
                        else if (colName == "warehouseId")
                            dto.warehouseId = row.value(j).toUInt();
                        else if (colName == "warehouseCode")
                            dto.warehouseCode = row.value(j).toString();
                        else if (colName == "warehouseName")
                            dto.warehouseName = row.value(j).toString();
                        else if (colName == "currentInventory")
                            dto.currentInventory = row.value(j).toInt();
                        else if (colName == "updatedAt")
                            dto.updatedAt = row.value(j).toDateTime();
                    }
                    if (dto.productId == 0 || dto.productCode.trimmed().isEmpty()
                        || dto.productName.trimmed().isEmpty() || dto.safetyStock <= 0
                        || dto.warehouseId == 0 || dto.warehouseCode.trimmed().isEmpty()
                        || dto.warehouseName.trimmed().isEmpty()) {
                        callback(BalancePageResult { false,
                            {},
                            AppError::repositoryFailure(
                                QStringLiteral("库存余额数据映射异常")) });
                        return;
                    }
                    items.append(dto);
                }
                // 封装分页结果
                PageResult<InventoryBalanceListItemDto> page;
                page.items = std::move(items);
                page.total = total;
                page.page = request.page;
                page.pageSize = request.pageSize;
                callback(BalancePageResult { true, page, std::nullopt });
            }

        });
    executor.submitTask(task);
}

// 列出流水
void MySqlInventoryRepository::listMovements(const InventoryMovementQuery& query,
    const PageRequest& request,
    QObject* owner,
    MovementPageCallback callback)
{
    // 校验参数
    QPointer<QObject> ownerPtr(owner);
    if (ownerPtr.isNull() || !callback)
        return;
    if (request.page <= 0 || request.pageSize <= 0) {
        callback(MovementPageResult { false,
            PageResult<InventoryMovementListItemDto> {},
            AppError::repositoryFailure(QStringLiteral("分页查询库存流水失败,分页参数错误")) });
        return;
    }
    if (query.productId == 0 || query.warehouseId == 0) {
        callback(MovementPageResult { false,
            PageResult<InventoryMovementListItemDto> {},
            AppError::repositoryFailure(QStringLiteral("分页查询库存流水失败,查询参数错误")) });
        return;
    }
    // 创建事务型任务
    DatabaseTask task;
    task.type = DatabaseTaskType::Transaction;
    task.requestId = QUuid::createUuid();

    // from语句
    const QString fromSql = QStringLiteral(R"(
FROM stock_movements m
JOIN products p ON p.id = m.product_id
JOIN warehouses w ON w.id = m.warehouse_id
JOIN users u ON u.id = m.operator_id
WHERE m.product_id = :productId AND m.warehouse_id = :warehouseId
)");

    QVariantMap parametersMap;
    parametersMap.insert("productId", query.productId);
    parametersMap.insert("warehouseId", query.warehouseId);

    // 1.查询总记录数
    DatabaseStatement statement1;
    statement1.type = StatementType::Query;
    statement1.sql = QStringLiteral("SELECT COUNT(*) as total ") + fromSql;
    statement1.parameters = parametersMap;
    task.statements.append(statement1);

    // 2.查询分页数据
    DatabaseStatement statement2;
    statement2.type = StatementType::Query;
    statement2.sql = QStringLiteral(R"(
SELECT
m.movement_no AS movementNo,
m.product_id AS productId,
p.code AS productCode,
p.name AS productName,
m.warehouse_id AS warehouseId,
w.code AS warehouseCode,
w.name AS warehouseName,
m.movement_type AS movementType,
m.quantity_delta AS quantityDelta,
m.source_type AS sourceType,
m.source_id AS sourceId,
m.source_line_id AS sourceLineId,
m.operator_id AS operatorId,
u.real_name AS operatorName,
m.reason AS reason,
m.created_at AS createdAt
)") + fromSql
        + QStringLiteral(
            R"( ORDER BY m.created_at DESC, m.id DESC LIMIT :limit OFFSET :offset )");
    statement2.parameters = parametersMap;
    statement2.parameters.insert("offset", (request.page - 1) * request.pageSize);
    statement2.parameters.insert("limit", request.pageSize);
    task.statements.append(statement2);

    // 包装回调函数
    pending_.insert(
        task.requestId,
        PendingRequest {
            ownerPtr,
            [ownerPtr, request, callback = std::move(callback), this](
                const DatabaseResult& result) {
                if (ownerPtr.isNull() || !callback)
                    return;
                if (!result.isSucceeded()) {
                    log_.error(QStringLiteral("查询库存流水数据库任务失败: %1 %2")
                                   .arg(result.error.message, result.error.databaseText));
                    callback(MovementPageResult { false,
                        {},
                        mapDatabaseErrorToAppError(result.error) });
                    return;
                }
                if (result.statementResults.size() != 2) {
                    callback(MovementPageResult { false,
                        {},
                        AppError::repositoryFailure("查询库存流水分页数据失败") });
                    return;
                }
                // 1.总记录数
                const auto& countResult = result.statementResults[0];
                if (countResult.rows.isEmpty()
                    || countResult.columns.size() != 1
                    || countResult.rows.constFirst().isEmpty()) {
                    callback(MovementPageResult { false,
                        {},
                        AppError::repositoryFailure("查询库存流水分页数据为空") });
                    return;
                }
                int total = countResult.rows.constFirst().value(0).toInt();
                // 2.获取分页数据
                const auto& pageResult = result.statementResults[1];
                QVector<InventoryMovementListItemDto> items;
                for (int i = 0; i < pageResult.rows.size(); ++i) {
                    const auto& row = pageResult.rows[i];
                    InventoryMovementListItemDto dto;
                    if (row.size() != pageResult.columns.size()) {
                        callback(MovementPageResult { false,
                            {},
                            AppError::repositoryFailure(
                                QStringLiteral("查询库存流水分页数据列数不匹配")) });
                        return;
                    }
                    for (int j = 0; j < pageResult.columns.size(); ++j) {
                        const QString& colName = pageResult.columns[j];
                        if (colName == "movementNo")
                            dto.movementNo = row.value(j).toString();
                        else if (colName == "productId")
                            dto.productId = row.value(j).toUInt();
                        else if (colName == "productCode")
                            dto.productCode = row.value(j).toString();
                        else if (colName == "productName")
                            dto.productName = row.value(j).toString();
                        else if (colName == "warehouseId")
                            dto.warehouseId = row.value(j).toUInt();
                        else if (colName == "warehouseCode")
                            dto.warehouseCode = row.value(j).toString();
                        else if (colName == "warehouseName")
                            dto.warehouseName = row.value(j).toString();
                        else if (colName == "movementType")
                            dto.movementType_ = mapDatabaseTypeToEnum(row.value(j).toString());
                        else if (colName == "quantityDelta")
                            dto.quantityDelta = row.value(j).toInt();
                        else if (colName == "sourceType")
                            dto.sourceType = row.value(j).toString();
                        else if (colName == "sourceId")
                            dto.sourceId = row.value(j).toUInt();
                        else if (colName == "sourceLineId")
                            dto.sourceLineId = row.value(j).toULongLong();
                        else if (colName == "operatorId")
                            dto.operatorId = row.value(j).toUInt();
                        else if (colName == "operatorName")
                            dto.operatorName = row.value(j).toString();
                        else if (colName == "reason")
                            dto.reason = row.value(j).toString();
                        else if (colName == "createdAt")
                            dto.createdAt = row.value(j).toDateTime();
                    }
                    if (dto.movementNo.trimmed().isEmpty()
                        || dto.productId == 0
                        || dto.productCode.trimmed().isEmpty()
                        || dto.productName.trimmed().isEmpty()
                        || dto.warehouseId == 0
                        || dto.warehouseCode.trimmed().isEmpty()
                        || dto.warehouseName.trimmed().isEmpty()
                        || dto.quantityDelta == 0
                        || dto.operatorId == 0
                        || dto.operatorName.trimmed().isEmpty()) {
                        callback(MovementPageResult { false,
                            {},
                            AppError::repositoryFailure(
                                QStringLiteral("库存流水数据映射异常")) });
                        return;
                    }
                    items.append(dto);
                }
                // 封装分页结果
                PageResult<InventoryMovementListItemDto> page;
                page.items = std::move(items);
                page.total = total;
                page.page = request.page;
                page.pageSize = request.pageSize;
                callback(MovementPageResult { true, page, std::nullopt });
            } });
    executor.submitTask(task);
}
// 将枚举转换为数据库中的流水类型
QString MySqlInventoryRepository::mapEnumToDatabaseType(MovementType type)
{
    switch (type) {
    case MovementType::Inbound:
        return QStringLiteral("inbound");
    case MovementType::Outbound:
        return QStringLiteral("outbound");
    case MovementType::Adjust:
        return QStringLiteral("adjust");
    case MovementType::Reversal:
        return QStringLiteral("reversal");
    case MovementType::Transfer:
        return QStringLiteral("transfer");
    default:
        return QStringLiteral("inbound");
    }
}
// 将数据库中的流水类型转换为枚举
MovementType MySqlInventoryRepository::mapDatabaseTypeToEnum(const QString& type)
{
    if (type == QStringLiteral("inbound"))
        return MovementType::Inbound;
    if (type == QStringLiteral("outbound"))
        return MovementType::Outbound;
    if (type == QStringLiteral("adjust"))
        return MovementType::Adjust;
    if (type == QStringLiteral("reversal"))
        return MovementType::Reversal;
    if (type == QStringLiteral("transfer"))
        return MovementType::Transfer;
    return MovementType::Inbound;
}
// 将数据库错误映射为应用错误
AppError MySqlInventoryRepository::mapDatabaseErrorToAppError(const DatabaseError& error)
{
    // 一般错误
    switch (error.code) {
    case DatabaseErrorCode::QueueFull:
        return AppError::repositoryFailure(QStringLiteral("数据库任务队列已满,请稍后重试"));
    case DatabaseErrorCode::InvalidTask:
        return AppError::repositoryFailure(QStringLiteral("任务无效"));
    case DatabaseErrorCode::ShuttingDown:
        return AppError {
            AppErrorCategory::System,
            AppErrorCode::UnknownError,
            QStringLiteral("系统正在关闭,请稍后重试")
        };
    case DatabaseErrorCode::PrepareFailed:
    case DatabaseErrorCode::ExecuteFailed:
    case DatabaseErrorCode::TransactionFailed: {
        if (error.nativeErrorCode == "1062")
            return AppError::databaseFailure(QStringLiteral("目标已存在:%1").arg(error.databaseText));
        return AppError::databaseFailure(QStringLiteral("数据库操作失败:%1").arg(error.databaseText));
    }
    case DatabaseErrorCode::Cancelled:
        return AppError::databaseFailure(QStringLiteral("操作已取消"));
    case DatabaseErrorCode::ConnectionFailed:
        return AppError::databaseFailure(QStringLiteral("数据库连接失败"));
    case DatabaseErrorCode::ResultTooLarge:
        return AppError::databaseFailure(QStringLiteral("查询结果集过大"));
    default:
        return AppError {
            AppErrorCategory::Database,
            AppErrorCode::UnknownError,
            QStringLiteral("数据库错误")
        };
    }
}
