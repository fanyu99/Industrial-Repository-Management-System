#include "MySqlAuditLogRepository.h"
#include <QPointer>
#include <QStringList>
#include <QVariantMap>

MySqlAuditLogRepository::MySqlAuditLogRepository(DatabaseExecutor& executor, QObject* parent)
    : QObject(parent)
    , executor_(executor)
{
    // 连接任务执行器的taskFinished信号
    connect(&executor_, &DatabaseExecutor::taskFinished, this, &MySqlAuditLogRepository::onTaskFinished);
}

// 任务完成,处理结果
void MySqlAuditLogRepository::onTaskFinished(const DatabaseResult& result)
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

// 通过外界的上下文构建对应的插入审计语句
DatabaseStatement MySqlAuditLogRepository::buildInsertStatement(const AuditLogEntry& entry)
{
    DatabaseStatement statement;
    statement.type = StatementType::Command;
    statement.sql = QStringLiteral(
        "INSERT INTO audit_logs "
        "(operator_id, username, action, target_type, target_id, detail, created_at) "
        "SELECT :operatorId, u.username, :action, :targetType, :targetId, :detail, CURRENT_TIMESTAMP(3) "
        "FROM users u "
        "WHERE u.id = :operatorId");
    statement.parameters.insert("operatorId", entry.operatorId);
    statement.parameters.insert("action", entry.action);
    statement.parameters.insert("targetType", entry.targetType);
    statement.parameters.insert("targetId", entry.targetId);
    if (!entry.detail.isEmpty())
        statement.parameters.insert("detail", entry.toJsonStr());
    else
        statement.parameters.insert("detail", QString());
    return statement;
}

