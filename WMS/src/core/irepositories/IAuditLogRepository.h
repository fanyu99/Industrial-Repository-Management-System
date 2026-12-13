#pragma once
#include <QDateTime>
#include <QObject>
#include <QString>
#include <QUuid>
#include "AppError.h"
#include "AuditLogDto.h"
#include "PageDto.h"
#include <optional>
// 审计分页查询结果
struct AuditLogPageResult
{
    bool success{false};
    PageResult<AuditLogListItemDto> page;
    std::optional<AppError> error;
};
// 接口repository
class IAuditLogRepository : public QObject
{
    Q_OBJECT
public:
    explicit IAuditLogRepository(QObject* parent = nullptr)
        : QObject(parent) {
    }
    ~IAuditLogRepository() override = default;
    virtual void listAuditLogs(const AuditLogFilter& filter,
                               const PageRequest& pageRequest,
                               QUuid opRequestId) = 0;

signals:
    // 审计日志分页结果
    void auditLogsListed(QUuid opRequestId, const AuditLogPageResult& result);
};
