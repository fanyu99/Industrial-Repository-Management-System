#pragma once
#include "AuditLogDto.h"
#include "IService.h"
#include "IProductRepository.h"
#include "Logger.h"
#include "PageDto.h"
#include "Permission.h"
#include "SessionManager.h"
#include <QHash>
#include <QObject>
#include <QUuid>
#include <memory>
#include <optional>

// 产品校验:业务规则(创建,查找等)及权限边界
class ProductService : public QObject, public IService {
    Q_OBJECT
public:
    explicit ProductService(
        IProductRepository* repository,
        SessionManager& sessionManager,
        QObject* parent = nullptr);
    ~ProductService() = default;
        // 是否认证
        [[nodiscard]] bool isAuthenticated() const override;
        // 设置当前用户
        void setCurrentUser(const AuthenticatedUser& user);
        // 清除当前用户
        void clearCurrentUser() override;
        // 获取当前的用户
        std::optional<AuthenticatedUser>
        currentUser() const noexcept override;
    // 校验用户是否有权限操作产品
    [[nodiscard]] bool hasPermission(Permission permission) const noexcept override;
    [[nodiscard]] std::optional<AppError> authorize(Permission permission) const override;
    // 校验产品是否合法
    [[nodiscard]] std::optional<AppError> validateUpdateProduct(const Product& product) const noexcept;
    [[nodiscard]] std::optional<AppError> validateCreateProduct(const Product& product) const noexcept;
    // 校验产品请求是否合法
    [[nodiscard]] std::optional<AppError> validateRequest(
        const PageRequest& request) const noexcept;
    // 校验用户的过滤器
    [[nodiscard]] std::optional<AppError> validateFilter(
        const ProductFilter& filter) const noexcept;
    // 构建审计上下文
    [[nodiscard]] AuditContext buildAuditContext() const noexcept;
    // 列出产品
    void listProducts(
        const ProductFilter& filter,
        const PageRequest& pageRequest,
        QUuid opRequestId);
    // 获取产品选项
    void listProductOptions(
        QUuid opRequestId, bool activeOnly = true);
    // 创建产品
    void createProduct(
        const Product& product,
        QUuid opRequestId);
    // 更新产品
    void updateProduct(
        const Product& product,
        QUuid opRequestId);
    // 启用/禁用产品
    void setProductActive(quint32 id,
        bool active, QUuid opRequestId);

signals:
    // 产品列表结果
    void productsListed(QUuid opRequestId, const ProductPageResult& result);
    // 产品选项结果
    void productOptionsLoaded(QUuid opRequestId, const ProductOptionsResult& result);
    // 产品创建结果
    void productCreated(QUuid opRequestId, const ProductOperationResult& result);
    // 产品更新结果
    void productUpdated(QUuid opRequestId, const ProductOperationResult& result);
    // 产品状态设置结果
    void productActiveSet(QUuid opRequestId, std::optional<AppError> error);

private slots:
    // 编码查重结果,用于继续创建/更新流程
    void onProductFound(QUuid opRequestId, const ProductOperationResult& result);

private:
    std::unique_ptr<IProductRepository> repository_;
    SessionManager& sessionManager_;
    QHash<QUuid, Product> pendingCreateFinds_; // 创建流程中等待编码查重的产品
    QHash<QUuid, Product> pendingUpdateFinds_; // 更新流程中等待编码查重的产品
    LogContext log_ { Logger::instance(), QStringLiteral("ProductService") }; // 日志上下文
};
