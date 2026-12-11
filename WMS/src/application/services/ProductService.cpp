#include "ProductService.h"
#include "IProductRepository.h"

ProductService::ProductService(IProductRepository* repository, SessionManager& sessionManager, QObject* parent)
    : QObject(parent)
    , repository_(repository)
    , sessionManager_(sessionManager)
{
    // 仓库信号转发为Service信号
    connect(repository_.get(), &IProductRepository::productsListed, this, &ProductService::productsListed);
    connect(repository_.get(), &IProductRepository::productOptionsLoaded, this, &ProductService::productOptionsLoaded);
    connect(repository_.get(), &IProductRepository::productCreated, this, &ProductService::productCreated);
    connect(repository_.get(), &IProductRepository::productUpdated, this, &ProductService::productUpdated);
    connect(repository_.get(), &IProductRepository::productActiveSet, this, &ProductService::productActiveSet);
    // 编码查重结果用于继续创建/更新流程
    connect(repository_.get(), &IProductRepository::productFound, this, &ProductService::onProductFound);
}
// 是否认证
bool ProductService::isAuthenticated() const
{
    return sessionManager_.isAuthenticated();
}
// 校验权限
bool ProductService::hasPermission(Permission permission) const noexcept
{
    return sessionManager_.hasPermission(permission);
}
std::optional<AppError> ProductService::authorize(Permission permission) const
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

// 校验产品是否合法
// 更新的产品是否合法
std::optional<AppError> ProductService::validateUpdateProduct(const Product& product) const noexcept
{
    if (product.id <= 0)
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidProduct,
            QStringLiteral("产品ID不合法")
        };
    if (product.code.trimmed().isEmpty())
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidProduct,
            QStringLiteral("产品编码不能为空")
        };
    if (product.name.trimmed().isEmpty())
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidProduct,
            QStringLiteral("产品名称不能为空")
        };
    if (product.unitId <= 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidProduct,
            QStringLiteral("产品单位ID不合法")
        };
    }
    if (product.safetyStock < 0)
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidProduct,
            QStringLiteral("产品安全库存数量不合法")
        };
    if (product.categoryId <= 0)
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidProduct,
            QStringLiteral("产品分类ID不合法")
        };
    return std::nullopt;
}
// 创建的产品是否合法
std::optional<AppError> ProductService::validateCreateProduct(const Product& product) const noexcept
{
    if (product.name.trimmed().isEmpty())
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidProduct,
            QStringLiteral("产品名称不能为空")
        };
    if (product.unitId <= 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidProduct,
            QStringLiteral("产品单位ID不合法")
        };
    }
    if (product.safetyStock < 0)
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidProduct,
            QStringLiteral("产品安全库存数量不合法")
        };
    if (product.categoryId <= 0)
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidProduct,
            QStringLiteral("产品分类ID不合法")
        };
    return std::nullopt;
}

// 校验产品请求
std::optional<AppError> ProductService::validateRequest(const PageRequest& request) const noexcept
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
// 校验产品的过滤器
std::optional<AppError> ProductService::validateFilter(const ProductFilter& filter) const noexcept
{
    // 校验分类ID是否合法
    if ((filter.categoryId.has_value() && filter.categoryId.value() <= 0))
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidInput,
            QStringLiteral("分类ID不合法")
        };
    return std::nullopt;
}
// 列出产品
void ProductService::listProducts(
    const ProductFilter& filter,
    const PageRequest& pageRequest,
    QUuid opRequestId)
{
    // 校验是否有ViewProducts权限
    if (auto error = authorize(Permission::ViewProducts); error.has_value()) {
        emit productsListed(opRequestId, ProductPageResult { false, PageResult<ProductListItemDto> {}, error });
        return;
    }
    // 校验请求和过滤器
    if (auto error1 = validateRequest(pageRequest); error1.has_value()) {
        emit productsListed(opRequestId, ProductPageResult { false, PageResult<ProductListItemDto> {}, error1 });
        return;
    }
    if (auto error2 = validateFilter(filter); error2.has_value()) {
        emit productsListed(opRequestId, ProductPageResult { false, PageResult<ProductListItemDto> {}, error2 });
        return;
    }
    // 通过IProductRepository接口列出产品,结果由仓库信号转发
    repository_->listProducts(filter, pageRequest, opRequestId);
}
// 获取产品选项
void ProductService::listProductOptions(
    QUuid opRequestId,
    bool activeOnly)
{
    // 校验是否有权限
    if (auto error = authorize(Permission::ViewProducts); error.has_value()) {
        emit productOptionsLoaded(opRequestId, ProductOptionsResult { false, {}, error });
        return;
    }
    // 通过仓库查询产品选项,结果由仓库信号转发
    repository_->listProductOptions(opRequestId, activeOnly);
}
// 创建产品
void ProductService::createProduct(
    const Product& product,
    QUuid opRequestId)
{
    // 校验产品
    if (auto error = authorize(Permission::CreateProducts); error.has_value()) {
        emit productCreated(opRequestId, ProductOperationResult { false, std::nullopt, error });
        return;
    }
    if (auto error = validateCreateProduct(product); error.has_value()) {
        emit productCreated(opRequestId, ProductOperationResult { false, std::nullopt, error });
        return;
    }
    // 编码为空时由数据库生成编码,直接创建
    if (product.code.trimmed().isEmpty()) {
        repository_->createProduct(product, buildAuditContext(), opRequestId);
        return;
    }
    // 编码非空时先查重,查重结果在onProductFound中继续处理
    pendingCreateFinds_.insert(opRequestId, product);
    repository_->findByCode(product.code, opRequestId);
}
// 更新产品
void ProductService::updateProduct(
    const Product& product,
    QUuid opRequestId)
{
    // 校验产品
    if (auto error = authorize(Permission::EditProducts); error.has_value()) {
        emit productUpdated(opRequestId, ProductOperationResult { false, std::nullopt, error });
        return;
    }
    if (auto error = validateUpdateProduct(product); error.has_value()) {
        emit productUpdated(opRequestId, ProductOperationResult { false, std::nullopt, error });
        return;
    }
    // 查找编号是否存在对应产品,查重结果在onProductFound中继续处理
    pendingUpdateFinds_.insert(opRequestId, product);
    repository_->findByCode(product.code, opRequestId);
}

