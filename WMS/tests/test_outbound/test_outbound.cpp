#include <QCoreApplication>
#include <QPointer>
#include <QtTest/QtTest>
#include <optional>
#include <memory>
#include <utility>

#include "AppError.h"
#include "AuthenticatedUser.h"
#include "FakeOutboundRepository.h"
#include "OutboundDto.h"
#include "OutboundOrder.h"
#include "OutboundService.h"
#include "PageDto.h"
#include "Permission.h"
#include "Role.h"
#include "SessionManager.h"

class TestOutbound : public QObject {
    Q_OBJECT

private:
    FakeOutboundRepository* repository_{nullptr};
    SessionManager sessionManager_;
    OutboundService* service_;

    static CreateOutboundOrderRequest createValidRequest()
    {
        CreateOutboundOrderRequest request;
        request.recipient = "Test Recipient";
        request.warehouseId = 1;
        request.remark = "Test Remark";

        CreateOutboundOrderLineRequest line;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        request.lines.append(line);

        return request;
    }

    void authenticateUser(Role role = Role::Admin)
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

private slots:
    void init()
    {
        repository_ = new FakeOutboundRepository();
        service_ = new OutboundService(std::unique_ptr<FakeOutboundRepository>(repository_), sessionManager_);
    }

    void cleanup()
    {
        delete service_;
        service_ = nullptr;
        repository_ = nullptr;
        logout();
    }

    // ========== createDraft 测试 ==========

    void createDraft_NotAuthenticated_ReturnsError()
    {
        QVERIFY(!sessionManager_.isAuthenticated());

        bool callbackCalled = false;
        OutboundOperationResult result;

        service_->createDraft(
            createValidRequest(),
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::NotAuthenticated);
        QCOMPARE(result.error->category, AppErrorCategory::Auth);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_NoPermission_ReturnsPermissionDenied()
    {
        QSKIP("当前权限模型中所有角色都有CreateOutboundOrders权限");
    }

    void createDraft_InvalidWarehouse_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        OutboundOperationResult result;

        CreateOutboundOrderRequest request = createValidRequest();
        request.warehouseId = 0;

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidOutboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_EmptyLines_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        OutboundOperationResult result;

        CreateOutboundOrderRequest request;
        request.recipient = "Test Recipient";
        request.warehouseId = 1;
        request.lines.clear();

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidOutboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_InvalidProductId_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        OutboundOperationResult result;

        CreateOutboundOrderRequest request = createValidRequest();
        request.lines[0].productId = 0;

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidOutboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_InvalidQuantity_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        OutboundOperationResult result;

        CreateOutboundOrderRequest request = createValidRequest();
        request.lines[0].quantity = 0;

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidOutboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_InvalidUnitPrice_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        OutboundOperationResult result;

        CreateOutboundOrderRequest request = createValidRequest();
        request.lines[0].unitPrice = -1.0;

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidOutboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_EmptyRecipient_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        OutboundOperationResult result;

        CreateOutboundOrderRequest request = createValidRequest();
        request.recipient = "";

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidOutboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_Success_ReturnsDraftOrder()
    {
        authenticateUser();

        bool callbackCalled = false;
        OutboundOperationResult result;

        CreateOutboundOrderRequest request = createValidRequest();

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(result.success);
        QVERIFY(!result.error.has_value());
        QVERIFY(result.order.has_value());

        const auto& order = result.order.value();
        QVERIFY(order.id > 0);
        QVERIFY(!order.orderNo.isEmpty());
        QCOMPARE(order.status, OutboundOrderStatus::Draft);
        QCOMPARE(order.recipient, request.recipient);
        QCOMPARE(order.warehouseId, request.warehouseId);
        QCOMPARE(order.operatorId, 1u);
        QCOMPARE(order.lines.size(), 1);
        QCOMPARE(order.lines[0].productId, request.lines[0].productId);
        QCOMPARE(order.lines[0].quantity, request.lines[0].quantity);
        QCOMPARE(order.lines[0].unitPrice, request.lines[0].unitPrice);
        QCOMPARE(order.lines[0].orderId, order.id);

        QCOMPARE(repository_->orders.size(), 1);
        QCOMPARE(repository_->orders[0].id, order.id);

        QVERIFY(repository_->lastCreateDraftOrder.has_value());
        const auto& rawOrder = repository_->lastCreateDraftOrder.value();
        QCOMPARE(rawOrder.id, 0u);
        QVERIFY(rawOrder.orderNo.isEmpty());
        QCOMPARE(rawOrder.status, OutboundOrderStatus::Draft);
        QCOMPARE(rawOrder.operatorId, 1u);
        QCOMPARE(rawOrder.warehouseId, request.warehouseId);
        QCOMPARE(rawOrder.recipient, request.recipient);
        QCOMPARE(rawOrder.lines.size(), 1);
        QCOMPARE(rawOrder.lines[0].orderId, 0u);
        QCOMPARE(rawOrder.lines[0].productId, request.lines[0].productId);
    }

    // ========== createDraft 防御能力测试 ==========

    void createDraft_RepositoryReturnsSuccessButNoOrder()
    {
        authenticateUser();
        repository_->deferCreateDraft = true;

        bool callbackCalled = false;
        OutboundOperationResult result;

        service_->createDraft(
            createValidRequest(),
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingCreateDraft());

        repository_->completePendingCreateDraft(
            OutboundOperationResult { true, std::nullopt, std::nullopt });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidOutboundOrder);
    }

