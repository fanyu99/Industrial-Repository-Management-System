#include "AppError.h"
#include "AuthenticatedUser.h"
#include "FakeProductRepository.h"
#include "PageDto.h"
#include "Permission.h"
#include "ProductDto.h"
#include "ProductService.h"
#include "Role.h"
#include "SessionManager.h"
#include "product.h"

#include <QCoreApplication>
#include <QObject>
#include <QTimer>
#include <QtTest/QTest>
#include <memory>
#include <utility>

class TestProductService : public QObject {
    Q_OBJECT

private:
    FakeProductRepository* repository_{nullptr};
    SessionManager sessionManager_;
    ProductService* service_;

    void loginAs(Role role)
    {
        AuthenticatedUser user;
        user.id = 1;
        user.userName = "testuser";
        user.realName = "Test User";
        user.role = role;
        sessionManager_.startSession(user);
    }

    void logout()
    {
        sessionManager_.endSession();
    }

    Product makeProduct(const QString& code = "P001", const QString& name = "Product1")
    {
        Product p;
        p.code = code;
        p.name = name;
        p.categoryId = 1;
        p.unitId = 1;
        p.specification = "Spec";
        p.safetyStock = 10;
        p.active = true;
        return p;
    }

    ProductOperationResult createProduct(const Product& product)
    {
        ProductOperationResult result { false, std::nullopt, std::nullopt };
        service_->createProduct(product, this, [&](const ProductOperationResult& r) {
            result = r;
        });
        return result;
    }

    ProductPageResult listProducts(const ProductFilter& filter, const PageRequest& pageRequest)
    {
        ProductPageResult result { false, {}, std::nullopt };
        service_->listProducts(filter, pageRequest, this, [&](const ProductPageResult& r) {
            result = r;
        });
        return result;
    }

    ProductOperationResult updateProduct(const Product& product)
    {
        ProductOperationResult result { false, std::nullopt, std::nullopt };
        service_->updateProduct(product, this, [&](const ProductOperationResult& r) {
            result = r;
        });
        return result;
    }

    std::optional<AppError> setProductActive(quint32 id, bool active)
    {
        std::optional<AppError> result;
        service_->setProductActive(id, active, this, [&](std::optional<AppError> error) {
            result = error;
        });
        return result;
    }

private slots:
    void initTestCase()
    {
        repository_ = new FakeProductRepository();
        service_ = new ProductService(repository_, sessionManager_);
    }

    void cleanupTestCase()
    {
        delete service_;
        service_ = nullptr;
        repository_ = nullptr;
    }

    void init()
    {
        repository_->clear();
        logout();
    }

    void cleanup()
    {
    }

    // ===== 权限测试 =====

    void listProducts_NotAuthenticated_ReturnsError()
    {
        ProductFilter filter;
        PageRequest pageRequest { 1, 10 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::NotAuthenticated);
    }

