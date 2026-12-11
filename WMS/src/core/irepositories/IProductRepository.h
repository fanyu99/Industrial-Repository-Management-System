// 物资仓库接口
#pragma once
#include "AppError.h"
#include "AuditLogDto.h"
#include "PageDto.h"
#include "ProductDto.h"
#include "product.h"

#include <QObject>
#include <QString>
#include <QUuid>
#include <optional>
// 操作结果
struct ProductOperationResult {
    bool success { false };
    std::optional<Product> product;
    std::optional<AppError> error;
};
// 分页结果
struct ProductPageResult {
    bool success { false };
    PageResult<ProductListItemDto> page;
    std::optional<AppError> error;
};
// 选择结果
struct ProductOptionsResult {
    bool success { false };
    QVector<ProductOptionDto> productOptions; // 产品选项
    std::optional<AppError> error;
};
class IProductRepository : public QObject {
    Q_OBJECT
public:
    explicit IProductRepository(QObject* parent = nullptr)
        : QObject(parent) {
    }
    ~IProductRepository() override = default;
    // 根据条件分页列出产品
    virtual void listProducts(
        const ProductFilter& filter,
        const PageRequest& pageRequest,
        QUuid opRequestId)
        = 0;
    // 列出所有产品选项(默认仅激活)
    virtual void listProductOptions(QUuid opRequestId, bool activeOnly = true) = 0;
    // 通过编码找物品,让ProductService检查编码唯一性
    virtual void findByCode(
        const QString& code,
        QUuid opRequestId)
        = 0;
    // 创建物品,由ProductService校验是否合法
    virtual void createProduct(
        const Product& product,
        const AuditContext& auditContext,
        QUuid opRequestId)
        = 0;
    // 更新物品,由ProductService校验是否合法与编码唯一性
    virtual void updateProduct(
        const Product& product,
        const AuditContext& auditContext,
        QUuid opRequestId)
        = 0;
    // 设置物品状态,软删除
    virtual void setProductActive(
        quint32 id,
        bool active,
        const AuditContext& auditContext,
        QUuid opRequestId)
        = 0;

signals:
    // 产品列表结果
    void productsListed(QUuid opRequestId, const ProductPageResult& result);
    // 产品选项结果
    void productOptionsLoaded(QUuid opRequestId, const ProductOptionsResult& result);
    // 产品查找结果(编码查重)
    void productFound(QUuid opRequestId, const ProductOperationResult& result);
    // 产品创建结果
    void productCreated(QUuid opRequestId, const ProductOperationResult& result);
    // 产品更新结果
    void productUpdated(QUuid opRequestId, const ProductOperationResult& result);
    // 产品状态设置结果
    void productActiveSet(QUuid opRequestId, std::optional<AppError> error);
};