// 分页查询审计日志
void MySqlAuditLogRepository::listAuditLogs(
    const AuditLogFilter& filter,
    const PageRequest& pageRequest,
    QObject* owner,
    PageCallback callback)
{
    // 校验参数
    QPointer<QObject> ownerPtr(owner);
    if (ownerPtr.isNull() || !callback)
        return;
    if (pageRequest.page <= 0 || pageRequest.pageSize <= 0) {
        callback(AuditLogPageResult {
            false,
            PageResult<AuditLogListItemDto> {},
            AppError::repositoryFailure(QStringLiteral("分页查询审计日志失败,分页参数错误")) });
        return;
    }
    // 创建事务型任务
    DatabaseTask task;
    task.type = DatabaseTaskType::Transaction;
    task.requestId = QUuid::createUuid();
    // from语句
    const QString fromSql = QStringLiteral(R"(
FROM audit_logs a
)");
    // 构建where条件
    QStringList whereConditions;
    QVariantMap parametersMap;
    if (!filter.keyword.trimmed().isEmpty()) {
        whereConditions << QStringLiteral("a.target_id LIKE :keyword");
        parametersMap.insert("keyword", "%" + filter.keyword.trimmed() + "%");
    }
    if (!filter.userName.trimmed().isEmpty()) {
        whereConditions << QStringLiteral("a.username LIKE :userName");
        parametersMap.insert("userName", "%" + filter.userName.trimmed() + "%");
    }
    if (!filter.action.trimmed().isEmpty()) {
        whereConditions << QStringLiteral("a.action = :action");
        parametersMap.insert("action", filter.action.trimmed());
    }
    if (!filter.targetType.trimmed().isEmpty()) {
        whereConditions << QStringLiteral("a.target_type = :targetType");
        parametersMap.insert("targetType", filter.targetType.trimmed());
    }
    if (filter.from.isValid()) {
        whereConditions << QStringLiteral("a.created_at >= :from");
        parametersMap.insert("from", filter.from);
    }
    if (filter.to.isValid()) {
        whereConditions << QStringLiteral("a.created_at <= :to");
        parametersMap.insert("to", filter.to);
    }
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
    statement2.sql = QStringLiteral(R"(
SELECT
a.id AS id,
a.operator_id AS operatorId,
a.username AS userName,
a.action AS action,
a.target_type AS targetType,
a.target_id AS targetId,
a.detail AS jsongDetail,
a.created_at AS createdAt
)") + fromSql
        + whereResult
        + QStringLiteral(R"( ORDER BY a.created_at DESC, a.id DESC LIMIT :limit OFFSET :offset )");
    statement2.parameters = parametersMap;
    statement2.parameters.insert("offset", (pageRequest.page - 1) * pageRequest.pageSize);
    statement2.parameters.insert("limit", pageRequest.pageSize);
    task.statements.append(statement2);
    // 包装回调函数
    pending_.insert(task.requestId,
        PendingRequest { ownerPtr,
            [ownerPtr, pageRequest, callback = std::move(callback), this](
                const DatabaseResult& result) {
                if (ownerPtr.isNull() || !callback)
                    return;
                if (!result.isSucceeded()) {
                    log_.error(QStringLiteral("查询审计日志数据库任务失败: %1 %2")
                                   .arg(result.error.message, result.error.databaseText));
                    callback(AuditLogPageResult {
                        false,
                        {},
                        mapDatabaseErrorToAppError(result.error) });
                    return;
                }
                if (result.statementResults.size() != 2) {
                    callback(AuditLogPageResult {
                        false,
                        {},
                        AppError::repositoryFailure("查询审计日志分页数据失败") });
                    return;
                }
                // 1.总记录数
                const auto& countResult = result.statementResults[0];
                if (countResult.rows.isEmpty()
                    || countResult.columns.size() != 1
                    || countResult.rows.constFirst().isEmpty()) {
                    callback(AuditLogPageResult {
                        false,
                        {},
                        AppError::repositoryFailure("查询审计日志分页数据为空") });
                    return;
                }
                int total = countResult.rows.constFirst().value(0).toInt();
                // 2.获取分页数据
                const auto& pageResult = result.statementResults[1];
                QVector<AuditLogListItemDto> items;
                for (int i = 0; i < pageResult.rows.size(); ++i) {
                    const auto& row = pageResult.rows[i];
                    AuditLogListItemDto dto;
                    if (row.size() != pageResult.columns.size()) {
                        callback(AuditLogPageResult {
                            false,
                            {},
                            AppError::repositoryFailure(QStringLiteral("查询审计日志分页数据列数不匹配")) });
                        return;
                    }
                    for (int j = 0; j < pageResult.columns.size(); ++j) {
                        const QString& colName = pageResult.columns[j];
                        if (colName == "id")
                            dto.id = row.value(j).toULongLong();
                        else if (colName == "operatorId")
                            dto.operatorId = row.value(j).toUInt();
                        else if (colName == "userName")
                            dto.userName = row.value(j).toString();
                        else if (colName == "action")
                            dto.action = row.value(j).toString();
                        else if (colName == "targetType")
                            dto.targetType = row.value(j).toString();
                        else if (colName == "targetId")
                            dto.targetId = row.value(j).toString();
                        else if (colName == "jsongDetail") {
                            const QString jsonStr = row.value(j).toString();
                            if (!jsonStr.trimmed().isEmpty()) {
                                dto.jsonDetail = QJsonDocument::fromJson(jsonStr.toUtf8()).object();
                            }
                        } else if (colName == "createdAt")
                            dto.createdAt = row.value(j).toDateTime();
                    }
                    if (dto.id == 0
                        || dto.operatorId == 0
                        || dto.userName.trimmed().isEmpty()
                        || dto.action.trimmed().isEmpty()) {
                        callback(AuditLogPageResult {
                            false,
                            {},
                            AppError::repositoryFailure(QStringLiteral("审计日志数据映射异常")) });
                        return;
                    }
                    items.append(dto);
                }
                // 封装分页结果
                PageResult<AuditLogListItemDto> page;
                page.items = std::move(items);
                page.total = total;
                page.page = pageRequest.page;
                page.pageSize = pageRequest.pageSize;
                callback(AuditLogPageResult { true, page, std::nullopt });
            } });
    executor_.submitTask(task);
}

// 将数据库错误映射为应用错误
AppError MySqlAuditLogRepository::mapDatabaseErrorToAppError(
    const DatabaseError& error,
    const QString& operationContext,
    int failedStatementIndex)
{
    Q_UNUSED(operationContext)
    Q_UNUSED(failedStatementIndex)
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
