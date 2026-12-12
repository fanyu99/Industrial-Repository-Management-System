#pragma once
#include "AuditLogDto.h"
#include "IService.h"
#include "IInboundRepository.h"
#include "InboundDto.h"
#include "Logger.h"
#include "PageDto.h"
#include "Permission.h"
#include "SessionManager.h"
#include <QObject>
#include <QUuid>
#include <memory>
#include <QString>
// 创建入库订单请求转换为入库订单结果
struct RequestToOrderResult {
    std::optional<InboundOrder> order;
    std::optional<AppError> error;
};
// 入库服务
class InboundService : public QObject, public IService {
    Q_OBJECT
public:
    explicit InboundService(
        IInboundRepository* repository,
        SessionManager& sessionManager,
        QObject* parent = nullptr);
    ~InboundService() = default;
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
    [[nodiscard]] static std::optional<AppError> validateCreateInboundOrder(const InboundOrder& order) noexcept;
    // 校验确认订单是否合法(用于确认订单之后)
    [[nodiscard]] static std::optional<AppError> validateConfirmInboundOrder(const InboundOrder& order) noexcept;
    // 校验分页请求是否合法
    [[nodiscard]] std::optional<AppError> validatePageRequest(const PageRequest& request) const noexcept;
    // 校验创建入库订单请求是否合法
    [[nodiscard]] std::optional<AppError> validateCreateRequest(
        const CreateInboundOrderRequest& request) const noexcept;
    // 校验订单过滤器
    [[nodiscard]] std::optional<AppError> validateFilter(const InboundOrderFilter& filter) const noexcept;
    // 列出入库订单
    void listOrders(
        const InboundOrderFilter& filter,
        const PageRequest& request,
        QUuid opRequestId);
    // 创建草稿订单
    void createDraft(
        const CreateInboundOrderRequest& request,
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
    void ordersListed(QUuid opRequestId, const InboundPageResult& result);
    // 创建草稿订单结果
    void draftCreated(QUuid opRequestId, const InboundOperationResult& result);
    // 确认订单结果
    void orderConfirmed(QUuid opRequestId, const InboundOperationResult& result);
    // 订单详情查询结果
    void orderDetailLoaded(QUuid opRequestId, const InboundOrderDetailResult& result);

private slots:
    // 仓库分页查询结果,做错误包装后发出ordersListed
    void onRepoOrdersListed(QUuid opRequestId, const InboundPageResult& result);
    // 仓库创建草稿结果,做二次校验后发出draftCreated
    void onRepoDraftCreated(QUuid opRequestId, const InboundOperationResult& result);
    // 仓库确认订单结果,做二次校验后发出orderConfirmed
    void onRepoOrderConfirmed(QUuid opRequestId, const InboundOperationResult& result);
    // 仓库订单详情结果,做二次校验后发出orderDetailLoaded
    void onRepoOrderDetailLoaded(QUuid opRequestId, const InboundOrderDetailResult& result);

private:
    RequestToOrderResult requestToOrder(const CreateInboundOrderRequest& request) const noexcept;
    std::unique_ptr<IInboundRepository> repository_;
    SessionManager& sessionManager_;
    LogContext log_ { Logger::instance(), QStringLiteral("InboundService") }; // 日志上下文
};
