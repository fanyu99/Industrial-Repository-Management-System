#include <QCoreApplication>
#include <QPointer>
#include <QtTest/QtTest>
#include <optional>
#include <memory>
#include <utility>

#include "AppError.h"
#include "AuthenticatedUser.h"
#include "FakeInboundRepository.h"
#include "InboundDto.h"
#include "InboundOrder.h"
#include "InboundService.h"
#include "PageDto.h"
#include "Permission.h"
#include "Role.h"
#include "SessionManager.h"

class TestInbound : public QObject {
    Q_OBJECT

private:
    FakeInboundRepository* repository_{nullptr};
    SessionManager sessionManager_;
    InboundService* service_;

    // 创建有效的入库订单请求
    static CreateInboundOrderRequest createValidRequest()
    {
        CreateInboundOrderRequest request;
        request.supplier = "Test Supplier";
        request.warehouseId = 1;
        request.remark = "Test Remark";

        CreateInboundOrderLineRequest line;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        request.lines.append(line);

        return request;
    }

    // 认证用户
    void authenticateUser(Role role = Role::Admin)
    {
        AuthenticatedUser user;
        user.id = 1;
        user.userName = "testuser";
        user.realName = "Test User";
        user.role = role;
        sessionManager_.startSession(user);
    }

    // 结束会话
    void logout()
    {
        sessionManager_.endSession();
    }

private slots:
    void init()
    {
        repository_ = new FakeInboundRepository();
        service_ = new InboundService(std::unique_ptr<FakeInboundRepository>(repository_), sessionManager_);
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
        InboundOperationResult result;

        service_->createDraft(
            createValidRequest(),
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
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
        // 注意：根据Permission.h，所有角色（Admin、Manager、Operator）都有CreateInboundOrders权限
        // 因此无法在现有权限模型下直接测试此场景
        // 此测试保留作为未来权限模型扩展时的测试用例
        QSKIP("当前权限模型中所有角色都有CreateInboundOrders权限");
    }

    void createDraft_InvalidWarehouse_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        InboundOperationResult result;

        CreateInboundOrderRequest request = createValidRequest();
        request.warehouseId = 0; // 无效仓库ID

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_EmptyLines_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        InboundOperationResult result;

        CreateInboundOrderRequest request;
        request.supplier = "Test Supplier";
        request.warehouseId = 1;
        request.lines.clear(); // 空订单行

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_InvalidProductId_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        InboundOperationResult result;

        CreateInboundOrderRequest request = createValidRequest();
        request.lines[0].productId = 0; // 无效产品ID

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_InvalidQuantity_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        InboundOperationResult result;

        CreateInboundOrderRequest request = createValidRequest();
        request.lines[0].quantity = 0; // 无效数量

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_InvalidUnitPrice_ReturnsInvalidInput()
    {
        authenticateUser();

        bool callbackCalled = false;
        InboundOperationResult result;

        CreateInboundOrderRequest request = createValidRequest();
        request.lines[0].unitPrice = -1.0; // 无效单价

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
        QVERIFY(!result.order.has_value());
    }

    void createDraft_Success_ReturnsDraftOrder()
    {
        authenticateUser();

        bool callbackCalled = false;
        InboundOperationResult result;

        CreateInboundOrderRequest request = createValidRequest();

        service_->createDraft(
            request,
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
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
        QCOMPARE(order.status, InboundOrderStatus::Draft);
        QCOMPARE(order.supplier, request.supplier);
        QCOMPARE(order.warehouseId, request.warehouseId);
        QCOMPARE(order.operatorId, 1u);
        QCOMPARE(order.lines.size(), 1);
        QCOMPARE(order.lines[0].productId, request.lines[0].productId);
        QCOMPARE(order.lines[0].quantity, request.lines[0].quantity);
        QCOMPARE(order.lines[0].unitPrice, request.lines[0].unitPrice);
        QCOMPARE(order.lines[0].orderId, order.id);

        // 验证订单已保存到仓库
        QCOMPARE(repository_->orders.size(), 1);
        QCOMPARE(repository_->orders[0].id, order.id);

        // 验证Service传递给Repository的原始订单（Service不负责生成ID和订单号）
        QVERIFY(repository_->lastCreateDraftOrder.has_value());
        const auto& rawOrder = repository_->lastCreateDraftOrder.value();
        QCOMPARE(rawOrder.id, 0u);
        QVERIFY(rawOrder.orderNo.isEmpty());
        QCOMPARE(rawOrder.status, InboundOrderStatus::Draft);
        QCOMPARE(rawOrder.operatorId, 1u);
        QCOMPARE(rawOrder.warehouseId, request.warehouseId);
        QCOMPARE(rawOrder.supplier, request.supplier);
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
        InboundOperationResult result;

        service_->createDraft(
            createValidRequest(),
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingCreateDraft());

        // 模拟Repository返回success=true但没有订单
        repository_->completePendingCreateDraft(
            InboundOperationResult { true, std::nullopt, std::nullopt });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
    }

    void createDraft_RepositoryReturnsOrderWithWrongStatus()
    {
        authenticateUser();
        repository_->deferCreateDraft = true;

        bool callbackCalled = false;
        InboundOperationResult result;

        service_->createDraft(
            createValidRequest(),
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingCreateDraft());

        // 模拟Repository返回状态错误的订单（非Draft状态）
        InboundOrder badOrder;
        badOrder.id = 1;
        badOrder.orderNo = "INB-20260807-000001";
        badOrder.supplier = "Test Supplier";
        badOrder.warehouseId = 1;
        badOrder.operatorId = 1;
        badOrder.status = InboundOrderStatus::Confirmed;
        badOrder.lines.append(InboundOrderLine { 1, 1, 1, 10, 100.0 });

        repository_->completePendingCreateDraft(
            InboundOperationResult { true, badOrder, std::nullopt });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
    }

    void createDraft_RepositoryReturnsOrderWithEmptyOrderNo()
    {
        authenticateUser();
        repository_->deferCreateDraft = true;

        bool callbackCalled = false;
        InboundOperationResult result;

        service_->createDraft(
            createValidRequest(),
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingCreateDraft());

        // 模拟Repository返回订单号为空的订单
        InboundOrder badOrder;
        badOrder.id = 1;
        badOrder.orderNo = "";
        badOrder.supplier = "Test Supplier";
        badOrder.warehouseId = 1;
        badOrder.operatorId = 1;
        badOrder.status = InboundOrderStatus::Draft;
        badOrder.lines.append(InboundOrderLine { 1, 1, 1, 10, 100.0 });

        repository_->completePendingCreateDraft(
            InboundOperationResult { true, badOrder, std::nullopt });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
    }

    void createDraft_RepositoryReturnsOrderWithLineOrderIdMismatch()
    {
        authenticateUser();
        repository_->deferCreateDraft = true;

        bool callbackCalled = false;
        InboundOperationResult result;

        service_->createDraft(
            createValidRequest(),
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingCreateDraft());

        // 模拟Repository返回订单行orderId与订单id不一致的订单
        InboundOrder badOrder;
        badOrder.id = 1;
        badOrder.orderNo = "INB-20260807-000001";
        badOrder.supplier = "Test Supplier";
        badOrder.warehouseId = 1;
        badOrder.operatorId = 1;
        badOrder.status = InboundOrderStatus::Draft;
        InboundOrderLine line;
        line.id = 1;
        line.orderId = 999;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        badOrder.lines.append(line);

        repository_->completePendingCreateDraft(
            InboundOperationResult { true, badOrder, std::nullopt });

        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
    }

    // ========== confirmOrder 测试 ==========

    void confirm_NotAuthenticated_ReturnsError()
    {
        QVERIFY(!sessionManager_.isAuthenticated());

        bool callbackCalled = false;
        InboundOperationResult result;

        service_->confirmOrder(
            1,
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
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
        // Operator没有ConfirmInboundOrders权限（只有Admin和Manager有）
        authenticateUser(Role::Operator);

        bool callbackCalled = false;
        InboundOperationResult result;

        service_->confirmOrder(
            1,
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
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
        InboundOperationResult result;

        service_->confirmOrder(
            0, // 无效订单ID
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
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

        // 先创建一个草稿订单（创建人 operatorId = 1）
        CreateInboundOrderRequest request = createValidRequest();
        InboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const InboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        QVERIFY(createResult.order.has_value());
        QCOMPARE(createResult.order.value().operatorId, 1u);

        const quint32 orderId = createResult.order.value().id;

        // 切换为另一个用户进行确认（确认人 operatorId = 2）
        logout();
        AuthenticatedUser confirmer;
        confirmer.id = 2;
        confirmer.userName = "confirmer";
        confirmer.realName = "Confirmer User";
        confirmer.role = Role::Admin;
        sessionManager_.startSession(confirmer);

        // 确认订单
        bool confirmCallbackCalled = false;
        InboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const InboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(confirmResult.success);
        QVERIFY(!confirmResult.error.has_value());
        QVERIFY(confirmResult.order.has_value());

        const auto& confirmedOrder = confirmResult.order.value();
        QCOMPARE(confirmedOrder.id, orderId);
        QCOMPARE(confirmedOrder.status, InboundOrderStatus::Confirmed);
        QVERIFY(confirmedOrder.confirmedAt.has_value());
        // 确认后 operatorId 应为最近操作人（确认人）的 ID
        QCOMPARE(confirmedOrder.operatorId, 2u);

        // 验证Repository接收到的确认参数
        QVERIFY(repository_->lastConfirmOrderId.has_value());
        QCOMPARE(repository_->lastConfirmOrderId.value(), orderId);
        QVERIFY(repository_->lastConfirmOperatorId.has_value());
        QCOMPARE(repository_->lastConfirmOperatorId.value(), 2u);
    }

    // ========== confirmOrder 防御能力测试 ==========

    void confirm_RepositoryReturnsSuccessButNoOrder()
    {
        authenticateUser();

        // 先创建一个草稿订单
        CreateInboundOrderRequest request = createValidRequest();
        InboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const InboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        const quint32 orderId = createResult.order.value().id;

        // 设置延迟确认
        repository_->deferConfirmOrder = true;

        bool confirmCallbackCalled = false;
        InboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const InboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(repository_->hasPendingConfirmOrder());

        // 模拟Repository返回success=true但没有订单
        repository_->completePendingConfirmOrder(
            InboundOperationResult { true, std::nullopt, std::nullopt });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(!confirmResult.success);
        QVERIFY(confirmResult.error.has_value());
        QCOMPARE(confirmResult.error->code, AppErrorCode::InvalidInboundOrder);
    }

    void confirm_RepositoryReturnsOrderWithWrongStatus()
    {
        authenticateUser();

        // 先创建一个草稿订单
        CreateInboundOrderRequest request = createValidRequest();
        InboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const InboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        const quint32 orderId = createResult.order.value().id;

        // 设置延迟确认
        repository_->deferConfirmOrder = true;

        bool confirmCallbackCalled = false;
        InboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const InboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(repository_->hasPendingConfirmOrder());

        // 模拟Repository返回状态错误的订单（非Confirmed状态）
        InboundOrder badOrder;
        badOrder.id = orderId;
        badOrder.orderNo = "INB-20260807-000001";
        badOrder.supplier = "Test Supplier";
        badOrder.warehouseId = 1;
        badOrder.operatorId = 1;
        badOrder.status = InboundOrderStatus::Draft;
        badOrder.confirmedAt = QDateTime::currentDateTime();
        badOrder.lines.append(InboundOrderLine { 1, orderId, 1, 10, 100.0 });

        repository_->completePendingConfirmOrder(
            InboundOperationResult { true, badOrder, std::nullopt });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(!confirmResult.success);
        QVERIFY(confirmResult.error.has_value());
        QCOMPARE(confirmResult.error->code, AppErrorCode::InvalidInboundOrder);
    }

    void confirm_RepositoryReturnsOrderWithoutConfirmedAt()
    {
        authenticateUser();

        // 先创建一个草稿订单
        CreateInboundOrderRequest request = createValidRequest();
        InboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const InboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        const quint32 orderId = createResult.order.value().id;

        // 设置延迟确认
        repository_->deferConfirmOrder = true;

        bool confirmCallbackCalled = false;
        InboundOperationResult confirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&confirmCallbackCalled, &confirmResult](const InboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(repository_->hasPendingConfirmOrder());

        // 模拟Repository返回没有confirmedAt的已确认订单
        InboundOrder badOrder;
        badOrder.id = orderId;
        badOrder.orderNo = "INB-20260807-000001";
        badOrder.supplier = "Test Supplier";
        badOrder.warehouseId = 1;
        badOrder.operatorId = 1;
        badOrder.status = InboundOrderStatus::Confirmed;
        badOrder.confirmedAt = std::nullopt;
        badOrder.lines.append(InboundOrderLine { 1, orderId, 1, 10, 100.0 });

        repository_->completePendingConfirmOrder(
            InboundOperationResult { true, badOrder, std::nullopt });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(!confirmResult.success);
        QVERIFY(confirmResult.error.has_value());
        QCOMPARE(confirmResult.error->code, AppErrorCode::InvalidInboundOrder);
    }

    void confirm_AlreadyConfirmed_PropagatesRepositoryError()
    {
        authenticateUser();

        // 先创建并确认一个订单
        CreateInboundOrderRequest request = createValidRequest();
        InboundOperationResult createResult;
        bool createCallbackCalled = false;

        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const InboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        const quint32 orderId = createResult.order.value().id;

        // 第一次确认（成功）
        InboundOperationResult firstConfirmResult;
        bool firstConfirmCallbackCalled = false;

        service_->confirmOrder(
            orderId,
            this,
            [&firstConfirmCallbackCalled, &firstConfirmResult](const InboundOperationResult& res) {
                firstConfirmCallbackCalled = true;
                firstConfirmResult = res;
            });

        QVERIFY(firstConfirmCallbackCalled);
        QVERIFY(firstConfirmResult.success);

        // 第二次确认（应该失败，因为订单已确认）
        bool secondConfirmCallbackCalled = false;
        InboundOperationResult secondConfirmResult;

        service_->confirmOrder(
            orderId,
            this,
            [&secondConfirmCallbackCalled, &secondConfirmResult](const InboundOperationResult& res) {
                secondConfirmCallbackCalled = true;
                secondConfirmResult = res;
            });

        QVERIFY(secondConfirmCallbackCalled);
        QVERIFY(!secondConfirmResult.success);
        QVERIFY(secondConfirmResult.error.has_value());
        // 应该返回仓库错误（订单状态不允许确认）
        QCOMPARE(secondConfirmResult.error->code, AppErrorCode::InvalidInboundOrder);
    }

    // ========== listOrders 测试 ==========

    void listOrders_NotAuthenticated_ReturnsError()
    {
        QVERIFY(!sessionManager_.isAuthenticated());

        bool callbackCalled = false;
        InboundPageResult result;

        InboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;

        service_->listOrders(
            filter,
            pageRequest,
            this,
            [&callbackCalled, &result](const InboundPageResult& res) {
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
        InboundPageResult result;

        InboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 0; // 无效页码
        pageRequest.pageSize = 10;

        service_->listOrders(
            filter,
            pageRequest,
            this,
            [&callbackCalled, &result](const InboundPageResult& res) {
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

        // 先创建一些订单
        for (int i = 0; i < 3; ++i) {
            CreateInboundOrderRequest request = createValidRequest();
            request.supplier = QString("Supplier %1").arg(i + 1);

            bool callbackCalled = false;

            service_->createDraft(
                request,
                this,
                [&callbackCalled](const InboundOperationResult&) {
                    callbackCalled = true;
                });

            QVERIFY(callbackCalled);
        }

        QCOMPARE(repository_->orders.size(), 3);

        // 查询订单列表
        bool callbackCalled = false;
        InboundPageResult result;

        InboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;

        service_->listOrders(
            filter,
            pageRequest,
            this,
            [&callbackCalled, &result](const InboundPageResult& res) {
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

        // 创建一个临时owner
        QObject* tempOwner = new QObject();

        bool callbackCalled = false;

        // 设置延迟创建，模拟异步操作
        repository_->deferCreateDraft = true;

        service_->createDraft(
            createValidRequest(),
            tempOwner,
            [&callbackCalled](const InboundOperationResult&) {
                callbackCalled = true;
            });

        // 验证有挂起的操作
        QVERIFY(repository_->hasPendingCreateDraft());

        // 销毁owner
        delete tempOwner;

        // 完成挂起的操作
        repository_->completePendingCreateDraftSuccess();

        // 回调不应该被调用，因为owner已销毁
        QVERIFY(!callbackCalled);
    }

    // ========== getOrderDetail 测试==========

    void getOrderDetail_NotAuthenticated_ReturnsError()
    {
        // Arrange：未认证状态
        sessionManager_.endSession();
        QVERIFY(!sessionManager_.isAuthenticated());

        bool callbackCalled = false;
        InboundOrderDetailResult result;

        // Act：调用 getOrderDetail()
        service_->getOrderDetail(
            1,
            this,
            [&callbackCalled, &result](const InboundOrderDetailResult& res) {
                callbackCalled = true;
                result = res;
            });

        // Assert：检查 callback、success、error 和 DTO
        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::NotAuthenticated);
        QCOMPARE(result.error->category, AppErrorCategory::Auth);
        QVERIFY(!result.orderDetail.has_value());
    }

    void getOrderDetail_InvalidId_ReturnsInvalidInput()
    {
        // Arrange：已认证，但 id=0
        authenticateUser();

        bool callbackCalled = false;
        InboundOrderDetailResult result;

        // Act
        service_->getOrderDetail(
            0,
            this,
            [&callbackCalled, &result](const InboundOrderDetailResult& res) {
                callbackCalled = true;
                result = res;
            });

        // Assert
        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInput);
        QCOMPARE(result.error->category, AppErrorCategory::Validation);
        QVERIFY(!result.orderDetail.has_value());
    }

    void getOrderDetail_OrderNotFound_PropagatesError()
    {
        // Arrange：已认证，仓库中无对应订单
        authenticateUser();

        bool callbackCalled = false;
        InboundOrderDetailResult result;

        // Act：查询不存在的 id
        service_->getOrderDetail(
            999,
            this,
            [&callbackCalled, &result](const InboundOrderDetailResult& res) {
                callbackCalled = true;
                result = res;
            });

        // Assert：仓库返回 InboundOrderNotFound，Service 透传
        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InboundOrderNotFound);
        QCOMPARE(result.error->category, AppErrorCategory::Database);
        QVERIFY(!result.orderDetail.has_value());
    }

    void getOrderDetail_RepositoryFailure_PropagatesError()
    {
        // Arrange：已认证，设置仓库错误注入
        authenticateUser();
        repository_->nextDetailError = AppError::repositoryFailure(
            QStringLiteral("模拟数据库连接失败"));

        bool callbackCalled = false;
        InboundOrderDetailResult result;

        // Act
        service_->getOrderDetail(
            1,
            this,
            [&callbackCalled, &result](const InboundOrderDetailResult& res) {
                callbackCalled = true;
                result = res;
            });

        // Assert：Service 透传仓库失败错误
        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::RepositoryFailure);
        QCOMPARE(result.error->category, AppErrorCategory::Database);
        QVERIFY(!result.orderDetail.has_value());
    }

    void getOrderDetail_EmptyDetail_ReturnsInvalidInboundOrder()
    {
        // Arrange：已认证，延迟模式，仓库返回成功但 detailLines 为空
        authenticateUser();
        repository_->deferGetOrderDetail = true;

        bool callbackCalled = false;
        InboundOrderDetailResult result;

        service_->getOrderDetail(
            1,
            this,
            [&callbackCalled, &result](const InboundOrderDetailResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingGetOrderDetail());

        // 构造一个 detailLines 为空的 DTO（其余字段合法）
        InboundOrderDetailDto detail;
        detail.id = 1;
        detail.orderNo = QStringLiteral("INB-20260816-000001");
        detail.supplier = QStringLiteral("Test Supplier");
        detail.status = InboundOrderStatus::Draft;
        detail.operatorId = 1;
        detail.operatorName = QStringLiteral("Test User");
        detail.warehouseId = 1;
        detail.warehouseName = QStringLiteral("Test Warehouse");
        detail.remark = QString();
        detail.lineCount = 0;
        detail.totalQuantity = 0;
        detail.totalAmount = 0.0;
        detail.createdAt = QDateTime::currentDateTime();
        detail.updatedAt = QDateTime::currentDateTime();
        detail.confirmedAt = std::nullopt;

        // Act：完成挂起操作
        repository_->completePendingGetOrderDetail(
            InboundOrderDetailResult { true, detail, std::nullopt });

        // Assert：Service 校验到 detailLines 为空，返回 InvalidInboundOrder
        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
        QVERIFY(!result.orderDetail.has_value());
    }

    void getOrderDetail_InvalidHeader_ReturnsInvalidInboundOrder()
    {
        // Arrange：已认证，延迟模式，仓库返回成功但 header 字段无效（id=0）
        authenticateUser();
        repository_->deferGetOrderDetail = true;

        bool callbackCalled = false;
        InboundOrderDetailResult result;

        service_->getOrderDetail(
            1,
            this,
            [&callbackCalled, &result](const InboundOrderDetailResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingGetOrderDetail());

        // 构造一个 id=0 的无效 DTO
        InboundOrderDetailDto detail;
        detail.id = 0;
        detail.orderNo = QStringLiteral("INB-20260816-000001");
        detail.supplier = QStringLiteral("Test Supplier");
        detail.status = InboundOrderStatus::Draft;
        detail.operatorId = 1;
        detail.operatorName = QStringLiteral("Test User");
        detail.warehouseId = 1;
        detail.warehouseName = QStringLiteral("Test Warehouse");
        detail.lineCount = 1;
        detail.totalQuantity = 10;
        detail.totalAmount = 100.0;
        detail.createdAt = QDateTime::currentDateTime();
        detail.updatedAt = QDateTime::currentDateTime();
        detail.confirmedAt = std::nullopt;

        InboundOrderDetailLineDto line;
        line.productId = 1;
        line.productCode = QStringLiteral("P001");
        line.productName = QStringLiteral("Product A");
        line.quantity = 10;
        line.unitPrice = 10.0;
        line.subtotal = 100.0;
        detail.detailLines.append(line);

        // Act
        repository_->completePendingGetOrderDetail(
            InboundOrderDetailResult { true, detail, std::nullopt });

        // Assert：Service 校验到 header 无效，返回 InvalidInboundOrder
        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
        QVERIFY(!result.orderDetail.has_value());
    }

    void getOrderDetail_InvalidLine_ReturnsInvalidInboundOrder()
    {
        // Arrange：已认证，延迟模式，仓库返回成功但行字段无效（productId=0）
        authenticateUser();
        repository_->deferGetOrderDetail = true;

        bool callbackCalled = false;
        InboundOrderDetailResult result;

        service_->getOrderDetail(
            1,
            this,
            [&callbackCalled, &result](const InboundOrderDetailResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingGetOrderDetail());

        // 构造 header 合法但行无效的 DTO
        InboundOrderDetailDto detail;
        detail.id = 1;
        detail.orderNo = QStringLiteral("INB-20260816-000001");
        detail.supplier = QStringLiteral("Test Supplier");
        detail.status = InboundOrderStatus::Draft;
        detail.operatorId = 1;
        detail.operatorName = QStringLiteral("Test User");
        detail.warehouseId = 1;
        detail.warehouseName = QStringLiteral("Test Warehouse");
        detail.lineCount = 1;
        detail.totalQuantity = 10;
        detail.totalAmount = 100.0;
        detail.createdAt = QDateTime::currentDateTime();
        detail.updatedAt = QDateTime::currentDateTime();
        detail.confirmedAt = std::nullopt;

        InboundOrderDetailLineDto line;
        line.productId = 0;
        line.productCode = QStringLiteral("P001");
        line.productName = QStringLiteral("Product A");
        line.quantity = 10;
        line.unitPrice = 10.0;
        line.subtotal = 100.0;
        detail.detailLines.append(line);

        // Act
        repository_->completePendingGetOrderDetail(
            InboundOrderDetailResult { true, detail, std::nullopt });

        // Assert：Service 校验到行无效，返回 InvalidInboundOrder
        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
        QVERIFY(!result.orderDetail.has_value());
    }

    void getOrderDetail_SummaryMismatch_ReturnsInvalidInboundOrder()
    {
        // Arrange：已认证，延迟模式，仓库返回成功但汇总数据不匹配
        authenticateUser();
        repository_->deferGetOrderDetail = true;

        bool callbackCalled = false;
        InboundOrderDetailResult result;

        service_->getOrderDetail(
            1,
            this,
            [&callbackCalled, &result](const InboundOrderDetailResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY(repository_->hasPendingGetOrderDetail());

        // 构造 header 和行都合法，但 lineCount 与实际行数不一致的 DTO
        InboundOrderDetailDto detail;
        detail.id = 1;
        detail.orderNo = QStringLiteral("INB-20260816-000001");
        detail.supplier = QStringLiteral("Test Supplier");
        detail.status = InboundOrderStatus::Draft;
        detail.operatorId = 1;
        detail.operatorName = QStringLiteral("Test User");
        detail.warehouseId = 1;
        detail.warehouseName = QStringLiteral("Test Warehouse");
        detail.lineCount = 3;
        detail.totalQuantity = 15;
        detail.totalAmount = 250.0;
        detail.createdAt = QDateTime::currentDateTime();
        detail.updatedAt = QDateTime::currentDateTime();
        detail.confirmedAt = std::nullopt;

        InboundOrderDetailLineDto line1;
        line1.productId = 1;
        line1.productCode = QStringLiteral("P001");
        line1.productName = QStringLiteral("Product A");
        line1.quantity = 5;
        line1.unitPrice = 10.0;
        line1.subtotal = 50.0;
        detail.detailLines.append(line1);

        InboundOrderDetailLineDto line2;
        line2.productId = 2;
        line2.productCode = QStringLiteral("P002");
        line2.productName = QStringLiteral("Product B");
        line2.quantity = 10;
        line2.unitPrice = 20.0;
        line2.subtotal = 200.0;
        detail.detailLines.append(line2);

        // Act
        repository_->completePendingGetOrderDetail(
            InboundOrderDetailResult { true, detail, std::nullopt });

        // Assert：Service 校验到 lineCount(3) != 实际行数(2)，返回 InvalidInboundOrder
        QVERIFY(callbackCalled);
        QVERIFY(!result.success);
        QVERIFY(result.error.has_value());
        QCOMPARE(result.error->code, AppErrorCode::InvalidInboundOrder);
        QVERIFY(!result.orderDetail.has_value());
    }

    void getOrderDetail_DraftSuccess_ReturnsDetail()
    {
        // Arrange：已认证，创建含 2 行的草稿订单
        authenticateUser();

        repository_->operatorNames[1] = QStringLiteral("Test User");
        repository_->warehouseNames[1] = QStringLiteral("Test Warehouse");
        repository_->productCodes[1] = QStringLiteral("P001");
        repository_->productNames[1] = QStringLiteral("Product A");
        repository_->productCodes[2] = QStringLiteral("P002");
        repository_->productNames[2] = QStringLiteral("Product B");

        CreateInboundOrderRequest request;
        request.supplier = QStringLiteral("Test Supplier");
        request.warehouseId = 1;
        request.remark = QStringLiteral("Test Remark");

        CreateInboundOrderLineRequest line1;
        line1.productId = 1;
        line1.quantity = 5;
        line1.unitPrice = 10.0;
        request.lines.append(line1);

        CreateInboundOrderLineRequest line2;
        line2.productId = 2;
        line2.quantity = 10;
        line2.unitPrice = 20.0;
        request.lines.append(line2);

        InboundOperationResult createResult;
        bool createCallbackCalled = false;
        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const InboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        const quint32 expectedId = createResult.order.value().id;
        const double expectedAmount = 5 * 10.0 + 10 * 20.0;

        bool callbackCalled = false;
        InboundOrderDetailResult result;

        // Act
        service_->getOrderDetail(
            expectedId,
            this,
            [&callbackCalled, &result](const InboundOrderDetailResult& res) {
                callbackCalled = true;
                result = res;
            });

        // Assert：检查具体字段
        QVERIFY(callbackCalled);
        QVERIFY(result.success);
        QVERIFY(!result.error.has_value());
        QVERIFY(result.orderDetail.has_value());
        QCOMPARE(result.orderDetail->id, expectedId);
        QCOMPARE(result.orderDetail->detailLines.size(), 2);
        QCOMPARE(result.orderDetail->lineCount, 2);
        QCOMPARE(result.orderDetail->totalQuantity, 15);
        QVERIFY(qFuzzyCompare(result.orderDetail->totalAmount + 1.0,
            expectedAmount + 1.0));
        QCOMPARE(result.orderDetail->status, InboundOrderStatus::Draft);
        QCOMPARE(result.orderDetail->supplier, QStringLiteral("Test Supplier"));
        QVERIFY(!result.orderDetail->confirmedAt.has_value());
    }

    void getOrderDetail_ConfirmedSuccess_ReturnsDetail()
    {
        // Arrange：已认证，创建并确认含 2 行的订单
        authenticateUser();

        repository_->operatorNames[1] = QStringLiteral("Test User");
        repository_->warehouseNames[1] = QStringLiteral("Test Warehouse");
        repository_->productCodes[1] = QStringLiteral("P001");
        repository_->productNames[1] = QStringLiteral("Product A");
        repository_->productCodes[2] = QStringLiteral("P002");
        repository_->productNames[2] = QStringLiteral("Product B");

        CreateInboundOrderRequest request;
        request.supplier = QStringLiteral("Test Supplier");
        request.warehouseId = 1;
        request.remark = QStringLiteral("Test Remark");

        CreateInboundOrderLineRequest line1;
        line1.productId = 1;
        line1.quantity = 5;
        line1.unitPrice = 10.0;
        request.lines.append(line1);

        CreateInboundOrderLineRequest line2;
        line2.productId = 2;
        line2.quantity = 10;
        line2.unitPrice = 20.0;
        request.lines.append(line2);

        InboundOperationResult createResult;
        bool createCallbackCalled = false;
        service_->createDraft(
            request,
            this,
            [&createCallbackCalled, &createResult](const InboundOperationResult& res) {
                createCallbackCalled = true;
                createResult = res;
            });

        QVERIFY(createCallbackCalled);
        QVERIFY(createResult.success);
        const quint32 expectedId = createResult.order.value().id;

        // 确认订单
        InboundOperationResult confirmResult;
        bool confirmCallbackCalled = false;
        service_->confirmOrder(
            expectedId,
            this,
            [&confirmCallbackCalled, &confirmResult](const InboundOperationResult& res) {
                confirmCallbackCalled = true;
                confirmResult = res;
            });

        QVERIFY(confirmCallbackCalled);
        QVERIFY(confirmResult.success);

        const double expectedAmount = 5 * 10.0 + 10 * 20.0;

        bool callbackCalled = false;
        InboundOrderDetailResult result;

        // Act
        service_->getOrderDetail(
            expectedId,
            this,
            [&callbackCalled, &result](const InboundOrderDetailResult& res) {
                callbackCalled = true;
                result = res;
            });

        // Assert：检查具体字段
        QVERIFY(callbackCalled);
        QVERIFY(result.success);
        QVERIFY(!result.error.has_value());
        QVERIFY(result.orderDetail.has_value());
        QCOMPARE(result.orderDetail->id, expectedId);
        QCOMPARE(result.orderDetail->detailLines.size(), 2);
        QCOMPARE(result.orderDetail->lineCount, 2);
        QCOMPARE(result.orderDetail->totalQuantity, 15);
        QVERIFY(qFuzzyCompare(result.orderDetail->totalAmount + 1.0,
            expectedAmount + 1.0));
        QCOMPARE(result.orderDetail->status, InboundOrderStatus::Confirmed);
        QVERIFY(result.orderDetail->confirmedAt.has_value());
    }

    void getOrderDetail_OwnerDestroyed_ShouldNotCallback()
    {
        // Arrange：已认证，延迟模式
        authenticateUser();

        QObject* tempOwner = new QObject();
        bool callbackCalled = false;

        repository_->deferGetOrderDetail = true;

        // Act
        service_->getOrderDetail(
            1,
            tempOwner,
            [&callbackCalled](const InboundOrderDetailResult&) {
                callbackCalled = true;
            });

        QVERIFY(repository_->hasPendingGetOrderDetail());

        // 销毁 owner
        delete tempOwner;

        // 完成挂起操作
        repository_->completePendingGetOrderDetailSuccess();

        // Assert：回调不应被调用
        QVERIFY(!callbackCalled);
    }
};

QTEST_MAIN(TestInbound)
#include "test_inbound.moc"