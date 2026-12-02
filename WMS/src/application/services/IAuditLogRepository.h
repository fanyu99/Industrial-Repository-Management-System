#pragma once
#include <QDateTime>
#include <QString>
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
class IAuditLogRepository
{
public:
    using PageCallback = std::function<void(const AuditLogPageResult&)>;
    virtual ~IAuditLogRepository() = default;
    virtual void listAuditLogs(const AuditLogFilter& filter,
                               const PageRequest& pageRequest,
                               QObject* owner,
                               PageCallback callback) = 0;
};
