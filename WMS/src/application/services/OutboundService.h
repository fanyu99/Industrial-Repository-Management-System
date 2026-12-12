#pragma once
#include "AuditLogDto.h"
#include "IService.h"
#include "IOutboundRepository.h"
#include "Logger.h"
#include "OutboundDto.h"
#include "PageDto.h"
#include "Permission.h"
#include "SessionManager.h"
#include <QObject>
#include <QUuid>
#include <memory>
#include <QString>
// 创建出库订单请求转换为出库订单结果
struct RequestToOutboundOrderResult {
    std::optional<OutboundOrder> order;
    std::optional<AppError> error;
};
// 出库服务
class OutboundService : public QObject, public IService {
    Q_OBJECT
public:
    explicit OutboundService(
        IOutboundRepository* repository,
        SessionManager& sessionManager,
        QObject* parent = nullptr);
    ~OutboundService() = default;
    // 是否认证
    [[nodiscard]] bool isAuthenticated() const override;
    // 设置当前用户
    void setCurrentUser(const AuthenticatedUser& user);
    // 清除当前用户
    void clearCurrentUser() override;
    // 获取当前的用户
    std::optional<AuthenticatedUser> currentUser() const noexcept override;
    // 构建审计上下文
    [[nodiscard]] AuditContext buildAuditContext() const noexcept;
    // 检查是否有指定权限
    [[nodiscard]] bool hasPermission(Permission permission) const noexcept override;
    // 校验是否有权限
    [[nodiscard]] std::optional<AppError> authorize(Permission permission) const noexcept override;
    // 校验订单是否合法(用于创建订单之后)
    [[nodiscard]] static std::optional<AppError> validateCreateOutboundOrder(const OutboundOrder& order) noexcept;
    // 校验确认订单是否合法(用于确认订单之后)
    [[nodiscard]] static std::optional<AppError> validateConfirmOutboundOrder(const OutboundOrder& order) noexcept;
    // 校验分页请求是否合法
    [[nodiscard]] std::optional<AppError> validatePageRequest(const PageRequest& request) const noexcept;
    // 校验创建出库订单请求是否合法
    [[nodiscard]] std::optional<AppError> validateCreateRequest(
        const CreateOutboundOrderRequest& request) const noexcept;
    // 校验订单过滤器
    [[nodiscard]] std::optional<AppError> validateFilter(const OutboundOrderFilter& filter) const noexcept;
    // 列出出库订单
    void listOrders(
        const OutboundOrderFilter& filter,
        const PageRequest& request,
        QUuid opRequestId);
    // 创建草稿订单
    void createDraft(
        const CreateOutboundOrderRequest& request,
        QUuid opRequestId);
    // 确认订单
    void confirmOrder(
        quint32 id,
        QUuid opRequestId);
    // 获取订单详情
    void getOrderDetail(
        quint32 id,
        QUuid opRequestId);

signals:
    // 分页查询订单结果
    void ordersListed(QUuid opRequestId, const OutboundPageResult& result);
    // 创建草稿订单结果
    void draftCreated(QUuid opRequestId, const OutboundOperationResult& result);
    // 确认订单结果
    void orderConfirmed(QUuid opRequestId, const OutboundOperationResult& result);
    // 订单详情查询结果
    void orderDetailLoaded(QUuid opRequestId, const OutboundOrderDetailResult& result);

private slots:
    // 仓库分页查询结果,做错误包装后发出ordersListed
    void onRepoOrdersListed(QUuid opRequestId, const OutboundPageResult& result);
    // 仓库创建草稿结果,做二次校验后发出draftCreated
    void onRepoDraftCreated(QUuid opRequestId, const OutboundOperationResult& result);
    // 仓库确认订单结果,做二次校验后发出orderConfirmed
    void onRepoOrderConfirmed(QUuid opRequestId, const OutboundOperationResult& result);
    // 仓库订单详情结果,做二次校验后发出orderDetailLoaded
    void onRepoOrderDetailLoaded(QUuid opRequestId, const OutboundOrderDetailResult& result);

private:
    RequestToOutboundOrderResult requestToOrder(const CreateOutboundOrderRequest& request) const noexcept;
    std::unique_ptr<IOutboundRepository> repository_;
    SessionManager& sessionManager_;
    LogContext log_ { Logger::instance(), QStringLiteral("OutboundService") }; // 日志上下文
};
