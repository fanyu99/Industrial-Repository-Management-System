#include "InboundOrderDetailDialog.h"
#include "ui_InboundOrderDetailDialog.h"
#include <QAbstractItemView>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextEdit>
#include <QVBoxLayout>
InboundOrderDetailDialog::InboundOrderDetailDialog(QWidget* parent)
    : QDialog(parent)
    , ui(new Ui::InboundOrderDetailDialog)
{
    ui->setupUi(this);
    this->setAttribute(Qt::WA_DeleteOnClose); // 自动销毁
    // 初始化部件
    mainLayout = ui->mainLayout;
    formLayout = ui->formLayout;
    orderNoLabel = ui->InboundOrderDetailDialog_orderNoLabel;
    supplierLabel = ui->InboundOrderDetailDialog_supplierLabel;
    statusLabel = ui->InboundOrderDetailDialog_statusLabel;
    operatorLabel = ui->InboundOrderDetailDialog_operatorLabel;
    warehouseLabel = ui->InboundOrderDetailDialog_warehouseLabel;
    remarkEdit = ui->InboundOrderDetailDialog_remarkEdit;
    createdAtLabel = ui->InboundOrderDetailDialog_createdAtLabel;
    updatedAtLabel = ui->InboundOrderDetailDialog_updatedAtLabel;
    confirmedAtLabel = ui->InboundOrderDetailDialog_confirmedAtLabel;
    lineCountLabel = ui->InboundOrderDetailDialog_lineCountLabel;
    totalQuantityLabel = ui->InboundOrderDetailDialog_totalQuantityLabel;
    totalAmountLabel = ui->InboundOrderDetailDialog_totalAmountLabel;
    detailLinesTable = ui->InboundOrderDetailDialog_detailLinesTable;
}
InboundOrderDetailDialog::~InboundOrderDetailDialog()
{
    delete ui;
}
// 映射状态为字符串
QString InboundOrderDetailDialog::mapStatusToString(InboundOrderStatus status)
{
    switch (status) {
    case InboundOrderStatus::Draft:
        return QStringLiteral("待处理");
    case InboundOrderStatus::Confirmed:
        return QStringLiteral("已确认");
    case InboundOrderStatus::Cancelled:
        return QStringLiteral("已取消");
    default:
        return QStringLiteral("未知状态");
    }
}
InboundOrderDetailDialog::InboundOrderDetailDialog(
    const InboundOrderDetailDto& orderDetail_,
    QWidget* parent)
    : InboundOrderDetailDialog(parent)
{

    setOrderDetail(orderDetail_);
}

// 设置详情
void InboundOrderDetailDialog::setOrderDetail(const InboundOrderDetailDto& orderDetail)
{
    this->orderDetail = orderDetail;
    updateUI();
    setWindowTitle(QStringLiteral("%1入库订单详情").arg(orderDetail.orderNo));
}
// 更新UI
void InboundOrderDetailDialog::updateUI()
{
    if (!orderDetail.has_value())
        return;
    const auto& detail = orderDetail.value();
    if (orderNoLabel) {
        orderNoLabel->setText(detail.orderNo);
        orderNoLabel->setProperty("orderId", detail.id);
    }
    if (supplierLabel) {
        supplierLabel->setText(detail.supplier);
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
