#pragma once
#include "AppError.h"
#include "DatabaseTypes.h"
#include "IOutboundRepository.h"
#include "Logger.h"
#include "PageDto.h"
#include "Router.h"
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVariantList>
class MySqlOutboundRepository : public IOutboundRepository {
    Q_OBJECT
public:
    static int headerColumns;
    static int linesColumns;
    static int detailHeaderColumns;
    static int detailLineColumns;
    explicit MySqlOutboundRepository(Router& router);
    ~MySqlOutboundRepository() override = default;
    // 创建草稿订单
    void createDraft(
        const OutboundOrder& order,
        const AuditContext& auditContext,
        QUuid opRequestId) override;
    // 根据id查询订单
    void findById(
        quint32 id,
        QUuid opRequestId) override;
    // 根据编号查询订单
    void findByOrderNo(
        const QString& orderNo,
        QUuid opRequestId) override;
    // 分页查询订单
    void listOrders(
        const OutboundOrderFilter& filter,
        const PageRequest& request,
        QUuid opRequestId) override;
    // 确认订单(出库:先预读明细,再按行条件扣减库存,任一失败整体回滚)
    void confirmOrder(
        quint32 id,
        const AuditContext& auditContext,
        QUuid opRequestId) override;
    // 获取订单详情
    void getOrderDetail(
        quint32 id,
        QUuid opRequestId) override;
    // 将数据库错误映射为应用错误
    // operationContext: 操作上下文标识(如"createDraft"、"confirmOrder"),为空时仅按错误码映射
    // failedStatementIndex: 失败语句在事务中的索引,<0时忽略精确映射
    // lineCount: 订单行数(仅 confirmOrder 用于区分"逐行扣减区间"与"审计日志"的失败索引),<0 时按宽松区间映射
    static AppError mapDatabaseErrorToAppError(
        const DatabaseError& error,
        const QString& operationContext = QString(),
        int failedStatementIndex = -1,
        int lineCount = -1);
    // 将数据库中的订单状态(字符串)转换为枚举
    static OutboundOrderStatus mapDatabaseStatusToEnum(const QString& status = "draft");
    // 将枚举转换为数据库订单状态
    static QString mapEnumToDatabaseStatus(OutboundOrderStatus status = OutboundOrderStatus::Draft);
    // 将订单行(明细)映射为订单
    static std::optional<OutboundOrderLine> mapOutboundOrderLine(
        const QStringList& columns,
        const QVariantList& row);
    // 将订单头映射为出库订单头详情Dto
    static std::optional<OutboundOrderDetailDto> mapOutboundOrderDetailHeader(
        const QStringList& columns,
        const QVariantList& row);
    // 将订单行映射为出库订单行详情Dto
    static std::optional<OutboundOrderDetailLineDto> mapOutboundOrderDetailLine(
        const QStringList& columns,
        const QVariantList& row);
private:
    // 创建草稿订单后的回查:按订单号查询订单,校验后发出draftCreated
    void submitFindByOrderNoForCreate(const QString& orderNo, QUuid opRequestId);
    // 确认订单第一级:预读订单(含明细),构建逐行扣减事务后提交,完成后发出orderConfirmed或进入回查
    void submitConfirmTransaction(quint32 id, const AuditContext& auditContext,
                                  QUuid opRequestId, const OutboundOrder& order);
    // 确认订单后的回查:按ID查询订单,校验后发出orderConfirmed
    void submitFindByIdForConfirm(quint32 id, QUuid opRequestId);
    // 构建按ID查询订单的任务(header+lines两条语句)
    DatabaseTask buildFindByIdTask(quint32 id) const;
    // 构建按订单号查询订单的任务(header+lines两条语句)
    DatabaseTask buildFindByOrderNoTask(const QString& orderNo) const;
    // 将订单查询结果(header+lines)映射为OutboundOrder
    // 返回std::nullopt时,若errorOut有值表示映射失败,否则表示查询成功但无数据
    std::optional<OutboundOrder> mapOrderResult(
        const DatabaseResult& result,
        const QString& idLabel,
        std::optional<AppError>* errorOut) const;
    Router& router_;
    LogContext log_ { Logger::instance(), QStringLiteral("MySqlOutboundRepository") }; // 日志上下文
};
