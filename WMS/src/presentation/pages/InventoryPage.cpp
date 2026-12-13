#include "InventoryPage.h"
#include "ui_InventoryPage.h"
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QPointer>
#include <QVBoxLayout>

InventoryPage::InventoryPage(QWidget* parent)
    : QWidget(parent)
{
}

// 初始化
void InventoryPage::init(InventoryService* inventoryService,
    MasterDataService* masterDataService,
    InventoryTableModel* tableModel)
{
    ui = new Ui::InventoryPage;
    inventoryService_ = inventoryService;
    masterDataService_ = masterDataService;
    tableModel_ = tableModel;

    // 连接库存服务的结果信号
    connectInventoryServiceSignals();

    ui->setupUi(this);
    if (!inventoryService_ || !masterDataService_ || !tableModel_) {
        showErrorMessage(QStringLiteral("库存余额页初始化失败,相关服务/模型异常"));
        return;
    }
    setWindowTitle(QStringLiteral("库存余额页"));
    if (inventoryService_) {
        currentUser_ = inventoryService_->currentUser();
    }
    this->setObjectName(QStringLiteral("InventoryPage"));

    // 搜索控件
    keywordEdit_ = ui->InventoryPage_keywordEdit;
    warehouseCombo_ = ui->InventoryPage_warehouseCombo;
    warehouseCombo_->setPlaceholderText(QStringLiteral("请选择仓库"));
    warehouseCombo_->addItem(QStringLiteral("所有仓库"), QVariant());
    warehouseCombo_->setCurrentIndex(0);

    searchBtn_ = ui->InventoryPage_searchBtn;
    clearSearchBtn_ = ui->InventoryPage_clearSearchBtn;

    connect(searchBtn_, &QPushButton::clicked, this, &InventoryPage::onSearchClicked);
    connect(keywordEdit_, &QLineEdit::returnPressed, this, &InventoryPage::onSearchClicked);
    connect(clearSearchBtn_, &QPushButton::clicked, this, &InventoryPage::onClearSearchClicked);

    // 表格视图
    emptyLabel_ = ui->InventoryPage_emptyLabel;
    tableView_ = ui->InventoryPage_tableView;
    tableView_->setModel(tableModel_);
    tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView_->setSelectionMode(QAbstractItemView::SingleSelection);
    tableView_->horizontalHeader()->setStretchLastSection(true);
    tableView_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::ProductCodeColumn), 140);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::ProductNameColumn), 180);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::WarehouseCodeColumn), 100);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::WarehouseNameColumn), 140);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::CurrentInventoryColumn), 100);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::UpdatedAtColumn), 160);

    selectionModel_ = tableView_->selectionModel();
    reloadBtn_ = ui->InventoryPage_reloadBtn;
    detailBtn_ = ui->InventoryPage_detailBtn;
    lowStockCheckBox_ = ui->InventoryPage_lowStockCheckBox;

    // 分页导航
    pageNavigator_ = ui->InventoryPage_pageNavigator;

    // 信号槽连接
    connect(reloadBtn_, &QPushButton::clicked, this, &InventoryPage::onReloadClicked);
    connect(detailBtn_, &QPushButton::clicked, this, &InventoryPage::onDetailClicked);
    connect(tableView_, &QTableView::doubleClicked, this, &InventoryPage::onDetailClicked);
    connect(lowStockCheckBox_,
        &QCheckBox::clicked,
        this,
        &InventoryPage::onLowStockCheckBoxClicked);

    if (selectionModel_) {
        connect(selectionModel_, &QItemSelectionModel::selectionChanged, this, [this]() {
            updateActions();
        });
    }

    connect(pageNavigator_, &PageNavigator::pageChanged, this, [this](int page) {
        goToPage(page);
    });

    // 加载数据
    loadWarehouseSearchOptions();
    reloadCurrentPage();
    updateActions();
}