    void createProduct_NotAuthenticated_ReturnsError()
    {
        Product product = makeProduct();
        auto result = createProduct(product);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::NotAuthenticated);
    }

    void updateProduct_NotAuthenticated_ReturnsError()
    {
        Product product = makeProduct();
        product.id = 1;
        auto result = updateProduct(product);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::NotAuthenticated);
    }

    void setProductActive_NotAuthenticated_ReturnsError()
    {
        auto error = setProductActive(1, true);
        QVERIFY(error.has_value());
        QCOMPARE(error->code, AppErrorCode::NotAuthenticated);
    }

    void updateProduct_NoPermission_ReturnsPermissionDenied()
    {
        loginAs(Role::Operator);

        Product product = makeProduct();
        product.id = 1;
        auto result = updateProduct(product);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::PermissionDenied);
    }

    void setProductActive_NoPermission_ReturnsPermissionDenied()
    {
        loginAs(Role::Operator);

        auto error = setProductActive(1, true);
        QVERIFY(error.has_value());
        QCOMPARE(error->code, AppErrorCode::PermissionDenied);
    }

    // ===== 参数校验测试 =====

    void listProducts_InvalidPage_ReturnsInvalidInput()
    {
        loginAs(Role::Admin);

        ProductFilter filter;
        PageRequest pageRequest { 0, 10 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->category, AppErrorCategory::Validation);
        QCOMPARE(result.error->code, AppErrorCode::InvalidInput);
    }

    void listProducts_InvalidPageSize_ReturnsInvalidInput()
    {
        loginAs(Role::Admin);

        ProductFilter filter;
        PageRequest pageRequest { 1, -1 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->category, AppErrorCategory::Validation);
        QCOMPARE(result.error->code, AppErrorCode::InvalidInput);
    }

    void listProducts_InvalidFilter_ReturnsInvalidInput()
    {
        loginAs(Role::Admin);

        ProductFilter filter;
        filter.categoryId = 0;

        PageRequest pageRequest { 1, 10 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->category, AppErrorCategory::Validation);
        QCOMPARE(result.error->code, AppErrorCode::InvalidInput);
    }

    void setProductActive_InvalidId_ReturnsInvalidProduct()
    {
        loginAs(Role::Admin);

        auto error = setProductActive(0, true);
        QVERIFY(error.has_value());
        QCOMPARE(error->category, AppErrorCategory::Validation);
        QCOMPARE(error->code, AppErrorCode::InvalidProduct);
    }

    // ===== 创建产品测试 =====

    void createProduct_Success_ReturnsProductWithAutoGeneratedId()
    {
        loginAs(Role::Admin);

        Product product = makeProduct("NEW001", "New Product");
        product.id = 0;

        auto result = createProduct(product);
        QVERIFY(result.success);
        QVERIFY(result.product.has_value());
        QVERIFY(result.product->id > 0);
        QCOMPARE(result.product->code, product.code);
        QCOMPARE(result.product->name, product.name);
    }

    void createProduct_DuplicateCode_ReturnsValidationInvalidProduct()
    {
        loginAs(Role::Admin);

        Product existing = makeProduct("DUP001", "Existing");
        auto createResult = createProduct(existing);
        QVERIFY(createResult.success);

        Product newProduct = makeProduct("DUP001", "New");
        auto result = createProduct(newProduct);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->category, AppErrorCategory::Validation);
        QCOMPARE(result.error->code, AppErrorCode::InvalidProduct);
    }

    // ===== 查询产品测试 =====

    void listProducts_EmptyDatabase_ReturnsSuccess()
    {
        loginAs(Role::Admin);

        ProductFilter filter;
        PageRequest pageRequest { 1, 10 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(result.success);
        QVERIFY(!result.error.has_value());
        QCOMPARE(result.page.total, 0);
        QCOMPARE(result.page.items.size(), 0);
    }

    void listProducts_WithProducts_ReturnsCorrectData()
    {
        loginAs(Role::Admin);

        Product p1 = makeProduct("P001", "Product1");
        auto r1 = createProduct(p1);
        QVERIFY(r1.success);

        Product p2 = makeProduct("P002", "Product2");
        auto r2 = createProduct(p2);
        QVERIFY(r2.success);

        ProductFilter filter;
        PageRequest pageRequest { 1, 10 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(result.success);
        QCOMPARE(result.page.total, 2);
        QCOMPARE(result.page.items.size(), 2);
    }

    void listProducts_Pagination_FirstPage()
    {
        loginAs(Role::Admin);

        for (int i = 1; i <= 25; ++i) {
            Product p = makeProduct(QString("P%1").arg(i, 2, 10, QChar('0')), QString("Product%1").arg(i));
            createProduct(p);
        }

        ProductFilter filter;
        PageRequest pageRequest { 1, 10 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(result.success);
        QCOMPARE(result.page.total, 25);
        QCOMPARE(result.page.page, 1);
        QCOMPARE(result.page.pageSize, 10);
        QCOMPARE(result.page.items.size(), 10);
    }

    void listProducts_Pagination_SecondPage()
    {
        loginAs(Role::Admin);

        for (int i = 1; i <= 25; ++i) {
            Product p = makeProduct(QString("P%1").arg(i, 2, 10, QChar('0')), QString("Product%1").arg(i));
            createProduct(p);
        }

        ProductFilter filter;
        PageRequest pageRequest { 2, 10 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(result.success);
        QCOMPARE(result.page.total, 25);
        QCOMPARE(result.page.page, 2);
        QCOMPARE(result.page.items.size(), 10);
    }

    void listProducts_Pagination_LastPagePartial()
    {
        loginAs(Role::Admin);

        for (int i = 1; i <= 25; ++i) {
            Product p = makeProduct(QString("P%1").arg(i, 2, 10, QChar('0')), QString("Product%1").arg(i));
            createProduct(p);
        }

        ProductFilter filter;
        PageRequest pageRequest { 3, 10 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(result.success);
        QCOMPARE(result.page.total, 25);
        QCOMPARE(result.page.page, 3);
        QCOMPARE(result.page.items.size(), 5);
    }

    void listProducts_FilterByKeyword()
    {
        loginAs(Role::Admin);

        createProduct(makeProduct("ABC001", "Apple"));
        createProduct(makeProduct("DEF002", "Banana"));
        createProduct(makeProduct("GHI003", "Cherry"));

        ProductFilter filter;
        filter.keyword = "apple";

        PageRequest pageRequest { 1, 10 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(result.success);
        QCOMPARE(result.page.total, 1);
        QCOMPARE(result.page.items[0].name, "Apple");
    }

    void listProducts_FilterByCategory()
    {
        loginAs(Role::Admin);

        Product p1 = makeProduct("P001", "Product1");
        p1.categoryId = 1;
        createProduct(p1);

        Product p2 = makeProduct("P002", "Product2");
        p2.categoryId = 2;
        createProduct(p2);

        Product p3 = makeProduct("P003", "Product3");
        p3.categoryId = 1;
        createProduct(p3);

        ProductFilter filter;
        filter.categoryId = 1;

        PageRequest pageRequest { 1, 10 };

        auto result = listProducts(filter, pageRequest);
        QVERIFY(result.success);
        QCOMPARE(result.page.total, 2);
        QCOMPARE(result.page.items.size(), 2);
    }

    // ===== 更新产品测试 =====

    void updateProduct_Success_ReturnsUpdatedProduct()
    {
        loginAs(Role::Admin);

        Product product = makeProduct("UPD001", "Original");
        auto createResult = createProduct(product);
        QVERIFY(createResult.success);

        quint32 productId = createResult.product->id;

        Product updated = createResult.product.value();
        updated.name = "Updated Name";

        auto result = updateProduct(updated);
        QVERIFY(result.success);
        QCOMPARE(result.product->name, "Updated Name");
    }

    void updateProduct_CodeTakenByOtherProduct_ReturnsInvalidProduct()
    {
        loginAs(Role::Admin);

        Product product1 = makeProduct("CODE1", "Product1");
        auto result1 = createProduct(product1);
        QVERIFY(result1.success);

        Product product2 = makeProduct("CODE2", "Product2");
        auto result2 = createProduct(product2);
        QVERIFY(result2.success);

        quint32 id2 = result2.product->id;

        product2.id = id2;
        product2.code = "CODE1";
        auto result = updateProduct(product2);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->category, AppErrorCategory::Validation);
        QCOMPARE(result.error->code, AppErrorCode::InvalidProduct);
    }

    // ===== 设置产品状态测试 =====

    void setProductActive_DisableProduct()
    {
        loginAs(Role::Admin);

        Product product = makeProduct("ACT001", "Active Product");
        auto createResult = createProduct(product);
        QVERIFY(createResult.success);

        quint32 productId = createResult.product->id;

        auto error = setProductActive(productId, false);
        QVERIFY(!error.has_value());
    }

    void setProductActive_EnableProduct()
    {
        loginAs(Role::Admin);

        Product product = makeProduct("ACT002", "Inactive Product");
        auto createResult = createProduct(product);
        QVERIFY(createResult.success);

        quint32 productId = createResult.product->id;

        auto error = setProductActive(productId, true);
        QVERIFY(!error.has_value());
    }

    void setProductActive_ProductNotFound_ReturnsError()
    {
        loginAs(Role::Admin);

        auto error = setProductActive(99999, true);
        QVERIFY(error.has_value());
    }

    // ===== 纵向切片端到端测试 =====

    void endToEnd_CreateThenList_RefreshesCorrectly()
    {
        loginAs(Role::Admin);

        Product p1 = makeProduct("E2E001", "EndToEnd Product 1");
        auto createResult1 = createProduct(p1);
        QVERIFY(createResult1.success);

        Product p2 = makeProduct("E2E002", "EndToEnd Product 2");
        auto createResult2 = createProduct(p2);
        QVERIFY(createResult2.success);

        ProductFilter filter;
        PageRequest pageRequest { 1, 10 };

        auto listResult = listProducts(filter, pageRequest);
        QVERIFY(listResult.success);
        QCOMPARE(listResult.page.total, 2);
        QCOMPARE(listResult.page.items.size(), 2);
    }

    void endToEnd_CreateThenUpdateThenList_ReflectsChanges()
    {
        loginAs(Role::Admin);

        Product product = makeProduct("E2E003", "Original Name");
        auto createResult = createProduct(product);
        QVERIFY(createResult.success);

        Product updated = createResult.product.value();
        updated.name = "Updated Name";
        auto updateResult = updateProduct(updated);
        QVERIFY(updateResult.success);

        ProductFilter filter;
        PageRequest pageRequest { 1, 10 };

        auto listResult = listProducts(filter, pageRequest);
        QVERIFY(listResult.success);
        QCOMPARE(listResult.page.total, 1);
        QCOMPARE(listResult.page.items[0].name, "Updated Name");
    }

    void endToEnd_CreateThenDisableThenList_ReflectsStateChange()
    {
        loginAs(Role::Admin);

        Product product = makeProduct("E2E004", "Active Product");
        auto createResult = createProduct(product);
        QVERIFY(createResult.success);

        quint32 productId = createResult.product->id;

        auto error = setProductActive(productId, false);
        QVERIFY(!error.has_value());

        ProductFilter filter;
        PageRequest pageRequest { 1, 10 };

        auto listResult = listProducts(filter, pageRequest);
        QVERIFY(listResult.success);
        QCOMPARE(listResult.page.total, 1);
        QVERIFY(!listResult.page.items[0].active);
    }

    void endToEnd_ManagerRole_CanCreateAndRead()
    {
        loginAs(Role::Manager);

        ProductFilter filter;
        PageRequest pageRequest { 1, 10 };
        auto listResult = listProducts(filter, pageRequest);
        QVERIFY(listResult.success);

        Product product = makeProduct("MGR001", "Manager Product");
        auto createResult = createProduct(product);
        QVERIFY(createResult.success);

        auto listResult2 = listProducts(filter, pageRequest);
        QVERIFY(listResult2.success);
        QCOMPARE(listResult2.page.total, 1);
    }

    void endToEnd_OperatorRole_CannotWriteButCanRead()
    {
        loginAs(Role::Operator);

        ProductFilter filter;
        PageRequest pageRequest { 1, 10 };
        auto listResult = listProducts(filter, pageRequest);
        QVERIFY(listResult.success);

        Product product = makeProduct("OPR001", "Operator Product");
        auto createResult = createProduct(product);
        QVERIFY(!createResult.success);
        QVERIFY(createResult.error.has_value());
        QCOMPARE(createResult.error->code, AppErrorCode::PermissionDenied);
    }
};

QTEST_MAIN(TestProductService)
#include "test_product.moc"