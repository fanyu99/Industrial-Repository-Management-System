#include "InventoryService.h"
#include <optional>
#include <utility>

InventoryService::InventoryService(
    IInventoryRepository* repository,
    SessionManager& sessionManager,
    QObject* parent)
    : QObject(parent)
    , repository_(repository)
    , sessionManager_(sessionManager)
{
    // 仓库信号转发为Service信号(带后处理)
    connect(repository_.get(), &IInventoryRepository::balancesListed, this, &InventoryService::onRepoBalancesListed);
    connect(repository_.get(), &IInventoryRepository::movementsListed, this, &InventoryService::onRepoMovementsListed);
}

// 是否认证
bool InventoryService::isAuthenticated() const
{
    return sessionManager_.isAuthenticated();
}

// 设置当前用户
void InventoryService::setCurrentUser(const AuthenticatedUser& user)
{
    sessionManager_.setCurrentUser(user);
}

// 清除当前用户
void InventoryService::clearCurrentUser()
{
    sessionManager_.clearCurrentUser();
}

// 获取当前的用户
std::optional<AuthenticatedUser> InventoryService::currentUser() const noexcept
{
    return sessionManager_.currentUser();
}

// 校验权限
bool InventoryService::hasPermission(Permission permission) const noexcept
{
    return sessionManager_.hasPermission(permission);
}

// 校验是否有指定权限
std::optional<AppError> InventoryService::authorize(Permission permission) const noexcept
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
std::optional<AppError> InventoryService::validatePageRequest(const PageRequest& request) const noexcept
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

// 校验库存余额过滤器
std::optional<AppError> InventoryService::validateBalanceFilter(const InventoryBalanceFilter& filter) const noexcept
{
    if (filter.warehouseId.has_value() && filter.warehouseId.value() == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidInput,
            QStringLiteral("仓库ID无效")
        };
    }
    return std::nullopt;
}

// 校验库存流水查询
std::optional<AppError> InventoryService::validateMovementQuery(const InventoryMovementQuery& query) const noexcept
{
    if (query.productId == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidInput,
            QStringLiteral("产品ID无效")
        };
    }
    if (query.warehouseId == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidInput,
            QStringLiteral("仓库ID无效")
        };
    }
    return std::nullopt;
}

// 列出库存余额
void InventoryService::listBalances(
    const InventoryBalanceFilter& filter,
    const PageRequest& request,
    QUuid opRequestId)
{
    // 校验分页请求
    if (auto error2 = validatePageRequest(request); error2.has_value()) {
        emit balancesListed(opRequestId, BalancePageResult {
            false,
            PageResult<InventoryBalanceListItemDto> {},
            error2 });
        return;
    }

    // 校验过滤器
    if (auto error3 = validateBalanceFilter(filter); error3.has_value()) {
        emit balancesListed(opRequestId, BalancePageResult {
            false,
            PageResult<InventoryBalanceListItemDto> {},
            error3 });
        return;
    }

    // 通过仓库查询余额,结果由仓库信号转发
    repository_->listBalances(filter, request, opRequestId);
}
// 仓库余额分页结果,做错误包装后发出balancesListed
void InventoryService::onRepoBalancesListed(QUuid opRequestId, const BalancePageResult& result)
{
    if (!result.success) {
        const AppError error = result.error.has_value()
            ? result.error.value()
            : AppError { AppErrorCategory::Database, AppErrorCode::RepositoryFailure, QStringLiteral("查询库存余额时出现未知错误") };
        log_.error(QStringLiteral("listBalances 失败: %1").arg(error.errorMessage));
        emit balancesListed(opRequestId, BalancePageResult {
            false,
            PageResult<InventoryBalanceListItemDto> {},
            error });
        return;
    }
    if (result.error.has_value()) {
        log_.error(QStringLiteral("listBalances 失败: %1").arg(result.error.value().errorMessage));
        emit balancesListed(opRequestId, BalancePageResult { false, PageResult<InventoryBalanceListItemDto> {}, result.error });
        return;
    }
    // 查询成功
    emit balancesListed(opRequestId, result);
}

// 列出库存流水
void InventoryService::listMovements(
    const InventoryMovementQuery& query,
    const PageRequest& request,
    QUuid opRequestId)
{
    // 校验分页请求
    if (auto error1 = validatePageRequest(request); error1.has_value()) {
        emit movementsListed(opRequestId, MovementPageResult {
            false,
            PageResult<InventoryMovementListItemDto> {},
            error1 });
        return;
    }

    // 校验流水查询
    if (auto error2 = validateMovementQuery(query); error2.has_value()) {
        emit movementsListed(opRequestId, MovementPageResult {
            false,
            PageResult<InventoryMovementListItemDto> {},
            error2 });
        return;
    }

    // 通过仓库查询流水,结果由仓库信号转发
    repository_->listMovements(query, request, opRequestId);
}
// 仓库流水分页结果,做错误包装后发出movementsListed
void InventoryService::onRepoMovementsListed(QUuid opRequestId, const MovementPageResult& result)
{
    if (!result.success) {
        const AppError error = result.error.has_value()
            ? result.error.value()
            : AppError { AppErrorCategory::Database, AppErrorCode::RepositoryFailure, QStringLiteral("查询库存流水时出现未知错误") };
        log_.error(QStringLiteral("listMovements 失败: %1").arg(error.errorMessage));
        emit movementsListed(opRequestId, MovementPageResult {
            false,
            PageResult<InventoryMovementListItemDto> {},
            error });
        return;
    }
    if (result.error.has_value()) {
        log_.error(QStringLiteral("listMovements 失败: %1").arg(result.error.value().errorMessage));
        emit movementsListed(opRequestId, MovementPageResult { false, PageResult<InventoryMovementListItemDto> {}, result.error });
        return;
    }
    // 查询成功
    emit movementsListed(opRequestId, result);
}