// 构造+初始化
InventoryPage::InventoryPage(InventoryService* inventoryService,
    MasterDataService* masterDataService,
    InventoryTableModel* tableModel,
    QWidget* parent)
    : QWidget(parent)
    , ui(new Ui::InventoryPage)
    , inventoryService_(inventoryService)
    , masterDataService_(masterDataService)
    , tableModel_(tableModel)
{
    // 连接库存服务的结果信号
    connectInventoryServiceSignals();

    ui->setupUi(this);
    if (!inventoryService_ || !masterDataService_ || !tableModel_) {
        showErrorMessage(QStringLiteral("库存余额页初始化失败,相关服务/模型异常"));
        return;
    }
    setWindowTitle(QStringLiteral("库存余额页"));
    if (inventoryService_) {
        currentUser_ = inventoryService_->currentUser();
    }
    this->setObjectName(QStringLiteral("InventoryPage"));

    // 搜索控件
    keywordEdit_ = ui->InventoryPage_keywordEdit;
    warehouseCombo_ = ui->InventoryPage_warehouseCombo;
    warehouseCombo_->setPlaceholderText(QStringLiteral("请选择仓库"));
    warehouseCombo_->addItem(QStringLiteral("所有仓库"), QVariant());
    warehouseCombo_->setCurrentIndex(0);

    searchBtn_ = ui->InventoryPage_searchBtn;
    clearSearchBtn_ = ui->InventoryPage_clearSearchBtn;

    connect(searchBtn_, &QPushButton::clicked, this, &InventoryPage::onSearchClicked);
    connect(keywordEdit_, &QLineEdit::returnPressed, this, &InventoryPage::onSearchClicked);
    connect(clearSearchBtn_, &QPushButton::clicked, this, &InventoryPage::onClearSearchClicked);

    // 表格视图
    emptyLabel_ = ui->InventoryPage_emptyLabel;
    tableView_ = ui->InventoryPage_tableView;
    tableView_->setModel(tableModel_);
    tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView_->setSelectionMode(QAbstractItemView::SingleSelection);
    tableView_->horizontalHeader()->setStretchLastSection(true);
    tableView_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::ProductCodeColumn), 140);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::ProductNameColumn), 180);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::WarehouseCodeColumn), 100);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::WarehouseNameColumn), 140);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::CurrentInventoryColumn), 100);
    tableView_->setColumnWidth(static_cast<int>(InventoryTableModel::Column::UpdatedAtColumn), 160);

    selectionModel_ = tableView_->selectionModel();
    reloadBtn_ = ui->InventoryPage_reloadBtn;
    detailBtn_ = ui->InventoryPage_detailBtn;
    lowStockCheckBox_ = ui->InventoryPage_lowStockCheckBox;

    // 分页导航
    pageNavigator_ = ui->InventoryPage_pageNavigator;

    // 信号槽连接
    connect(reloadBtn_, &QPushButton::clicked, this, &InventoryPage::onReloadClicked);
    connect(detailBtn_, &QPushButton::clicked, this, &InventoryPage::onDetailClicked);
    connect(tableView_, &QTableView::doubleClicked, this, &InventoryPage::onDetailClicked);
    connect(lowStockCheckBox_,
        &QCheckBox::clicked,
        this,
        &InventoryPage::onLowStockCheckBoxClicked);

    if (selectionModel_) {
        connect(selectionModel_, &QItemSelectionModel::selectionChanged, this, [this]() {
            updateActions();
        });
    }

    connect(pageNavigator_, &PageNavigator::pageChanged, this, [this](int page) {
        goToPage(page);
    });

    // 加载数据
    loadWarehouseSearchOptions();
    reloadCurrentPage();
    updateActions();
}

InventoryPage::~InventoryPage()
{
    delete ui;
}
// 连接库存服务的结果信号
void InventoryPage::connectInventoryServiceSignals()
{
    if (!inventoryService_)
        return;
    connect(inventoryService_, &InventoryService::balancesListed, this,
        &InventoryPage::onBalancesListed, Qt::UniqueConnection);
    connect(inventoryService_, &InventoryService::movementsListed, this,
        &InventoryPage::onMovementsListed, Qt::UniqueConnection);
}

