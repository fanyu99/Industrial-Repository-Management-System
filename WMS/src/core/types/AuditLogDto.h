#pragma once
#include <QDateTime>
#include <QJsonObject>
#include <QString>
// 审计Dto
struct AuditLogListItemDto
{
    quint64 id;

    quint32 operatorId;
    QString userName;

    QString action;
    QString targetType;
    QString targetId;

    QJsonObject jsonDetail;
    QDateTime createdAt;
};
// 审计筛选条件
struct AuditLogFilter
{
    QString keyword;    // 单号,产品编码,目标ID等
    QString userName;   // 操作人
    QString action;     // 操作类型:  create update confirm export
    QString targetType; // 目标类型: product inbound_order outbound_order
    QDateTime from;     // 起始时间
    QDateTime to;       // 结束时间
};
// 审计上下文
struct AuditContext {
    QString userName;
    quint32 operatorId { 0 };
};