// 设置产品状态
void ProductService::setProductActive(
    quint32 productId,
    bool active,
    QUuid opRequestId)
{
    // 校验产品权限
    if (auto error = authorize(Permission::DisableProducts); error.has_value()) {
        emit productActiveSet(opRequestId, error);
        return;
    }
    if (productId == 0) {
        emit productActiveSet(opRequestId, AppError { AppErrorCategory::Validation, AppErrorCode::InvalidProduct, QStringLiteral("产品ID无效") });
        return;
    }
    // 设置产品状态,结果由仓库信号转发
    repository_->setProductActive(productId, active, buildAuditContext(), opRequestId);
}
// 编码查重结果,继续创建/更新流程
void ProductService::onProductFound(
    QUuid opRequestId,
    const ProductOperationResult& result)
{
    // 创建流程:编码查重后继续创建
    if (auto it = pendingCreateFinds_.find(opRequestId); it != pendingCreateFinds_.end()) {
        const Product product = it.value();
        pendingCreateFinds_.erase(it);
        // 如果查询失败
        if (result.error.has_value()) {
            log_.error(QStringLiteral("createProduct 查询产品编码失败: %1")
                           .arg(result.error.value().errorMessage));
            emit productCreated(opRequestId, ProductOperationResult { false, std::nullopt, result.error.value() });
            return;
        }
        // 如果已存在,创建失败
        if (result.product.has_value()) {
            log_.warning(QStringLiteral("createProduct 失败: 产品编码已存在 code=%1")
                             .arg(product.code));
            emit productCreated(opRequestId, ProductOperationResult { false, std::nullopt, AppError { AppErrorCategory::Validation, AppErrorCode::InvalidProduct, QStringLiteral("产品已存在") } });
            return;
        }
        // 不存在,创建新产品,结果由仓库信号转发
        repository_->createProduct(product, buildAuditContext(), opRequestId);
        return;
    }
    // 更新流程:编码查重后继续更新
    if (auto it = pendingUpdateFinds_.find(opRequestId); it != pendingUpdateFinds_.end()) {
        const Product product = it.value();
        pendingUpdateFinds_.erase(it);
        // 如果查询失败
        if (result.error.has_value()) {
            log_.error(QStringLiteral("updateProduct 查询产品编码失败: %1")
                           .arg(result.error.value().errorMessage));
            emit productUpdated(opRequestId, ProductOperationResult { false, std::nullopt, result.error.value() });
            return;
        }
        // 如果已存在且编码不同(不是自己),更新失败
        if (result.product.has_value() && result.product.value().id != product.id) {
            log_.warning(QStringLiteral("updateProduct 失败: 产品编码已存在 code=%1")
                             .arg(product.code));
            emit productUpdated(opRequestId, ProductOperationResult { false, std::nullopt, AppError { AppErrorCategory::Validation, AppErrorCode::InvalidProduct, QStringLiteral("产品编码已存在") } });
            return;
        }
        // 对应编码的产品不存在或是自己,更新产品,结果由仓库信号转发
        repository_->updateProduct(product, buildAuditContext(), opRequestId);
        return;
    }
    // 没有匹配的挂起流程,忽略
}
AuditContext ProductService::buildAuditContext() const noexcept
{
    const auto user = sessionManager_.currentUser();
    if (!user.has_value()) {
        return {};
    }
    return { user->userName, user->id };
}
void ProductService::setCurrentUser(const AuthenticatedUser& user)
{
    sessionManager_.setCurrentUser(user);
}
// 清除当前用户
void ProductService::clearCurrentUser()
{
    sessionManager_.clearCurrentUser();
}
// 获取当前用户
std::optional<AuthenticatedUser> ProductService::currentUser() const noexcept
{
    return sessionManager_.currentUser();
}
