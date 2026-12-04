#include "AuditLogService.h"
#include <QPointer>
#include <optional>
#include <utility>

AuditLogService::AuditLogService(
    IAuditLogRepository* repository,
    SessionManager& sessionManager,
    QObject* parent)
    : repository_(repository)
    , sessionManager_(sessionManager)
    , QObject(parent)
{
}

// 是否认证
bool AuditLogService::isAuthenticated() const
{
    return sessionManager_.isAuthenticated();
}

// 设置当前用户
void AuditLogService::setCurrentUser(const AuthenticatedUser& user)
{
    sessionManager_.setCurrentUser(user);
}

// 清除当前用户
void AuditLogService::clearCurrentUser()
{
    sessionManager_.clearCurrentUser();
}

// 获取当前的用户
std::optional<AuthenticatedUser> AuditLogService::currentUser() const noexcept
{
    return sessionManager_.currentUser();
}

// 校验权限
bool AuditLogService::hasPermission(Permission permission) const noexcept
{
    return sessionManager_.hasPermission(permission);
}

// 校验是否有指定权限
std::optional<AppError> AuditLogService::authorize(Permission permission) const noexcept
{
    if (!sessionManager_.isAuthenticated()) {
        log_.warning(QStringLiteral("权限校验失败: 用户未登录"));
        return AppError {
            AppErrorCategory::Auth,
            AppErrorCode::NotAuthenticated,
            QStringLiteral("用户未登录")
        };
    }
    if (!hasPermission(permission)) {
        log_.warning(QStringLiteral("权限校验失败: 权限不足"));
        return AppError::permissionDenied();
    }
    return std::nullopt;
}

// 校验分页请求是否合法
std::optional<AppError> AuditLogService::validatePageRequest(const PageRequest& request) const noexcept
{
    if (request.page <= 0 || request.pageSize <= 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidInput,
            QStringLiteral("页数/每页大小不合法")
        };
    }
    return std::nullopt;
}

// 校验审计日志过滤器
std::optional<AppError> AuditLogService::validateFilter(const AuditLogFilter& filter) const noexcept
{
    if (filter.from.isValid() && filter.to.isValid() && filter.from > filter.to) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidInput,
            QStringLiteral("起始时间不能晚于结束时间")
        };
    }
    return std::nullopt;
}

// 列出审计日志
void AuditLogService::listAuditLogs(
    const AuditLogFilter& filter,
    const PageRequest& request,
    QObject* owner,
    PageCallback callback)
{
    // 校验参数
    QPointer<QObject> ownerPtr(owner);
    if (ownerPtr.isNull() || !callback) {
        return;
    }

    // 校验权限
    if (auto error = authorize(Permission::ViewAuditLogs); error.has_value()) {
        callback(AuditLogPageResult { false, PageResult<AuditLogListItemDto> {}, error });
        return;
    }

    // 校验分页请求
    if (auto error1 = validatePageRequest(request); error1.has_value()) {
        callback(AuditLogPageResult { false, PageResult<AuditLogListItemDto> {}, error1 });
        return;
    }

    // 校验过滤器
    if (auto error2 = validateFilter(filter); error2.has_value()) {
        callback(AuditLogPageResult { false, PageResult<AuditLogListItemDto> {}, error2 });
        return;
    }

    // 查询并回调
    repository_->listAuditLogs(filter, request, ownerPtr.data(), [ownerPtr, callback = std::move(callback), this](const AuditLogPageResult& result) {
        if (ownerPtr.isNull() || !callback)
            return;
        if (!result.success) {
            const AppError error = result.error.has_value()
                ? result.error.value()
                : AppError { AppErrorCategory::Database, AppErrorCode::RepositoryFailure, QStringLiteral("查询审计日志时出现未知错误") };
            log_.error(QStringLiteral("listAuditLogs 失败: %1").arg(error.errorMessage));
            callback(AuditLogPageResult {
                false,
                PageResult<AuditLogListItemDto> {},
                error });
            return;
        }
        if (result.error.has_value()) {
            log_.error(QStringLiteral("listAuditLogs 失败: %1").arg(result.error.value().errorMessage));
            callback(AuditLogPageResult { false, PageResult<AuditLogListItemDto> {}, result.error });
            return;
        }
        // 查询成功
        callback(result);
    });
}
