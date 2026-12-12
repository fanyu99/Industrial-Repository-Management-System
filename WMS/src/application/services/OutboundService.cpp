#include "OutboundService.h"
#include "IOutboundRepository.h"
#include <optional>
#include <utility>
OutboundService::OutboundService(IOutboundRepository* repository, SessionManager& sessionManager,
    QObject* parent)
    : QObject(parent)
    , repository_(repository)
    , sessionManager_(sessionManager)
{
    // 仓库信号转发为Service信号(带后处理)
    connect(repository_.get(), &IOutboundRepository::ordersListed, this, &OutboundService::onRepoOrdersListed);
    connect(repository_.get(), &IOutboundRepository::draftCreated, this, &OutboundService::onRepoDraftCreated);
    connect(repository_.get(), &IOutboundRepository::orderConfirmed, this, &OutboundService::onRepoOrderConfirmed);
    connect(repository_.get(), &IOutboundRepository::orderDetailLoaded, this, &OutboundService::onRepoOrderDetailLoaded);
}
AuditContext OutboundService::buildAuditContext() const noexcept
{
    const auto user = sessionManager_.currentUser();
    if (!user.has_value()) {
        return {};
    }
    return { user->userName, user->id };
}

// 是否认证
bool OutboundService::isAuthenticated() const
{
    return sessionManager_.isAuthenticated();
}

