#pragma once
#include "AppError.h"
#include "DatabaseExecutor.h"
#include "DatabaseTypes.h"
#include "IInventoryRepository.h"
#include "InventoryDto.h"
#include "Logger.h"
#include "PageDto.h"
#include <QHash>

class MySqlInventoryRepository : public QObject, public IInventoryRepository {
    Q_OBJECT
public:
    static int balanceHeaderColumns;
    static int movementHeaderColumns;

    explicit MySqlInventoryRepository(DatabaseExecutor& executor_, QObject* parent = nullptr);
    ~MySqlInventoryRepository() = default;
    // 列出余额
    void listBalances(const InventoryBalanceFilter& filter,
        const PageRequest& request,
        QObject* owner,
        BalancePageCallback callback) override;
    // 列出流水
    void listMovements(const InventoryMovementQuery& query,
        const PageRequest& request,
        QObject* owner,
        MovementPageCallback callback) override;
    // 将数据库中的流水类型转换为枚举
    static MovementType mapDatabaseTypeToEnum(const QString& type = "inbound");
    // 将枚举转换为数据库中的流水类型
    static QString mapEnumToDatabaseType(MovementType type);
    // 将数据库错误映射为应用错误
    // operationContext: 操作上下文标识(如"createDraft"、"confirmOrder"),为空时仅按错误码映射
    // failedStatementIndex: 失败语句在事务中的索引,<0时忽略精确映射
    static AppError mapDatabaseErrorToAppError(const DatabaseError& error);
private slots:
    // 任务完成,处理回调
    void onTaskFinished(const DatabaseResult& result);

private:
    DatabaseExecutor& executor;
    QHash<QUuid, PendingRequest> pending_; // 待处理队列
    LogContext log_ { Logger::instance(), QStringLiteral("MySqlInventoryRepository") }; // 日志上下文
};