    void createDraft_RepositoryReturnsOrderWithWrongStatus()
    {
        authenticateUser();
        repository_->deferCreateDraft = true;

        bool callbackCalled = false;
        OutboundOperationResult result;

        service_->createDraft(
            createValidRequest(),
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingCreateDraft());

        OutboundOrder badOrder;
        badOrder.id = 1;
        badOrder.orderNo = "OUT-20260807-000001";
        badOrder.recipient = "Test Recipient";
        badOrder.warehouseId = 1;
        badOrder.operatorId = 1;
        badOrder.status = OutboundOrderStatus::Confirmed;
        badOrder.lines.append(OutboundOrderLine { 1, 1, 1, 10, 100.0 });

        repository_->completePendingCreateDraft(
            OutboundOperationResult { true, badOrder, std::nullopt });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidOutboundOrder);
    }

    void createDraft_RepositoryReturnsOrderWithEmptyOrderNo()
    {
        authenticateUser();
        repository_->deferCreateDraft = true;

        bool callbackCalled = false;
        OutboundOperationResult result;

        service_->createDraft(
            createValidRequest(),
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingCreateDraft());

        OutboundOrder badOrder;
        badOrder.id = 1;
        badOrder.orderNo = "";
        badOrder.recipient = "Test Recipient";
        badOrder.warehouseId = 1;
        badOrder.operatorId = 1;
        badOrder.status = OutboundOrderStatus::Draft;
        badOrder.lines.append(OutboundOrderLine { 1, 1, 1, 10, 100.0 });

        repository_->completePendingCreateDraft(
            OutboundOperationResult { true, badOrder, std::nullopt });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidOutboundOrder);
    }

    void createDraft_RepositoryReturnsOrderWithLineOrderIdMismatch()
    {
        authenticateUser();
        repository_->deferCreateDraft = true;

        bool callbackCalled = false;
        OutboundOperationResult result;

        service_->createDraft(
            createValidRequest(),
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingCreateDraft());

        OutboundOrder badOrder;
        badOrder.id = 1;
        badOrder.orderNo = "OUT-20260807-000001";
        badOrder.recipient = "Test Recipient";
        badOrder.warehouseId = 1;
        badOrder.operatorId = 1;
        badOrder.status = OutboundOrderStatus::Draft;
        OutboundOrderLine line;
        line.id = 1;
        line.orderId = 999;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        badOrder.lines.append(line);

        repository_->completePendingCreateDraft(
            OutboundOperationResult { true, badOrder, std::nullopt });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidOutboundOrder);
    }

    // ========== confirmOrder 测试 ==========

    void confirm_NotAuthenticated_ReturnsError()
    {
        QVERIFY(!sessionManager_.isAuthenticated());

        bool callbackCalled = false;
        OutboundOperationResult result;

        service_->confirmOrder(
            1,
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::NotAuthenticated);
        QCOMPARE(result.error->category, AppErrorCategory::Auth);
        QVERIFY(!result.order.has_value());
    }

    void confirm_NoPermission_ReturnsPermissionDenied()
    {
        authenticateUser(Role::Operator);

        bool callbackCalled = false;
        OutboundOperationResult result;

        service_->confirmOrder(
            1,
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::PermissionDenied);
        QCOMPARE(result.error->category, AppErrorCategory::Permission);
        QVERIFY(!result.order.has_value());
    }

    void confirm_InvalidOrderId_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        OutboundOperationResult result;

        service_->confirmOrder(
            0,
            this,
            [&callbackCalled, &result](const OutboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInput);
        QVERIFY(!result.order.has_value());
    }

    void confirm_Success_ReturnsConfirmedOrder()
    {
        authenticateUser();

        CreateOutboundOrderRequest request = createValidRequest();
        OutboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const OutboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        QVERIFY(createResult.order.has_value());
        QCOMPARE(createResult.order.value().operatorId, 1u);

        const quint32 orderId = createResult.order.value().id;

        // 为出库明细设置库存(必须足够,否则确认会因库存不足而失败)
        repository_->setStock(1, 1, 100);

        logout();
        AuthenticatedUser confirmer;
        confirmer.id = 2;
        confirmer.userName = "confirmer";
        confirmer.realName = "Confirmer User";
        confirmer.role = Role::Admin;
        sessionManager_.startSession(confirmer);

        bool confirmCallbackCalled = false;
        OutboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const OutboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(confirmResult.success);
        QVERIFY(!confirmResult.error.has_value());
        QVERIFY(confirmResult.order.has_value());

        const auto& confirmedOrder = confirmResult.order.value();
        QCOMPARE(confirmedOrder.id, orderId);
        QCOMPARE(confirmedOrder.status, OutboundOrderStatus::Confirmed);
        QVERIFY(confirmedOrder.confirmedAt.has_value());
        QCOMPARE(confirmedOrder.operatorId, 2u);

        QVERIFY(repository_->lastConfirmOrderId.has_value());
        QCOMPARE(repository_->lastConfirmOrderId.value(), orderId);
        QVERIFY(repository_->lastConfirmOperatorId.has_value());
        QCOMPARE(repository_->lastConfirmOperatorId.value(), 2u);
    }

    // ========== confirmOrder 库存扣减测试(核心:条件更新/affectedRows==0三种含义) ==========

    void confirm_StockInsufficient_ReturnsInsufficientStock()
    {
        authenticateUser();

        CreateOutboundOrderRequest request = createValidRequest();
        request.lines[0].quantity = 50;

        OutboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const OutboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        const quint32 orderId = createResult.order.value().id;

        // 设置库存仅10,但需要50 → 库存不足
        repository_->setStock(1, 1, 10);

        bool confirmCallbackCalled = false;
        OutboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const OutboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(!confirmResult.success);
        QVERIFY(confirmResult.error.has_value());
        // affectedRows==0 含义b:库存不足 → InsufficientStock
        QCOMPARE(confirmResult.error->code, AppErrorCode::InsufficientStock);
        QVERIFY(!confirmResult.order.has_value());

        // 订单状态应保持Draft(事务回滚)
        QCOMPARE(repository_->orders[0].status, OutboundOrderStatus::Draft);
    }

    void confirm_NoStockRecord_ReturnsInsufficientStock()
    {
        authenticateUser();

        CreateOutboundOrderRequest request = createValidRequest();

        OutboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const OutboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        const quint32 orderId = createResult.order.value().id;

        // 不设置任何库存 → 无库存记录

        bool confirmCallbackCalled = false;
        OutboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const OutboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(!confirmResult.success);
        QVERIFY(confirmResult.error.has_value());
        // affectedRows==0 含义a:无库存记录 → InsufficientStock(与含义b统一,仅消息区分)
        QCOMPARE(confirmResult.error->code, AppErrorCode::InsufficientStock);
        QVERIFY(!confirmResult.order.has_value());
    }

    void confirm_AlreadyConfirmed_PropagatesRepositoryError()
    {
        authenticateUser();

        CreateOutboundOrderRequest request = createValidRequest();
        OutboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const OutboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        const quint32 orderId = createResult.order.value().id;

        // 设置足够的库存
        repository_->setStock(1, 1, 100);

        // 第一次确认(成功)
        OutboundOperationResult firstConfirmResult;
        bool firstConfirmCallbackCalled = false;

        service_->confirmOrder(
            orderId,
            this,
            [&firstConfirmCallbackCalled, &firstConfirmResult](const OutboundOperationResult& res) {
                firstConfirmCallbackCalled = true;
                firstConfirmResult = res;
            });

        QVERIFY(firstConfirmCallbackCalled);
        QVERIFY(firstConfirmResult.success);

        // 第二次确认(应该失败,因为订单已确认)
        bool secondConfirmCallbackCalled = false;
        OutboundOperationResult secondConfirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&secondConfirmCallbackCalled, &secondConfirmResult](const OutboundOperationResult& res) {
                secondConfirmCallbackCalled = true;
                secondConfirmResult = res;
            });

        QVERIFY(secondConfirmCallbackCalled);
        QVERIFY(!secondConfirmResult.success);
        QVERIFY(secondConfirmResult.error.has_value());
        // affectedRows==0 含义c:订单状态不匹配 → InvalidOutboundOrder
        QCOMPARE(secondConfirmResult.error->code, AppErrorCode::InvalidOutboundOrder);
    }

    // ========== confirmOrder 多明细库存扣减测试(不支持部分出库) ==========

    void confirm_MultiLines_AllSufficient_AllDeducted()
    {
        authenticateUser();

        CreateOutboundOrderRequest request;
        request.recipient = "Test Recipient";
        request.warehouseId = 1;
        request.remark = "Multi-line test";

        CreateOutboundOrderLineRequest line1;
        line1.productId = 1;
        line1.quantity = 10;
        line1.unitPrice = 100.0;
        request.lines.append(line1);

        CreateOutboundOrderLineRequest line2;
        line2.productId = 2;
        line2.quantity = 20;
        line2.unitPrice = 200.0;
        request.lines.append(line2);

        OutboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const OutboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        const quint32 orderId = createResult.order.value().id;

        // 设置两个产品的库存都充足
        repository_->setStock(1, 1, 100);
        repository_->setStock(2, 1, 100);

        bool confirmCallbackCalled = false;
        OutboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const OutboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(confirmResult.success);
        QVERIFY(confirmResult.order.has_value());
        QCOMPARE(confirmResult.order.value().status, OutboundOrderStatus::Confirmed);

        // 验证两个产品库存都扣减了
        QCOMPARE(repository_->getStock(1, 1), 90);
        QCOMPARE(repository_->getStock(2, 1), 80);
    }

    void confirm_MultiLines_OneInsufficient_AllRolledBack()
    {
        authenticateUser();

        CreateOutboundOrderRequest request;
        request.recipient = "Test Recipient";
        request.warehouseId = 1;
        request.remark = "Multi-line partial failure";

        CreateOutboundOrderLineRequest line1;
        line1.productId = 1;
        line1.quantity = 10;
        line1.unitPrice = 100.0;
        request.lines.append(line1);

        CreateOutboundOrderLineRequest line2;
        line2.productId = 2;
        line2.quantity = 50;
        line2.unitPrice = 200.0;
        request.lines.append(line2);

        OutboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const OutboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        const quint32 orderId = createResult.order.value().id;

        // 产品1库存充足,产品2库存不足
        repository_->setStock(1, 1, 100);
        repository_->setStock(2, 1, 10);

        bool confirmCallbackCalled = false;
        OutboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const OutboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(!confirmResult.success);
        QVERIFY(confirmResult.error.has_value());
        // 任一明细库存不足,整个事务回滚
        QCOMPARE(confirmResult.error->code, AppErrorCode::InsufficientStock);

        // 订单状态应保持Draft(事务回滚)
        QCOMPARE(repository_->orders[0].status, OutboundOrderStatus::Draft);

        // 产品1的库存不应被扣减(MVP不支持部分出库)
        QCOMPARE(repository_->getStock(1, 1), 100);
        QCOMPARE(repository_->getStock(2, 1), 10);
    }

    void confirm_SameProductMultiLines_TotalExceedsStock_AllRolledBackAndStockNonNegative()
    {
        authenticateUser();

        CreateOutboundOrderRequest request;
        request.recipient = "Test Recipient";
        request.warehouseId = 1;
        request.remark = "Same product multi-line";

        CreateOutboundOrderLineRequest line1;
        line1.productId = 1;
        line1.quantity = 3;
        line1.unitPrice = 100.0;
        request.lines.append(line1);

        CreateOutboundOrderLineRequest line2;
        line2.productId = 1;
        line2.quantity = 3;
        line2.unitPrice = 100.0;
        request.lines.append(line2);

        OutboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const OutboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        const quint32 orderId = createResult.order.value().id;

        // 库存仅4,两行各需3,合计6>4,应整体回滚
        repository_->setStock(1, 1, 4);

        bool confirmCallbackCalled = false;
        OutboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const OutboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(!confirmResult.success);
        QVERIFY(confirmResult.error.has_value());
        // 第二行在运行快照中看到剩余库存1(<3),触发整体回滚
        QCOMPARE(confirmResult.error->code, AppErrorCode::InsufficientStock);

        // 订单状态应保持Draft(事务回滚)
        QCOMPARE(repository_->orders[0].status, OutboundOrderStatus::Draft);

        // 库存不变(不落任何扣减),不应为负
        QCOMPARE(repository_->getStock(1, 1), 4);
    }

    // ========== confirmOrder 防御能力测试 ==========

    void confirm_RepositoryReturnsSuccessButNoOrder()
    {
        authenticateUser();

        CreateOutboundOrderRequest request = createValidRequest();
        OutboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const OutboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        const quint32 orderId = createResult.order.value().id;

        repository_->deferConfirmOrder = true;

        bool confirmCallbackCalled = false;
        OutboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const OutboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(repository_->hasPendingConfirmOrder());

        repository_->completePendingConfirmOrder(
            OutboundOperationResult { true, std::nullopt, std::nullopt });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(!confirmResult.success);
        QVERIFY(confirmResult.error.has_value());
        QCOMPARE(confirmResult.error->code, AppErrorCode::InvalidOutboundOrder);
    }

    void confirm_RepositoryReturnsOrderWithWrongStatus()
    {
        authenticateUser();

        CreateOutboundOrderRequest request = createValidRequest();
        OutboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const OutboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        const quint32 orderId = createResult.order.value().id;

        repository_->deferConfirmOrder = true;

        bool confirmCallbackCalled = false;
        OutboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const OutboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(repository_->hasPendingConfirmOrder());

        OutboundOrder badOrder;
        badOrder.id = orderId;
        badOrder.orderNo = "OUT-20260807-000001";
        badOrder.recipient = "Test Recipient";
        badOrder.warehouseId = 1;
        badOrder.operatorId = 1;
        badOrder.status = OutboundOrderStatus::Draft;
        badOrder.confirmedAt = QDateTime::currentDateTime();
        badOrder.lines.append(OutboundOrderLine { 1, orderId, 1, 10, 100.0 });

        repository_->completePendingConfirmOrder(
            OutboundOperationResult { true, badOrder, std::nullopt });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(!confirmResult.success);
        QVERIFY(confirmResult.error.has_value());
        QCOMPARE(confirmResult.error->code, AppErrorCode::InvalidOutboundOrder);
    }

    void confirm_RepositoryReturnsOrderWithoutConfirmedAt()
    {
        authenticateUser();

        CreateOutboundOrderRequest request = createValidRequest();
        OutboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const OutboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        const quint32 orderId = createResult.order.value().id;

        repository_->deferConfirmOrder = true;

        bool confirmCallbackCalled = false;
        OutboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const OutboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(repository_->hasPendingConfirmOrder());

        OutboundOrder badOrder;
        badOrder.id = orderId;
        badOrder.orderNo = "OUT-20260807-000001";
        badOrder.recipient = "Test Recipient";
        badOrder.warehouseId = 1;
        badOrder.operatorId = 1;
        badOrder.status = OutboundOrderStatus::Confirmed;
        badOrder.confirmedAt = std::nullopt;
        badOrder.lines.append(OutboundOrderLine { 1, orderId, 1, 10, 100.0 });

        repository_->completePendingConfirmOrder(
            OutboundOperationResult { true, badOrder, std::nullopt });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(!confirmResult.success);
        QVERIFY(confirmResult.error.has_value());
        QCOMPARE(confirmResult.error->code, AppErrorCode::InvalidOutboundOrder);
    }

    // ========== listOrders 测试 ==========

    void listOrders_NotAuthenticated_ReturnsError()
    {
        QVERIFY(!sessionManager_.isAuthenticated());

        bool callbackCalled = false;
        OutboundPageResult result;

        OutboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;

        service_->listOrders(
            filter,
            pageRequest,
            this,
            [&callbackCalled, &result](const OutboundPageResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::NotAuthenticated);
        QCOMPARE(result.error->category, AppErrorCategory::Auth);
    }

    void listOrders_InvalidPage_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        OutboundPageResult result;

        OutboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 0;
        pageRequest.pageSize = 10;

        service_->listOrders(
            filter,
            pageRequest,
            this,
            [&callbackCalled, &result](const OutboundPageResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInput);
    }

    void listOrders_Success_ReturnsPage()
    {
        authenticateUser();

        for (int i = 0; i < 3; ++i) {
            CreateOutboundOrderRequest request = createValidRequest();
            request.recipient = QString("Recipient %1").arg(i + 1);

            bool callbackCalled = false;

            service_->createDraft(
                request,
                this,
                [&callbackCalled](const OutboundOperationResult&) {
                    callbackCalled = true;
                });

            QVERIFY(callbackCalled);
        }

        QCOMPARE(repository_->orders.size(), 3);

        bool callbackCalled = false;
        OutboundPageResult result;

        OutboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;

        service_->listOrders(
            filter,
            pageRequest,
            this,
            [&callbackCalled, &result](const OutboundPageResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(result.success);
        QVERIFY(!result.error.has_value());
        QCOMPARE(result.page.total, 3);
        QCOMPARE(result.page.items.size(), 3);
        QCOMPARE(result.page.page, 1);
        QCOMPARE(result.page.pageSize, 10);
    }

    // ========== ownerDestroyed 测试 ==========

    void ownerDestroyed_ShouldNotCallback()
    {
        authenticateUser();

        QObject* tempOwner = new QObject();

        bool callbackCalled = false;

        repository_->deferCreateDraft = true;

        service_->createDraft(
            createValidRequest(),
            tempOwner,
            [&callbackCalled](const OutboundOperationResult&) {
                callbackCalled = true;
            });

        QVERIFY(repository_->hasPendingCreateDraft());

        delete tempOwner;

        repository_->completePendingCreateDraftSuccess();

        QVERIFY(!callbackCalled);
    }
};

QTEST_MAIN(TestOutbound)
#include "test_outbound.moc"