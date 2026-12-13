#pragma once
#include "AuditLogDto.h"
#include "DatabaseTypes.h"
#include "IAuditLogRepository.h"
#include "Logger.h"
#include "Router.h"
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QUuid>
// 审计条目
struct AuditLogEntry {
    quint32 operatorId { 0 };
    QString userName;
    QString action;
    QString targetType;
    QString targetId;
    QJsonObject detail;

    QString toJsonStr() const
    {
        QJsonDocument doc(detail);
        return QString::fromUtf8(doc.toJson(QJsonDocument::Compact));
    }

    void fromJson(const QString& jsonStr)
    {
        QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
        detail = doc.object();
    }
};

class MySqlAuditLogRepository : public IAuditLogRepository {
    Q_OBJECT
public:
    explicit MySqlAuditLogRepository(Router& router);
    ~MySqlAuditLogRepository() override = default;
    // 通过外界的上下文构建对应的插入审计语句(供其他Repository在事务中写入审计日志)
    static DatabaseStatement buildInsertStatement(const AuditLogEntry& entry);
    // 分页查询审计日志
    void listAuditLogs(const AuditLogFilter& filter,
        const PageRequest& pageRequest,
        QUuid opRequestId) override;
    // 将数据库错误映射为应用错误
    static AppError mapDatabaseErrorToAppError(const DatabaseError& error,
        const QString& operationContext = QString(),
        int failedStatementIndex = -1);
private:
    Router& router_;
    LogContext log_ { Logger::instance(), QStringLiteral("MySqlAuditLogRepository") }; // 日志上下文
};