// 将错误映射为标题
QString InventoryPage::errorToTitle(const AppError& error) const
{
    switch (error.category) {
    case AppErrorCategory::Validation:
        return QStringLiteral("验证错误");
    case AppErrorCategory::Auth:
        return QStringLiteral("认证错误");
    case AppErrorCategory::Permission:
        return QStringLiteral("权限不足");
    case AppErrorCategory::Database: {
        if (error.code == AppErrorCode::RepositoryFailure)
            return QStringLiteral("数据库(repository)错误");
        if (error.code == AppErrorCode::DatabaseFailure)
            return QStringLiteral("数据库(Database)错误");
        return QStringLiteral("数据库错误");
    }
    case AppErrorCategory::System:
        return QStringLiteral("系统错误");
    default:
        return QStringLiteral("未知错误");
    }
}

// 显示操作错误信息
void InventoryPage::showOperationError(const AppError& error)
{
    if (!error.errorMessage.isEmpty()) {
        if (error.category == AppErrorCategory::Database || error.category == AppErrorCategory::System)
            log_.error(QStringLiteral("操作错误: %1").arg(error.errorMessage));
        else
            log_.warning(QStringLiteral("操作错误: %1").arg(error.errorMessage));
        QMessageBox::warning(this, QStringLiteral("InventoryPage: ") + errorToTitle(error), error.errorMessage);
    }
}

// 显示错误消息
void InventoryPage::showErrorMessage(const QString& message)
{
    if (!message.isEmpty()) {
        log_.warning(QStringLiteral("错误提示: %1").arg(message));
        QMessageBox::warning(this, QStringLiteral("InventoryPage: 错误"), message);
    }
}

// 显示信息消息
void InventoryPage::showInformationMessage(const QString& message)
{
    if (!message.isEmpty())
        QMessageBox::information(this, QStringLiteral("InventoryPage: 信息"), message);
}

// 设置当前页的状态
void InventoryPage::setPageState(InventoryPageState state)
{
    currentPageState_ = state;
    if (pageNavigator_)
        pageNavigator_->setLoading(currentPageState_ == InventoryPageState::Loading);
    if (emptyLabel_)
        emptyLabel_->setVisible(currentPageState_ == InventoryPageState::Empty);
    updateActions();
}

// 设置当前用户
void InventoryPage::setCurrentUser(const AuthenticatedUser& user)
{
    if (inventoryService_)
        inventoryService_->setCurrentUser(user);
    if (masterDataService_)
        masterDataService_->setCurrentUser(user);
    currentUser_ = user;
    updateActions();
}

// 清除当前用户
void InventoryPage::clearCurrentUser()
{
    if (inventoryService_)
        inventoryService_->clearCurrentUser();
    if (masterDataService_)
        masterDataService_->clearCurrentUser();
    currentUser_ = std::nullopt;
    if (tableModel_)
        tableModel_->clear();
    updateActions();
}

