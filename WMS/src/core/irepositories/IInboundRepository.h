#pragma once
#include "AppError.h"
#include "AuditLogDto.h"
#include "InboundDto.h"
#include "PageDto.h"
#include <QObject>
#include <QString>
#include <QUuid>
#include <optional>
// 入库操作结果
struct InboundOperationResult {
    bool success { false };
    std::optional<InboundOrder> order;
    std::optional<AppError> error;
};
// 入库分页结果
struct InboundPageResult {
    bool success { false };
    PageResult<InboundOrderListItemDto> page;
    std::optional<AppError> error;
};
// 订单详情查找结果
struct InboundOrderDetailResult {
    bool success { false };
    std::optional<InboundOrderDetailDto> orderDetail;
    std::optional<AppError> error;

};
// 入库接口
class IInboundRepository : public QObject {
    Q_OBJECT
public:
    explicit IInboundRepository(QObject* parent = nullptr)
        : QObject(parent) {
    }
    ~IInboundRepository() override = default;
    // 创建草稿订单(必须返回有效的订单OrderNo和订单ID)
    // 确保orderNo在INSERT前已经生成(Service层创建的orderNo允许为空,但是数据库层不允许为空!)
    virtual void createDraft(
        const InboundOrder& order,
        const AuditContext& auditContext,
        QUuid opRequestId)
        = 0;
    // 根据id查询订单
    virtual void findById(
        quint32 id,
        QUuid opRequestId)
        = 0;
    // 根据编号查询订单
    virtual void findByOrderNo(
        const QString& orderNo,
        QUuid opRequestId)
        = 0;
    // 分页查询订单
    virtual void listOrders(
        const InboundOrderFilter& filter,
        const PageRequest& request,
        QUuid opRequestId)
        = 0;
    // 确认订单
    virtual void confirmOrder(
        quint32 id,
        const AuditContext& auditContext,
        QUuid opRequestId)
        = 0;
    // 获取订单详情
    virtual void getOrderDetail(
        quint32 id,
        QUuid opRequestId)
        = 0;

signals:
    // 订单查询结果(findById/findByOrderNo)
    void orderFound(QUuid opRequestId, const InboundOperationResult& result);
    // 创建草稿订单结果
    void draftCreated(QUuid opRequestId, const InboundOperationResult& result);
    // 分页查询订单结果
    void ordersListed(QUuid opRequestId, const InboundPageResult& result);
    // 确认订单结果
    void orderConfirmed(QUuid opRequestId, const InboundOperationResult& result);
    // 订单详情查询结果
    void orderDetailLoaded(QUuid opRequestId, const InboundOrderDetailResult& result);
};
