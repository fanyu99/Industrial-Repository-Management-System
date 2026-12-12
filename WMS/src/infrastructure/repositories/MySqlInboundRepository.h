#pragma once
#include "AppError.h"
#include "DatabaseTypes.h"
#include "IInboundRepository.h"
#include "Logger.h"
#include "PageDto.h"
#include "Router.h"
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVariantList>
class MySqlInboundRepository : public IInboundRepository {
    Q_OBJECT
public:
    static int headerColumns;
    static int linesColumns;
    static int detailHeaderColumns;
    static int detailLineColumns;
    explicit MySqlInboundRepository(Router& router);
    ~MySqlInboundRepository() override = default;
    // 创建草稿订单
    void createDraft(
        const InboundOrder& order,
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
        const InboundOrderFilter& filter,
        const PageRequest& request,
        QUuid opRequestId) override;
    // 确认订单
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
    static AppError mapDatabaseErrorToAppError(
        const DatabaseError& error,
        const QString& operationContext = QString(),
        int failedStatementIndex = -1);
    // 将数据库中的订单状态(字符串)转换为枚举
    static InboundOrderStatus mapDatabaseStatusToEnum(const QString& status = "draft");
    // 将枚举转换为数据库订单状态
    static QString mapEnumToDatabaseStatus(InboundOrderStatus status = InboundOrderStatus::Draft);

    // 将订单行(明细)映射为订单
    static std::optional<InboundOrderLine> mapInboundOrderLine(
        const QStringList& columns,
        const QVariantList& row);
    // 将订单头映射为订单头详情Dto
    static std::optional<InboundOrderDetailDto> mapInboundOrderDetailHeader(
        const QStringList& columns,
        const QVariantList& row);
    // 将订单行映射为订单行详情Dto
    static std::optional<InboundOrderDetailLineDto> mapInboundOrderDetailLine(
        const QStringList& columns,
        const QVariantList& row);
private:
    // 创建草稿订单后的回查:按订单号查询订单,校验后发出draftCreated
    void submitFindByOrderNoForCreate(const QString& orderNo, QUuid opRequestId);
    // 确认订单后的回查:按ID查询订单,校验后发出orderConfirmed
    void submitFindByIdForConfirm(quint32 id, QUuid opRequestId, qint64 affectedRows);
    // 将订单查询结果(header+lines)映射为InboundOrder
    // 返回std::nullopt时,若errorOut有值表示映射失败,否则表示查询成功但无数据
    std::optional<InboundOrder> mapOrderResult(
        const DatabaseResult& result,
        const QString& idLabel,
        std::optional<AppError>* errorOut) const;
    Router& router_;
    LogContext log_ { Logger::instance(), QStringLiteral("MySqlInboundRepository") }; // 日志上下文
};