// 重新加载当前页面(最新请求为准)
void InventoryPage::goToPage(int page)
{
    currentRequest_.page = qMax(1, page);
    if (tableModel_ && tableModel_->switchToPage(currentRequest_.page)) {
        setPageState(tableModel_->rowCount() == 0 ? InventoryPageState::Empty : InventoryPageState::Ready);
        if (pageNavigator_)
            pageNavigator_->updatePageInfo(tableModel_->page(), tableModel_->totalPages());
        return;
    }
    fetchCurrentWindow();
}
void InventoryPage::reloadCurrentPage()
{
    if (tableModel_)
        tableModel_->invalidateCache();
    fetchCurrentWindow();
}
void InventoryPage::fetchCurrentWindow()
{
    const QUuid opRequestId =
        (balancesListedOpRequestId_ = QUuid::createUuid()); // 当前请求的操作ID
    if (!inventoryService_) {
        setPageState(InventoryPageState::Error);
        showErrorMessage(QStringLiteral("库存服务不可用"));
        return;
    }
    if (!tableModel_) {
        setPageState(InventoryPageState::Error);
        showErrorMessage(QStringLiteral("表格模型不可用"));
        return;
    }
    setPageState(InventoryPageState::Loading);
    const PageRequest blockRequest = PagedWindowCache<InventoryBalanceListItemDto>::makeBlockRequest(currentRequest_.page, currentRequest_.pageSize);
    inventoryService_->listBalances(currentFilter_, blockRequest, opRequestId);
}
// 库存余额分页结果
void InventoryPage::onBalancesListed(QUuid opRequestId, const BalancePageResult& result)
{
    if (opRequestId != balancesListedOpRequestId_) // 以最新请求为准
        return;

    if (!result.success) {
        setPageState(InventoryPageState::Error);
        if (result.error.has_value())
            showOperationError(result.error.value());
        else
            showErrorMessage(QStringLiteral("查询库存余额失败"));
        return;
    }

    tableModel_->setWindow(result.page, currentRequest_.page, currentRequest_.pageSize);
    if (tableModel_->rowCount() == 0) {
        setPageState(InventoryPageState::Empty);
        pageNavigator_->updatePageInfo(tableModel_->page(), tableModel_->totalPages());
        return;
    }
    setPageState(InventoryPageState::Ready);
    pageNavigator_->updatePageInfo(tableModel_->page(), tableModel_->totalPages());
}

// 获取选中的库存余额
std::optional<InventoryBalanceListItemDto> InventoryPage::selectedBalanceDto() const
{
    if (!tableView_ || !tableModel_ || !selectionModel_)
        return std::nullopt;

    const QModelIndexList selectedRows = selectionModel_->selectedRows();
    if (selectedRows.isEmpty())
        return std::nullopt;

    const int row = selectedRows.first().row();
    const InventoryBalanceListItemDto item = tableModel_->itemAt(row);
    if (item.productId == 0 || item.warehouseId == 0)
        return std::nullopt;
    return item;
}

// 从控件读取筛选器
InventoryBalanceFilter InventoryPage::readFilterFromControls() const
{
    InventoryBalanceFilter filter;
    if (!keywordEdit_ || !warehouseCombo_)
        return filter;

    filter.productKeyword = keywordEdit_->text().trimmed();

    const QVariant warehouseData = warehouseCombo_->currentData();
    bool ok = false;
    const quint32 warehouseId = warehouseData.toUInt(&ok);
    if (ok && warehouseId > 0)
        filter.warehouseId = warehouseId;

    return filter;
}

// 重置筛选器控件
void InventoryPage::resetFilterControls()
{
    if (keywordEdit_)
        keywordEdit_->clear();
    if (warehouseCombo_)
        warehouseCombo_->setCurrentIndex(0);
    if (lowStockCheckBox_)
        lowStockCheckBox_->setChecked(false);
}

// 加载仓库搜索选项
void InventoryPage::loadWarehouseSearchOptions()
{
    if (!masterDataService_) {
        showErrorMessage(QStringLiteral("主数据服务不可用"));
        return;
    }
    if (!warehouseCombo_)
        return;

    warehouseCombo_->setEnabled(false);
    while (warehouseCombo_->count() > 1) {
        warehouseCombo_->removeItem(1);
    }

    // 加载仓库(结果由warehousesListed信号返回,以page为接收者,页面销毁自动断开)
    const QUuid opRequestId = QUuid::createUuid();
    connect(masterDataService_, &MasterDataService::warehousesListed, this,
            [this, opRequestId](QUuid id, const WarehouseListResult& result) {
                if (id != opRequestId) {
                    return;
                }
                if (!result.success) {
                    showErrorMessage(QStringLiteral("加载仓库数据失败"));
                    return;
                }
                if (!result.warehouses.has_value()) {
                    showErrorMessage(QStringLiteral("未返回有效仓库数据"));
                    return;
                }
                if (!warehouseCombo_)
                    return;

                for (const auto& warehouse : result.warehouses.value()) {
                    const QString warehouseName = warehouse.name;
                    const quint32 warehouseId = warehouse.id;
                    if (warehouseId == 0 || warehouseName.trimmed().isEmpty())
                        continue;
                    warehouseCombo_->addItem(warehouseName, warehouseId);
                }
                warehouseCombo_->setEnabled(true);
            });
    masterDataService_->listWarehouses(false, opRequestId);
}

