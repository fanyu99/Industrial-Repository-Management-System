// 库存流水详情对话框 InventoryMovementDetailDialog
// 用于展示指定产品+仓库的库存流水明细
// 数据来源: InventoryService::listMovements() 返回的 PageResult
#pragma once
#include "InventoryDto.h"
#include "PageDto.h"
#include <QDialog>
#include <QFormLayout>
#include <QLabel>
#include <QString>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <optional>

namespace Ui {
class InventoryMovementDetailDialog;
}

class InventoryMovementDetailDialog : public QDialog {
    Q_OBJECT
public:
    explicit InventoryMovementDetailDialog(QWidget* parent = nullptr);
    // 使用查询参数和分页数据构造
    explicit InventoryMovementDetailDialog(
        const InventoryMovementQuery& query,
        const PageResult<InventoryMovementListItemDto>& page,
        QWidget* parent = nullptr);
    ~InventoryMovementDetailDialog();

    // 映射流水类型为字符串
    static QString mapMovementTypeToString(MovementType type);
    // 设置流水数据(从service的listMovements回调中传入)
    void setMovements(
        const InventoryMovementQuery& query,
        const PageResult<InventoryMovementListItemDto>& page);
    void updateUI(); // 更新UI

private:
    InventoryMovementQuery query_; // 查询参数(产品+仓库)
    PageResult<InventoryMovementListItemDto> page_; // 分页流水数据
    // 产品信息
    QLabel* productCodeLabel { nullptr };
    QLabel* productNameLabel { nullptr };
    // 仓库信息
    QLabel* warehouseCodeLabel { nullptr };
    QLabel* warehouseNameLabel { nullptr };
    // 流水表格
    QTableWidget* movementsTable { nullptr };
    // 布局
    QFormLayout* formLayout { nullptr };
    QVBoxLayout* mainLayout { nullptr };
    Ui::InventoryMovementDetailDialog* ui{nullptr};
};