// 获取当前的用户
std::optional<AuthenticatedUser> OutboundService::currentUser() const noexcept
{
    return sessionManager_.currentUser();
}
// 校验权限
bool OutboundService::hasPermission(
    Permission permission) const noexcept
{
    return sessionManager_.hasPermission(permission);
}
// 校验是否有指定权限
std::optional<AppError> OutboundService::authorize(Permission permission) const noexcept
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
// 校验创建后的订单是否合法(用于创建订单之后)
std::optional<AppError> OutboundService::validateCreateOutboundOrder(const OutboundOrder& order) noexcept
{
    if (order.id == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("订单ID无效")
        };
    }
    if (order.status != OutboundOrderStatus::Draft) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("订单非草稿状态")
        };
    }
    if (order.orderNo.trimmed().isEmpty()) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("订单号不能为空")
        };
    }
    if (order.recipient.trimmed().isEmpty()) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("接收人不能为空")
        };
    }
    if (order.operatorId == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("操作员ID无效")
        };
    }
    if (order.warehouseId == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("仓库ID无效")
        };
    }
    if (order.lines.isEmpty()) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("订单不能为空")
        };
    }
    for (const auto& line : order.lines) {
        if (line.quantity <= 0 || line.unitPrice < 0 || line.productId == 0) {
            return AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("订单行数据不合法")
            };
        }
        if (line.orderId != order.id) {
            return AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("订单行订单ID与订单ID不一致")
            };
        }
    }
    return std::nullopt;
}
// 校验创建出库订单请求是否合法
std::optional<AppError> OutboundService::validateCreateRequest(const CreateOutboundOrderRequest& request) const noexcept
{
    if (request.recipient.trimmed().isEmpty()) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("接收人不能为空")
        };
    }
    if (request.warehouseId == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("仓库ID无效")
        };
    }
    if (request.lines.isEmpty()) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("订单不能为空")
        };
    }
    for (const auto& line : request.lines) {
        if (line.quantity <= 0 || line.unitPrice < 0 || line.productId == 0) {
            return AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("订单(%1号产品)数据不合法").arg(line.productId)
            };
        }
    }
    return std::nullopt;
}
// 校验订单过滤器
std::optional<AppError> OutboundService::validateFilter(const OutboundOrderFilter& filter) const noexcept
{
    if (filter.warehouseId.has_value() && filter.warehouseId.value() == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("仓库ID无效")
        };
    }
    return std::nullopt;
}
// 校验分页请求是否合法
std::optional<AppError> OutboundService::validatePageRequest(const PageRequest& request) const noexcept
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
// 列出出库订单
void OutboundService::listOrders(
    const OutboundOrderFilter& filter,
    const PageRequest& request,
    QUuid opRequestId)
{
    // 校验权限
    if (auto error1 = authorize(Permission::ViewOutboundOrders); error1.has_value()) {
        emit ordersListed(opRequestId, OutboundPageResult {
            false,
            PageResult<OutboundOrderListItemDto> {},
            error1 });
        return;
    }
    // 校验分页请求
    if (auto error2 = validatePageRequest(request); error2.has_value()) {
        emit ordersListed(opRequestId, OutboundPageResult {
            false,
            PageResult<OutboundOrderListItemDto> {},
            error2 });
        return;
    }
    // 校验过滤器
    if (auto error3 = validateFilter(filter); error3.has_value()) {
        emit ordersListed(opRequestId, OutboundPageResult {
            false,
            PageResult<OutboundOrderListItemDto> {},
            error3 });
        return;
    }
    // 通过仓库分页查询,结果由仓库信号转发
    repository_->listOrders(filter, request, opRequestId);
}
// 仓库分页查询结果,做错误包装后发出ordersListed
void OutboundService::onRepoOrdersListed(QUuid opRequestId, const OutboundPageResult& result)
{
    if (!result.success) {
        const AppError error = result.error.has_value()
            ? result.error.value()
            : AppError { AppErrorCategory::Database, AppErrorCode::RepositoryFailure, QStringLiteral("订单查找时出现未知错误") };
        log_.error(QStringLiteral("listOrders 失败: %1").arg(error.errorMessage));
        emit ordersListed(opRequestId, OutboundPageResult {
            false,
            PageResult<OutboundOrderListItemDto> {},
            error });
        return;
    }
    if (result.error.has_value()) {
        log_.error(QStringLiteral("listOrders 失败: %1").arg(result.error.value().errorMessage));
        emit ordersListed(opRequestId, OutboundPageResult { false, PageResult<OutboundOrderListItemDto> {}, result.error });
        return;
    }
    // 找到订单
    emit ordersListed(opRequestId, result);
}
// 由订单请求转换为出库订单
RequestToOutboundOrderResult OutboundService::requestToOrder(const CreateOutboundOrderRequest& request) const noexcept
{
    if (auto error = validateCreateRequest(request); error.has_value()) {
        return { std::nullopt, error };
    }
    // 获取用户
    const auto user = currentUser();
    if (!user.has_value()) {
        return { std::nullopt, AppError { AppErrorCategory::Auth, AppErrorCode::NotAuthenticated, QStringLiteral("当前用户未认证") } };
    }
    if (user->id == 0) {
        return { std::nullopt, AppError { AppErrorCategory::Auth, AppErrorCode::NotAuthenticated, QStringLiteral("当前用户无效") } };
    }
    OutboundOrder order;
    order.id = 0;
    order.orderNo.clear();
    order.warehouseId = request.warehouseId;
    order.recipient = request.recipient;
    order.status = OutboundOrderStatus::Draft;
    order.operatorId = user->id;
    order.remark = request.remark;
    for (const auto& line : request.lines) {
        OutboundOrderLine outboundLine;
        outboundLine.id = 0;
        outboundLine.orderId = 0;
        outboundLine.productId = line.productId;
        outboundLine.quantity = line.quantity;
        outboundLine.unitPrice = line.unitPrice;
        order.lines.push_back(outboundLine);
    }
    return { std::make_optional(order), std::nullopt };
}
// 创建草稿订单
void OutboundService::createDraft(
    const CreateOutboundOrderRequest& request,
    QUuid opRequestId)
{
    // 校验权限
    if (auto error1 = authorize(Permission::CreateOutboundOrders); error1.has_value()) {
        emit draftCreated(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            error1 });
        return;
    }
    // 组装订单
    const auto requestToOrderResult = requestToOrder(request);
    if (requestToOrderResult.error.has_value()) {
        log_.warning(QStringLiteral("createDraft 失败: %1")
                         .arg(requestToOrderResult.error.value().errorMessage));
        emit draftCreated(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            requestToOrderResult.error });
        return;
    }
    if (!requestToOrderResult.order.has_value()) {
        emit draftCreated(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("订单组装未返回有效数据") } });
        return;
    }
    // 创建草稿订单(是否存在由repository判断)
    const OutboundOrder order = requestToOrderResult.order.value();
    const auto auditCtx = buildAuditContext();
    repository_->createDraft(order, auditCtx, opRequestId);
}
// 仓库创建草稿结果,做二次校验后发出draftCreated
void OutboundService::onRepoDraftCreated(QUuid opRequestId, const OutboundOperationResult& result)
{
    if (!result.success) {
        const AppError error = result.error.has_value()
            ? result.error.value()
            : AppError { AppErrorCategory::Database, AppErrorCode::RepositoryFailure, QStringLiteral("订单创建时出现未知错误") };
        log_.error(QStringLiteral("createDraft 失败: %1").arg(error.errorMessage));
        emit draftCreated(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            error });
        return;
    }
    if (result.error.has_value()) {
        log_.error(QStringLiteral("createDraft 失败: %1").arg(result.error.value().errorMessage));
        emit draftCreated(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            result.error });
        return;
    }
    if (!result.order.has_value()) {
        log_.error(QStringLiteral("createDraft 失败: 订单创建后未返回有效数据"));
        emit draftCreated(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("订单创建后未返回有效数据") } });
        return;
    }
    // 对创建好的订单进行校验
    const OutboundOrder createdOrder = result.order.value();
    if (auto error = validateCreateOutboundOrder(createdOrder); error.has_value()) {
        emit draftCreated(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            error });
        return;
    }
    emit draftCreated(opRequestId, OutboundOperationResult {
        true,
        createdOrder,
        std::nullopt });
}
// 校验确认订单是否合法(用于确认订单之后)
std::optional<AppError> OutboundService::validateConfirmOutboundOrder(const OutboundOrder& order) noexcept
{
    if (order.id == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("订单ID无效")
        };
    }
    if (order.orderNo.trimmed().isEmpty()) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("订单号无效")
        };
    }
    if (order.warehouseId == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("仓库ID无效")
        };
    }
    if (order.operatorId == 0) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("操作人ID无效")
        };
    }
    if (order.recipient.trimmed().isEmpty()) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("接收人无效")
        };
    }
    if (order.status != OutboundOrderStatus::Confirmed) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("订单状态无效")
        };
    }
    if (!order.confirmedAt.has_value()) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("确认时间无效")
        };
    }
    if (order.lines.isEmpty()) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidOutboundOrder,
            QStringLiteral("订单不能为空")
        };
    }
    for (const auto& line : order.lines) {
        if (line.quantity <= 0 || line.unitPrice < 0 || line.productId == 0) {
            return AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("订单行数据不合法")
            };
        }
        if (line.orderId != order.id) {
            return AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("订单行订单ID与订单ID不一致")
            };
        }
    }
    return std::nullopt;
}
// 确认订单
void OutboundService::confirmOrder(
    quint32 id,
    QUuid opRequestId)
{
    // 校验权限
    if (auto error1 = authorize(Permission::ConfirmOutboundOrders); error1.has_value()) {
        emit orderConfirmed(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            error1 });
        return;
    }
    if (id == 0) {
        emit orderConfirmed(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidInput,
                QStringLiteral("订单ID无效") } });
        return;
    }
    const auto auditCtx = buildAuditContext();
    if (auditCtx.operatorId == 0) {
        log_.warning(QStringLiteral("confirmOrder 失败: 当前用户未认证"));
        emit orderConfirmed(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Auth,
                AppErrorCode::NotAuthenticated,
                QStringLiteral("当前用户未认证") } });
        return;
    }
    // 直接确认(取消查询时带来的竟态问题),结果由仓库信号转发
    repository_->confirmOrder(id, auditCtx, opRequestId);
}
// 仓库确认订单结果,做二次校验后发出orderConfirmed
void OutboundService::onRepoOrderConfirmed(QUuid opRequestId, const OutboundOperationResult& result)
{
    if (!result.success) {
        const AppError error = result.error.has_value()
            ? result.error.value()
            : AppError { AppErrorCategory::Database, AppErrorCode::RepositoryFailure, QStringLiteral("确认订单时出现未知错误") };
        log_.error(QStringLiteral("confirmOrder 失败: %1").arg(error.errorMessage));
        emit orderConfirmed(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            error });
        return;
    }
    if (result.error.has_value()) {
        log_.error(QStringLiteral("confirmOrder 失败: %1").arg(result.error.value().errorMessage));
        emit orderConfirmed(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            result.error });
        return;
    }
    if (!result.order.has_value()) {
        log_.error(QStringLiteral("confirmOrder 失败: 确认订单后未返回有效数据"));
        emit orderConfirmed(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("确认订单后未返回有效数据") } });
        return;
    }
    // 校验确认后的订单是否合法
    if (auto error = validateConfirmOutboundOrder(result.order.value()); error.has_value()) {
        emit orderConfirmed(opRequestId, OutboundOperationResult {
            false,
            std::nullopt,
            error });
        return;
    }
    // 确认成功
    emit orderConfirmed(opRequestId, result);
}
// 获取订单详情
void OutboundService::getOrderDetail(
    quint32 id,
    QUuid opRequestId)
{
    // 校验权限
    if (auto error1 = authorize(Permission::ViewOutboundOrders); error1.has_value()) {
        emit orderDetailLoaded(opRequestId, OutboundOrderDetailResult {
            false,
            std::nullopt,
            error1 });
        return;
    }
    if (id == 0) {
        emit orderDetailLoaded(opRequestId, OutboundOrderDetailResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidInput,
                QStringLiteral("订单ID无效") } });
        return;
    }
    // 查询订单详情,结果由仓库信号转发
    repository_->getOrderDetail(id, opRequestId);
}
// 仓库订单详情结果,做二次校验后发出orderDetailLoaded
void OutboundService::onRepoOrderDetailLoaded(QUuid opRequestId, const OutboundOrderDetailResult& result)
{
    if (!result.success) {
        const AppError error = result.error.has_value()
            ? result.error.value()
            : AppError { AppErrorCategory::Database, AppErrorCode::RepositoryFailure, QStringLiteral("获取订单详情时出现未知错误") };
        log_.error(QStringLiteral("getOrderDetail 失败: %1").arg(error.errorMessage));
        emit orderDetailLoaded(opRequestId, OutboundOrderDetailResult {
            false,
            std::nullopt,
            error });
        return;
    }
    if (result.error.has_value()) {
        log_.error(QStringLiteral("getOrderDetail 失败: %1")
                       .arg(result.error.value().errorMessage));
        emit orderDetailLoaded(opRequestId, OutboundOrderDetailResult {
            false,
            std::nullopt,
            result.error });
        return;
    }
    if (!result.orderDetail.has_value()) {
        emit orderDetailLoaded(opRequestId, OutboundOrderDetailResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("获取订单详情后未返回有效数据") } });
        return;
    }
    const auto& orderDetail = result.orderDetail.value();
    if (orderDetail.id == 0 || orderDetail.operatorId == 0 || orderDetail.orderNo.trimmed().isEmpty() || orderDetail.recipient.trimmed().isEmpty() || orderDetail.warehouseId == 0 || orderDetail.operatorName.trimmed().isEmpty() || orderDetail.warehouseName.trimmed().isEmpty() || orderDetail.lineCount == 0 || orderDetail.totalQuantity == 0 || orderDetail.totalAmount < 0.0 || orderDetail.detailLines.isEmpty() || !orderDetail.createdAt.isValid() || !orderDetail.updatedAt.isValid() || (orderDetail.confirmedAt.has_value() && !orderDetail.confirmedAt->isValid())) {
        emit orderDetailLoaded(opRequestId, OutboundOrderDetailResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("订单详情数据无效") } });
        return;
    }
    if ((orderDetail.status == OutboundOrderStatus::Confirmed && !orderDetail.confirmedAt.has_value()) || (orderDetail.status == OutboundOrderStatus::Draft && orderDetail.confirmedAt.has_value())) {
        emit orderDetailLoaded(opRequestId, OutboundOrderDetailResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("订单状态无效") } });
        return;
    }
    int lineCount = 0;
    int totalQuantity = 0;
    double totalAmount = 0.0;
    for (const auto& line : orderDetail.detailLines) {
        ++lineCount;
        totalQuantity += line.quantity;
        totalAmount += line.subtotal;
        if (line.productId == 0 || line.productCode.trimmed().isEmpty() || line.productName.trimmed().isEmpty() || line.quantity <= 0 || line.unitPrice < 0.0 || line.subtotal < 0.0 || !qFuzzyCompare(line.subtotal + 1.0, line.unitPrice * line.quantity + 1.0)) {
            emit orderDetailLoaded(opRequestId, OutboundOrderDetailResult {
                false,
                std::nullopt,
                AppError {
                    AppErrorCategory::Validation,
                    AppErrorCode::InvalidOutboundOrder,
                    QStringLiteral("订单详情数据无效") } });
            return;
        }
    }
    if (lineCount != orderDetail.lineCount || totalQuantity != orderDetail.totalQuantity || !qFuzzyCompare(totalAmount + 1.0, orderDetail.totalAmount + 1.0)) {
        emit orderDetailLoaded(opRequestId, OutboundOrderDetailResult {
            false,
            std::nullopt,
            AppError {
                AppErrorCategory::Validation,
                AppErrorCode::InvalidOutboundOrder,
                QStringLiteral("订单详情汇总数据无效") } });
        return;
    }
    // 查询成功
    emit orderDetailLoaded(opRequestId, result);
}
// 设置当前用户
void OutboundService::setCurrentUser(const AuthenticatedUser& user)
{
    sessionManager_.setCurrentUser(user);
}
// 清除当前用户
void OutboundService::clearCurrentUser()
{
    sessionManager_.clearCurrentUser();
}
