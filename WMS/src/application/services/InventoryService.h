#pragma once
#include "IInventoryRepository.h"
#include "IService.h"
#include "InventoryDto.h"
#include "Logger.h"
#include "PageDto.h"
#include "Permission.h"
#include "SessionManager.h"
#include <QObject>
#include <memory>
#include <QString>

// 库存服务
class InventoryService : public QObject, public IService {
    Q_OBJECT
public:
    explicit InventoryService(
        IInventoryRepository* repository,
        SessionManager& sessionManager,
        QObject* parent = nullptr);
    ~InventoryService() = default;

    using BalancePageCallback = IInventoryRepository::BalancePageCallback;
    using MovementPageCallback = IInventoryRepository::MovementPageCallback;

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
    // 校验库存余额过滤器
    [[nodiscard]] std::optional<AppError> validateBalanceFilter(const InventoryBalanceFilter& filter) const noexcept;
    // 校验库存流水查询
    [[nodiscard]] std::optional<AppError> validateMovementQuery(const InventoryMovementQuery& query) const noexcept;

    // 列出库存余额
    void listBalances(
        const InventoryBalanceFilter& filter,
        const PageRequest& request,
        QObject* owner,
        BalancePageCallback callback);
    // 列出库存流水
    void listMovements(
        const InventoryMovementQuery& query,
        const PageRequest& request,
        QObject* owner,
        MovementPageCallback callback);

private:
    std::unique_ptr<IInventoryRepository> repository_;
    SessionManager& sessionManager_;
    LogContext log_ { Logger::instance(), QStringLiteral("InventoryService") }; // 日志上下文
};