// 更新操作按钮状态
void InventoryPage::updateActions()
{
    const auto selectedDto = selectedBalanceDto();
    const bool loading = (currentPageState_ == InventoryPageState::Loading);
    const bool isError = (currentPageState_ == InventoryPageState::Error);
    const bool hasSelection = selectedDto.has_value();
    const bool canViewDetail = hasSelection && currentPageState_ == InventoryPageState::Ready;

    if (tableView_)
        tableView_->setEnabled(!loading && !isError);
    if (reloadBtn_)
        reloadBtn_->setEnabled(!loading);
    if (detailBtn_)
        detailBtn_->setEnabled(!loading && canViewDetail);

    if (searchBtn_)
        searchBtn_->setEnabled(!loading);
    if (clearSearchBtn_)
        clearSearchBtn_->setEnabled(!loading);
    if (keywordEdit_)
        keywordEdit_->setEnabled(!loading);
    if (warehouseCombo_)
        warehouseCombo_->setEnabled(!loading);
}

// 搜索
void InventoryPage::onSearchClicked()
{
    currentFilter_ = readFilterFromControls();
    currentRequest_.page = 1;
    reloadCurrentPage();
}

// 清除搜索
void InventoryPage::onClearSearchClicked()
{
    resetFilterControls();
    currentFilter_ = {};
    currentRequest_.page = 1;
    reloadCurrentPage();
}

// 重新加载
void InventoryPage::onReloadClicked()
{
    reloadCurrentPage();
}

// 查看流水
void InventoryPage::onDetailClicked()
{
    if (!inventoryService_) {
        showErrorMessage(QStringLiteral("库存服务不可用"));
        return;
    }

    std::optional<InventoryBalanceListItemDto> balanceDto = selectedBalanceDto();
    if (!balanceDto.has_value()) {
        showInformationMessage(QStringLiteral("请选择库存记录"));
        return;
    }

    if (currentPageState_ != InventoryPageState::Ready)
        return;

    const QUuid opRequestId =
        (movementsListedOpRequestId_ = QUuid::createUuid()); // 当前请求的操作ID
    const InventoryMovementQuery query {
        balanceDto->productId,
        balanceDto->warehouseId
    };
    const PageRequest request { 1, 100 };
    pendingMovementQuery_ = query; // 保存查询参数,结果到达时构建弹窗

    inventoryService_->listMovements(query, request, opRequestId);
}
// 库存流水分页结果
void InventoryPage::onMovementsListed(QUuid opRequestId, const MovementPageResult& result)
{
    if (opRequestId != movementsListedOpRequestId_)
        return;

    if (!result.success) {
        showErrorMessage(QStringLiteral("查询库存流水失败: %1")
                             .arg(result.error.has_value()
                                     ? result.error.value().errorMessage
                                     : QStringLiteral("未知错误")));
        return;
    }

    auto* dialog = new InventoryMovementDetailDialog(pendingMovementQuery_, result.page, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}
// 切换仅显示低库存产品
void InventoryPage::onLowStockCheckBoxClicked(bool checked)
{
    currentFilter_.status = checked ? InventoryStatusFilter::lowStockOnly
                                    : InventoryStatusFilter::All;
    currentRequest_.page = 1;
    reloadCurrentPage();
}
