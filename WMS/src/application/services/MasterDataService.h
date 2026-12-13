// 仓库基础数据Service : unit,category
#pragma once
#include "IMasterDataRepository.h"
#include "IService.h"
#include "Logger.h"
#include "Permission.h"
#include "SessionManager.h"
#include <QObject>
#include <QUuid>
#include <memory>
#include <QString>
class MasterDataService : public QObject, public IService {
    Q_OBJECT
public:
    explicit MasterDataService(IMasterDataRepository* repository, SessionManager& sessionManager, QObject* parent = nullptr);
    ~MasterDataService() = default;
    // 列出所有单位(是否活跃)
    void listUnits(bool activeOnly, QUuid opRequestId) const;
    // 列出所有分类(是否活跃)
    void listCategories(bool activeOnly, QUuid opRequestId) const;
    // 列出所有仓库(是否活跃)
    void listWarehouses(bool activeOnly, QUuid opRequestId) const;
    // 是否认证
    [[nodiscard]] bool isAuthenticated() const override;
    // 设置当前用户
    void setCurrentUser(const AuthenticatedUser& user);
    // 清除当前用户
    void clearCurrentUser() override;
    // 获取当前用户
    std::optional<AuthenticatedUser> currentUser() const override;
    // 校验是否有权限
    [[nodiscard]] bool hasPermission(Permission permission) const override;
    // 校验用户是否有权限(默认为查看产品)并返回应用错误
    [[nodiscard]] std::optional<AppError> authorize(Permission permission = Permission::ViewProducts) const override;

signals:
    // 单位列表结果
    void unitsListed(QUuid opRequestId, const UnitListResult& result) const;
    // 分类列表结果
    void categoriesListed(QUuid opRequestId, const CategoryListResult& result) const;
    // 仓库列表结果
    void warehousesListed(QUuid opRequestId, const WarehouseListResult& result) const;

private slots:
    // 仓库单位列表结果,做错误包装后发出unitsListed
    void onRepoUnitsListed(QUuid opRequestId, const UnitListResult& result) const;
    // 仓库分类列表结果,做错误包装后发出categoriesListed
    void onRepoCategoriesListed(QUuid opRequestId, const CategoryListResult& result) const;
    // 仓库仓库列表结果,做错误包装后发出warehousesListed
    void onRepoWarehousesListed(QUuid opRequestId, const WarehouseListResult& result) const;

private:
    std::unique_ptr<IMasterDataRepository> repository_; // 基础数据
    SessionManager& sessionManager_;
    LogContext log_ { Logger::instance(), QStringLiteral("MasterDataService") }; // 日志上下文
};
