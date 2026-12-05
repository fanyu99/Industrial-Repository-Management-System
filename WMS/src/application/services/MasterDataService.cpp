#include "MasterDataService.h"
#include <QPointer>
#include <utility>
MasterDataService::MasterDataService(IMasterDataRepository* repository, SessionManager& sessionManager, QObject* parent)
    : QObject(parent)
    , repository_(repository)
    , sessionManager_(sessionManager)
{
}
// 是否认证
bool MasterDataService::isAuthenticated() const
{
    return sessionManager_.isAuthenticated();
}
// 设置当前用户
void MasterDataService::setCurrentUser(const AuthenticatedUser& user)
{
    sessionManager_.setCurrentUser(user);
}
// 清除当前用户
void MasterDataService::clearCurrentUser()
{
    sessionManager_.clearCurrentUser();
}
// 获取当前用户
std::optional<AuthenticatedUser> MasterDataService::currentUser() const
{
    return sessionManager_.currentUser();
}
// 校验是否有权限
bool MasterDataService::hasPermission(Permission permission) const
{
    return sessionManager_.hasPermission(permission);
}
// 校验用户是否有权限(默认为查看产品)并返回应用错误
std::optional<AppError> MasterDataService::authorize(Permission permission) const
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
// 列出所有单位
void MasterDataService::listUnits(QObject* owner, bool activeOnly, const UnitListCallback callback) const
{
    // 校验参数
    QPointer<QObject> ownerPtr(owner);
    if (ownerPtr.isNull() || !callback)
        return;
    // 校验是否登录
    if (auto error = authorize(); error.has_value()) {
        callback(
            UnitListResult {
                false,
                std::nullopt,
                error.value() });
        return;
    }
    // 列出单位
    repository_->listUnits(activeOnly, ownerPtr.data(), [ownerPtr, callback = std::move(callback), this](const UnitListResult& result) {
        if (ownerPtr.isNull() || !callback)
            return;
        if (!result.success) {
            const AppError error = result.error.has_value()
                ? result.error.value()
                : AppError { AppErrorCategory::Validation, AppErrorCode::UnknownError, QStringLiteral("列出单位失败,未知错误") };
            log_.error(QStringLiteral("listUnits 失败: %1").arg(error.errorMessage));
            callback(UnitListResult {
                false,
                std::nullopt,
                error });
            return;
        }
        if (result.error.has_value()) {
            log_.error(QStringLiteral("listUnits 失败: %1").arg(result.error.value().errorMessage));
            callback(UnitListResult {
                false,
                std::nullopt,
                result.error.value() });
            return;
        }
        if (!result.units.has_value()) {
            callback(UnitListResult {
                false,
                std::nullopt,
                AppError {
                    AppErrorCategory::Validation,
                    AppErrorCode::UnknownError,
                    QStringLiteral("列出单位失败,单位查找成功但未返回有效数据") } });
            return;
        }
        callback(UnitListResult {
            true,
            result.units,
            std::nullopt });
    });
}
// 列出所有分类
void MasterDataService::listCategories(QObject* owner, bool activeOnly, const CategoryListCallback callback) const
{
    QPointer<QObject> ownerPtr(owner);
    if (ownerPtr.isNull() || !callback)
        return;
    if (auto error = authorize(); error.has_value()) {
        callback(
            CategoryListResult {
                false,
                std::nullopt,
                error.value() });
        return;
    }
    repository_->listCategories(activeOnly, ownerPtr.data(), [ownerPtr, callback = std::move(callback), this](const CategoryListResult& result) {
        if (ownerPtr.isNull() || !callback)
            return;
        if (!result.success) {
            const AppError error = result.error.has_value()
                ? result.error.value()
                : AppError { AppErrorCategory::Validation, AppErrorCode::UnknownError, QStringLiteral("列出分类失败,未知错误") };
            log_.error(QStringLiteral("listCategories 失败: %1").arg(error.errorMessage));
            callback(CategoryListResult {
                false,
                std::nullopt,
                error });
            return;
        }
        if (result.error.has_value()) {
            log_.error(QStringLiteral("listCategories 失败: %1").arg(result.error.value().errorMessage));
            callback(CategoryListResult {
                false,
                std::nullopt,
                result.error.value() });
            return;
        }
        if (!result.categories.has_value()) {
            callback(CategoryListResult {
                false,
                std::nullopt,
                AppError {
                    AppErrorCategory::Validation,
                    AppErrorCode::UnknownError,
                    QStringLiteral("列出分类失败,分类查找成功但未返回有效数据") } });
            return;
        }
        callback(CategoryListResult {
            true,
            result.categories,
            std::nullopt });
    });
}
// 列出所有仓库
void MasterDataService::listWarehouses(QObject* owner, bool activeOnly, const WarehouseListCallback callback) const
{
    QPointer<QObject> ownerPtr(owner);
    if (ownerPtr.isNull() || !callback)
        return;
    if (auto error = authorize(); error.has_value()) {
        callback(
            WarehouseListResult {
                false,
                std::nullopt,
                error.value() });
        return;
    }
    repository_->listWarehouses(activeOnly, ownerPtr.data(), [ownerPtr, callback = std::move(callback), this](const WarehouseListResult& result) {
        if (ownerPtr.isNull() || !callback)
            return;
        if (!result.success) {
            const AppError error = result.error.has_value()
                ? result.error.value()
                : AppError { AppErrorCategory::Validation, AppErrorCode::UnknownError, QStringLiteral("列出仓库失败,未知错误") };
            log_.error(QStringLiteral("listWarehouses 失败: %1").arg(error.errorMessage));
            callback(WarehouseListResult {
                false,
                std::nullopt,
                error });
            return;
        }
        if (result.error.has_value()) {
            log_.error(QStringLiteral("listWarehouses 失败: %1").arg(result.error.value().errorMessage));
            callback(WarehouseListResult {
                false,
                std::nullopt,
                result.error.value() });
            return;
        }
        if (!result.warehouses.has_value()) {
            callback(WarehouseListResult {
                false,
                std::nullopt,
                AppError {
                    AppErrorCategory::Validation,
                    AppErrorCode::UnknownError,
                    QStringLiteral("列出仓库失败,仓库查找成功但未返回有效数据") } });
            return;
        }
        callback(WarehouseListResult {
            true,
            result.warehouses,
            std::nullopt });
    });
}
