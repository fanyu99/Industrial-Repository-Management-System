#pragma once
#include "IAuditLogRepository.h"
#include "IService.h"
#include "AuditLogDto.h"
#include "Logger.h"
#include "PageDto.h"
#include "Permission.h"
#include "SessionManager.h"
#include <QObject>
#include <QUuid>
#include <memory>
#include <QString>

// 审计日志服务:只读查询,负责权限边界与查询参数校验
class AuditLogService : public QObject, public IService {
    Q_OBJECT
public:
    explicit AuditLogService(
        IAuditLogRepository* repository,
        SessionManager& sessionManager,
        QObject* parent = nullptr);
    ~AuditLogService() = default;

    // 是否认证
    [[nodiscard]] bool isAuthenticated() const override;
    // 设置当前用户
    void setCurrentUser(const AuthenticatedUser& user);
    // 清除当前用户
    void clearCurrentUser() override;
    // 获取当前的用户
    std::optional<AuthenticatedUser> currentUser() const noexcept override;
    // 检查是否有指定权限
    [[nodiscard]] bool hasPermission(Permission permission) const noexcept override;
    // 校验是否有权限
    [[nodiscard]] std::optional<AppError> authorize(Permission permission) const noexcept override;
    // 校验分页请求是否合法
    [[nodiscard]] std::optional<AppError> validatePageRequest(const PageRequest& request) const noexcept;
    // 校验审计日志过滤器
    [[nodiscard]] std::optional<AppError> validateFilter(const AuditLogFilter& filter) const noexcept;
    // 列出审计日志
    void listAuditLogs(
        const AuditLogFilter& filter,
        const PageRequest& request,
        QUuid opRequestId);

signals:
    // 审计日志分页结果
    void auditLogsListed(QUuid opRequestId, const AuditLogPageResult& result);

private slots:
    // 仓库分页结果,做错误包装后发出auditLogsListed
    void onRepoAuditLogsListed(QUuid opRequestId, const AuditLogPageResult& result);

private:
    std::unique_ptr<IAuditLogRepository> repository_;
    SessionManager& sessionManager_;
    LogContext log_ { Logger::instance(), QStringLiteral("AuditLogService") }; // 日志上下文
};
