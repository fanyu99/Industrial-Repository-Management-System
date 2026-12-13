#include "MasterDataService.h"
MasterDataService::MasterDataService(IMasterDataRepository* repository, SessionManager& sessionManager, QObject* parent)
    : QObject(parent)
    , repository_(repository)
    , sessionManager_(sessionManager)
{
    // 仓库信号转发为Service信号(带后处理)
    connect(repository_.get(), &IMasterDataRepository::unitsListed, this, &MasterDataService::onRepoUnitsListed);
    connect(repository_.get(), &IMasterDataRepository::categoriesListed, this, &MasterDataService::onRepoCategoriesListed);
    connect(repository_.get(), &IMasterDataRepository::warehousesListed, this, &MasterDataService::onRepoWarehousesListed);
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
void MasterDataService::listUnits(bool activeOnly, QUuid opRequestId) const
{
    // 校验是否登录
    if (auto error = authorize(); error.has_value()) {
        emit unitsListed(opRequestId,
            UnitListResult {
                false,
                std::nullopt,
                error.value() });
        return;
    }
    // 列出单位,结果由仓库信号转发
    repository_->listUnits(activeOnly, opRequestId);
}
// 仓库单位列表结果,做错误包装后发出unitsListed
void MasterDataService::onRepoUnitsListed(QUuid opRequestId, const UnitListResult& result) const
{
    if (!result.success) {
        const AppError error = result.error.has_value()
            ? result.error.value()
            : AppError { AppErrorCategory::Validation, AppErrorCode::UnknownError, QStringLiteral("列出单位失败,未知错误") };
        log_.error(QStringLiteral("listUnits 失败: %1").arg(error.errorMessage));
        emit unitsListed(opRequestId, UnitListResult {
            false,
            std::nullopt,
            error });
        return;
    }
    if (result.error.has_value()) {
        log_.error(QStringLiteral("listUnits 失败: %1").arg(result.error.value().errorMessage));
        emit unitsListed(opRequestId, UnitListResult {
            false,
            std::nullopt,
            result.error.value() });
        return;
    }
    if (!result.units.has_value()) {
        emit unitsListed(opRequestId, UnitListResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::UnknownError,
                QStringLiteral("列出单位失败,单位查找成功但未返回有效数据") } });
        return;
    }
    emit unitsListed(opRequestId, UnitListResult {
        true,
        result.units,
        std::nullopt });
}
// 列出所有分类
void MasterDataService::listCategories(bool activeOnly, QUuid opRequestId) const
{
    if (auto error = authorize(); error.has_value()) {
        emit categoriesListed(opRequestId,
            CategoryListResult {
                false,
                std::nullopt,
                error.value() });
        return;
    }
    // 列出分类,结果由仓库信号转发
    repository_->listCategories(activeOnly, opRequestId);
}
// 仓库分类列表结果,做错误包装后发出categoriesListed
void MasterDataService::onRepoCategoriesListed(QUuid opRequestId, const CategoryListResult& result) const
{
    if (!result.success) {
        const AppError error = result.error.has_value()
            ? result.error.value()
            : AppError { AppErrorCategory::Validation, AppErrorCode::UnknownError, QStringLiteral("列出分类失败,未知错误") };
        log_.error(QStringLiteral("listCategories 失败: %1").arg(error.errorMessage));
        emit categoriesListed(opRequestId, CategoryListResult {
            false,
            std::nullopt,
            error });
        return;
    }
    if (result.error.has_value()) {
        log_.error(QStringLiteral("listCategories 失败: %1").arg(result.error.value().errorMessage));
        emit categoriesListed(opRequestId, CategoryListResult {
            false,
            std::nullopt,
            result.error.value() });
        return;
    }
    if (!result.categories.has_value()) {
        emit categoriesListed(opRequestId, CategoryListResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::UnknownError,
                QStringLiteral("列出分类失败,分类查找成功但未返回有效数据") } });
        return;
    }
    emit categoriesListed(opRequestId, CategoryListResult {
        true,
        result.categories,
        std::nullopt });
}
// 列出所有仓库
void MasterDataService::listWarehouses(bool activeOnly, QUuid opRequestId) const
{
    if (auto error = authorize(); error.has_value()) {
        emit warehousesListed(opRequestId,
            WarehouseListResult {
                false,
                std::nullopt,
                error.value() });
        return;
    }
    // 列出仓库,结果由仓库信号转发
    repository_->listWarehouses(activeOnly, opRequestId);
}
// 仓库仓库列表结果,做错误包装后发出warehousesListed
void MasterDataService::onRepoWarehousesListed(QUuid opRequestId, const WarehouseListResult& result) const
{
    if (!result.success) {
        const AppError error = result.error.has_value()
            ? result.error.value()
            : AppError { AppErrorCategory::Validation, AppErrorCode::UnknownError, QStringLiteral("列出仓库失败,未知错误") };
        log_.error(QStringLiteral("listWarehouses 失败: %1").arg(error.errorMessage));
        emit warehousesListed(opRequestId, WarehouseListResult {
            false,
            std::nullopt,
            error });
        return;
    }
    if (result.error.has_value()) {
        log_.error(QStringLiteral("listWarehouses 失败: %1").arg(result.error.value().errorMessage));
        emit warehousesListed(opRequestId, WarehouseListResult {
            false,
            std::nullopt,
            result.error.value() });
        return;
    }
    if (!result.warehouses.has_value()) {
        emit warehousesListed(opRequestId, WarehouseListResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::UnknownError,
                QStringLiteral("列出仓库失败,仓库查找成功但未返回有效数据") } });
        return;
    }
    emit warehousesListed(opRequestId, WarehouseListResult {
        true,
        result.warehouses,
        std::nullopt });
}
