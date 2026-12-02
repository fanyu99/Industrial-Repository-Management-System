#include "AuditLogDetailDialog.h"
#include "ui_AuditLogDetailDialog.h"
AuditLogDetailDialog::AuditLogDetailDialog(const AuditLogListItemDto& dto, QWidget* parent)
    : QDialog(parent)
    , ui(new Ui::AuditLogDetailDialog)
    , logDto(dto)
{
    ui->setupUi(this);
    idLabel = ui->idLabel;
    createdAtLabel = ui->createdAtLabel;
    operatorLabel = ui->operatorLabel;
    actionLabel = ui->actionLabel;
    targetIdLabel = ui->targetIdLabel;
    targetTypeLabel = ui->targetTypeLabel;
    textBrowser = ui->detailText;
    updateUI();
}

QString AuditLogDetailDialog::tranJsonToString(const QJsonObject& json)
{
    QJsonDocument doc(json);
    if (doc.isEmpty() || doc.isNull())
        return {};
    return doc.toJson(QJsonDocument::Indented);
}
void AuditLogDetailDialog::updateUI()
{
    if (!ui || !idLabel || !createdAtLabel || !operatorLabel || !actionLabel
        || !targetTypeLabel || !targetIdLabel || !textBrowser)
        return;
    // 设置数据
    QString detail = tranJsonToString(logDto.jsonDetail);
    textBrowser->setText(detail);
    idLabel->setText(QStringLiteral("日志ID: %1").arg(logDto.id));
    createdAtLabel->setText(QStringLiteral("创建时间: %1").arg(logDto.createdAt.toString()));
    operatorLabel->setText(QStringLiteral("操作人: %1").arg(logDto.userName));
    actionLabel->setText(QStringLiteral("操作: %1").arg(logDto.action));
    targetIdLabel->setText(QStringLiteral("目标ID: %1").arg(logDto.targetId));
    targetTypeLabel->setText(QStringLiteral("目标类型: %1").arg(logDto.targetType));
}
void AuditLogDetailDialog::setDto(const AuditLogListItemDto& data)
{
    this->logDto = data;
}
AuditLogDetailDialog::~AuditLogDetailDialog()
{
    delete ui;
}
