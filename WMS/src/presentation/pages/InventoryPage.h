// InventoryPage 库存余额页:显示产品在各仓库的库存余额及流水明细
#pragma once
#include <QCheckBox>
#include <QComboBox>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QWidget>
#include "AppError.h"
#include "InventoryMovementDetailDialog.h"
#include "InventoryService.h"
#include "InventoryTableModel.h"
#include "Logger.h"
#include "MasterDataService.h"
#include "PageDto.h"
#include "PageNavigator.h"
#include <optional>

namespace Ui {
class InventoryPage;
}

enum class InventoryPageState {
    Idle,
    Loading,
    Ready,
    Error,
    Empty
};

class InventoryPage : public QWidget {
    Q_OBJECT
public:
    explicit InventoryPage(QWidget* parent = nullptr);
    void init(InventoryService* inventoryService,
        MasterDataService* masterDataService,
        InventoryTableModel* tableModel);
    InventoryPage(InventoryService* inventoryService,
        MasterDataService* masterDataService,
        InventoryTableModel* tableModel,
        QWidget* parent = nullptr);
    ~InventoryPage();

    void reloadCurrentPage();
    void setCurrentUser(const AuthenticatedUser& user);
    void clearCurrentUser();
    void setPageState(InventoryPageState state);
    [[nodiscard]] InventoryPageState currentPageState() const noexcept { return currentPageState_; }
    void showOperationError(const AppError& error);
    void showErrorMessage(const QString& message);
    void showInformationMessage(const QString& message);

    InventoryBalanceFilter readFilterFromControls() const;
    void resetFilterControls();
    void loadWarehouseSearchOptions();

public slots:
    void onSearchClicked();
    void onClearSearchClicked();
    void onReloadClicked();
    void onDetailClicked();

private slots:
    void onLowStockCheckBoxClicked(bool checked);

private:
    Ui::InventoryPage* ui { nullptr };

    quint64 listRequestSeq_ { 0 };
    quint64 detailRequestSeq_ { 0 };

    InventoryBalanceFilter currentFilter_;
    PageRequest currentRequest_;
    InventoryPageState currentPageState_ { InventoryPageState::Idle };
    std::optional<AuthenticatedUser> currentUser_;

    // 搜索控件
    QLineEdit* keywordEdit_ { nullptr };
    QComboBox* warehouseCombo_ { nullptr };
    QPushButton* searchBtn_ { nullptr };
    QPushButton* clearSearchBtn_ { nullptr };

    // 操作按钮
    QPushButton* reloadBtn_ { nullptr };
    QPushButton* detailBtn_ { nullptr };
    QCheckBox* lowStockCheckBox_{nullptr};

    // 视图
    QTableView* tableView_ { nullptr };
    QLabel* emptyLabel_ { nullptr };
    QItemSelectionModel* selectionModel_ { nullptr };
    PageNavigator* pageNavigator_ { nullptr };

    // 服务与模型
    InventoryService* inventoryService_ { nullptr };
    MasterDataService* masterDataService_ { nullptr };
    InventoryTableModel* tableModel_ { nullptr };

    std::optional<InventoryBalanceListItemDto> selectedBalanceDto() const;
    void updateActions();
    QString errorToTitle(const AppError& error) const;
    LogContext log_ { Logger::instance(), QStringLiteral("InventoryPage") }; // 日志上下文
};
