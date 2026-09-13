#include "OutboundOrderDetailDialog.h"
#include "ui_OutboundOrderDetailDialog.h"
#include <QAbstractItemView>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextEdit>
#include <QVBoxLayout>
OutboundOrderDetailDialog::OutboundOrderDetailDialog(QWidget* parent)
    : QDialog(parent)
    , ui(new Ui::OutboundOrderDetailDialog)
{
    ui->setupUi(this);
    this->setAttribute(Qt::WA_DeleteOnClose);
    mainLayout = ui->mainLayout;
    formLayout = ui->formLayout;
    orderNoLabel = ui->OutboundOrderDetailDialog_orderNoLabel;
    recipientLabel = ui->OutboundOrderDetailDialog_recipientLabel;
    statusLabel = ui->OutboundOrderDetailDialog_statusLabel;
    operatorLabel = ui->OutboundOrderDetailDialog_operatorLabel;
    warehouseLabel = ui->OutboundOrderDetailDialog_warehouseLabel;
    remarkEdit = ui->OutboundOrderDetailDialog_remarkEdit;
    createdAtLabel = ui->OutboundOrderDetailDialog_createdAtLabel;
    updatedAtLabel = ui->OutboundOrderDetailDialog_updatedAtLabel;
    confirmedAtLabel = ui->OutboundOrderDetailDialog_confirmedAtLabel;
    lineCountLabel = ui->OutboundOrderDetailDialog_lineCountLabel;
    totalQuantityLabel = ui->OutboundOrderDetailDialog_totalQuantityLabel;
    totalAmountLabel = ui->OutboundOrderDetailDialog_totalAmountLabel;
    detailLinesTable = ui->OutboundOrderDetailDialog_detailLinesTable;
}
OutboundOrderDetailDialog::~OutboundOrderDetailDialog()
{
    delete ui;
}
QString OutboundOrderDetailDialog::mapStatusToString(OutboundOrderStatus status)
{
    switch (status) {
    case OutboundOrderStatus::Draft:
        return QStringLiteral("待处理");
    case OutboundOrderStatus::Confirmed:
        return QStringLiteral("已确认");
    case OutboundOrderStatus::Cancelled:
        return QStringLiteral("已取消");
    default:
        return QStringLiteral("未知状态");
    }
}
OutboundOrderDetailDialog::OutboundOrderDetailDialog(
    const OutboundOrderDetailDto& orderDetail_,
    QWidget* parent)
    : OutboundOrderDetailDialog(parent)
{
    setOrderDetail(orderDetail_);
}
void OutboundOrderDetailDialog::setOrderDetail(const OutboundOrderDetailDto& orderDetail)
{
    this->orderDetail = orderDetail;
    updateUI();
    setWindowTitle(QStringLiteral("%1出库订单详情").arg(orderDetail.orderNo));
}
void OutboundOrderDetailDialog::updateUI()
{
    if (!orderDetail.has_value())
        return;
    const auto& detail = orderDetail.value();
    if (orderNoLabel) {
        orderNoLabel->setText(detail.orderNo);
        orderNoLabel->setProperty("orderId", detail.id);
    }
    if (recipientLabel) {
        recipientLabel->setText(detail.recipient);
    }
    if (statusLabel) {
        statusLabel->setText(mapStatusToString(detail.status));
    }
    if (operatorLabel) {
        operatorLabel->setText(detail.operatorName);
        operatorLabel->setProperty("operatorId", detail.operatorId);
    }
    if (warehouseLabel) {
        warehouseLabel->setText(detail.warehouseName);
        warehouseLabel->setProperty("warehouseId", detail.warehouseId);
    }
    if (remarkEdit) {
        remarkEdit->setText(detail.remark);
    }
    if (createdAtLabel) {
        createdAtLabel->setText(detail.createdAt.toString("yyyy-MM-dd HH:mm:ss"));
    }
    if (updatedAtLabel) {
        updatedAtLabel->setText(detail.updatedAt.toString("yyyy-MM-dd HH:mm:ss"));
    }
    if (confirmedAtLabel && detail.confirmedAt.has_value()) {
        confirmedAtLabel->setVisible(true);
        confirmedAtLabel->setText(detail.confirmedAt.value().toString("yyyy-MM-dd HH:mm:ss"));
        QWidget* labelItem = formLayout->labelForField(confirmedAtLabel);
        if (labelItem)
            labelItem->setVisible(true);
    } else {
        confirmedAtLabel->setVisible(false);
        QWidget* labelItem = formLayout->labelForField(confirmedAtLabel);
        if (labelItem)
            labelItem->setVisible(false);
    }
    if (lineCountLabel) {
        lineCountLabel->setText(QString::number(detail.lineCount));
    }
    if (totalQuantityLabel) {
        totalQuantityLabel->setText(QString::number(detail.totalQuantity));
    }
    if (totalAmountLabel) {
        totalAmountLabel->setText(QString::number(detail.totalAmount, 'f', 2));
    }
    if (detailLinesTable) {
        detailLinesTable->setRowCount(detail.detailLines.size());
        for (int i = 0; i < detail.detailLines.size(); ++i) {
            detailLinesTable->setItem(i, 0, new QTableWidgetItem(detail.detailLines[i].productCode));
            detailLinesTable->item(i, 0)->setData(Qt::UserRole, detail.detailLines[i].productId);
            detailLinesTable->setItem(i, 1, new QTableWidgetItem(detail.detailLines[i].productName));
            detailLinesTable->setItem(i, 2, new QTableWidgetItem(QString::number(detail.detailLines[i].quantity)));
            detailLinesTable->setItem(i, 3, new QTableWidgetItem(QString::number(detail.detailLines[i].unitPrice, 'f', 2)));
            detailLinesTable->setItem(i, 4, new QTableWidgetItem(QString::number(detail.detailLines[i].subtotal, 'f', 2)));
        }
    }
}
