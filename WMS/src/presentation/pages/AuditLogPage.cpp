#include "AuditLogPage.h"
#include "ui_AuditLogPage.h"
#include <QDate>
#include <QDateTime>
#include <QHeaderView>
#include <QMessageBox>
#include <QPointer>
#include <QTime>

AuditLogPage::AuditLogPage(QWidget* parent)
    : QWidget(parent)
{
}

// 初始化
void AuditLogPage::init(AuditLogService* auditLogService, AuditLogTableModel* tableModel)
{
    ui = new Ui::AuditLogPage;
    auditLogService_ = auditLogService;
    tableModel_ = tableModel;

    // 连接审计日志服务的结果信号
    connectAuditLogServiceSignals();

    ui->setupUi(this);
    if (!auditLogService_ || !tableModel_) {
        showErrorMessage(QStringLiteral("审计日志页初始化失败,相关服务/模型异常"));
        return;
    }
    setWindowTitle(QStringLiteral("审计日志页"));
    if (auditLogService_) {
        currentUser_ = auditLogService_->currentUser();
    }
    this->setObjectName(QStringLiteral("AuditLogPage"));

    // 搜索控件
    keywordEdit_ = ui->AuditLogPage_keywordEdit;
    operatorEdit_ = ui->AuditLogPage_operatorEdit;

    actionCombo_ = ui->AuditLogPage_actionCombo;
    actionCombo_->setPlaceholderText(QStringLiteral("请选择操作"));
    actionCombo_->addItem(QStringLiteral("所有操作"), QVariant());
    actionCombo_->addItem(QStringLiteral("登录"), QStringLiteral("login"));
    actionCombo_->addItem(QStringLiteral("登出"), QStringLiteral("logout"));
    actionCombo_->addItem(QStringLiteral("创建"), QStringLiteral("create"));
    actionCombo_->addItem(QStringLiteral("更新"), QStringLiteral("update"));
    actionCombo_->addItem(QStringLiteral("确认"), QStringLiteral("confirm"));
    actionCombo_->addItem(QStringLiteral("取消"), QStringLiteral("cancel"));
    actionCombo_->addItem(QStringLiteral("禁用"), QStringLiteral("disable"));
    actionCombo_->addItem(QStringLiteral("导出"), QStringLiteral("export"));
    actionCombo_->setCurrentIndex(0);

    targetTypeCombo_ = ui->AuditLogPage_targetTypeCombo;
    targetTypeCombo_->setPlaceholderText(QStringLiteral("请选择目标类型"));
    targetTypeCombo_->addItem(QStringLiteral("所有类型"), QVariant());
    targetTypeCombo_->addItem(QStringLiteral("用户"), QStringLiteral("user"));
    targetTypeCombo_->addItem(QStringLiteral("入库单"), QStringLiteral("inbound"));
    targetTypeCombo_->addItem(QStringLiteral("出库单"), QStringLiteral("outbound"));
    targetTypeCombo_->addItem(QStringLiteral("产品"), QStringLiteral("product"));
    targetTypeCombo_->addItem(QStringLiteral("仓库"), QStringLiteral("warehouse"));
    targetTypeCombo_->addItem(QStringLiteral("分类"), QStringLiteral("category"));
    targetTypeCombo_->addItem(QStringLiteral("库存"), QStringLiteral("inventory"));
    targetTypeCombo_->setCurrentIndex(0);

    searchBtn_ = ui->AuditLogPage_searchBtn;
    clearSearchBtn_ = ui->AuditLogPage_clearSearchBtn;
    connect(searchBtn_, &QPushButton::clicked, this, &AuditLogPage::onSearchClicked);
    connect(keywordEdit_, &QLineEdit::returnPressed, this, &AuditLogPage::onSearchClicked);
    connect(clearSearchBtn_, &QPushButton::clicked, this, &AuditLogPage::onClearSearchClicked);

    // 时间筛选控件(由复选框控制是否启用)
    fromCheck_ = ui->AuditLogPage_fromCheck;
    toCheck_ = ui->AuditLogPage_toCheck;
    fromEdit_ = ui->AuditLogPage_fromEdit;
    toEdit_ = ui->AuditLogPage_toEdit;
    fromEdit_->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    toEdit_->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    fromEdit_->setCalendarPopup(true);
    toEdit_->setCalendarPopup(true);
    fromEdit_->setDateTime(QDateTime(QDate(2000, 1, 1), QTime(0, 0, 0)));
    toEdit_->setDateTime(QDateTime::currentDateTime());
    connect(fromCheck_, &QCheckBox::toggled, this, [this](bool) { updateActions(); });
    connect(toCheck_, &QCheckBox::toggled, this, [this](bool) { updateActions(); });

    // 表格视图
    emptyLabel_ = ui->AuditLogPage_emptyLabel;
    tableView_ = ui->AuditLogPage_tableView;
    tableView_->setModel(tableModel_);
    tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView_->setSelectionMode(QAbstractItemView::SingleSelection);
    tableView_->horizontalHeader()->setStretchLastSection(true);
    tableView_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::IdColumn), 80);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::CreateAtColumn), 160);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::UserNameColumn), 110);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::ActionColumn), 80);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::TargetTypeColumn), 100);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::TargetIdColumn), 90);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::JsonDetailColumn), 240);

    selectionModel_ = tableView_->selectionModel();
    reloadBtn_ = ui->AuditLogPage_reloadBtn;
    detailBtn_ = ui->AuditLogPage_detailBtn;

    // 分页导航
    pageNavigator_ = ui->AuditLogPage_pageNavigator;

    // 信号槽连接
    connect(reloadBtn_, &QPushButton::clicked, this, &AuditLogPage::onReloadClicked);
    connect(detailBtn_, &QPushButton::clicked, this, &AuditLogPage::onDetailClicked);
    connect(tableView_, &QTableView::doubleClicked, this, &AuditLogPage::onDetailClicked);
    if (selectionModel_) {
        connect(selectionModel_, &QItemSelectionModel::selectionChanged, this, [this]() {
            updateActions();
        });
    }
    connect(pageNavigator_, &PageNavigator::pageChanged, this, [this](int page) {
        goToPage(page);
    });

    // 加载数据
    reloadCurrentPage();
    updateActions();
}

// 构造+初始化
AuditLogPage::AuditLogPage(AuditLogService* auditLogService,
    AuditLogTableModel* tableModel,
    QWidget* parent)
    : QWidget(parent)
    , ui(new Ui::AuditLogPage)
    , auditLogService_(auditLogService)
    , tableModel_(tableModel)
{
    // 连接审计日志服务的结果信号
    connectAuditLogServiceSignals();

    ui->setupUi(this);
    if (!auditLogService_ || !tableModel_) {
        showErrorMessage(QStringLiteral("审计日志页初始化失败,相关服务/模型异常"));
        return;
    }
    setWindowTitle(QStringLiteral("审计日志页"));
    if (auditLogService_) {
        currentUser_ = auditLogService_->currentUser();
    }
    this->setObjectName(QStringLiteral("AuditLogPage"));

    // 搜索控件
    keywordEdit_ = ui->AuditLogPage_keywordEdit;
    operatorEdit_ = ui->AuditLogPage_operatorEdit;

    actionCombo_ = ui->AuditLogPage_actionCombo;
    actionCombo_->setPlaceholderText(QStringLiteral("请选择操作"));
    actionCombo_->addItem(QStringLiteral("所有操作"), QVariant());
    actionCombo_->addItem(QStringLiteral("登录"), QStringLiteral("login"));
    actionCombo_->addItem(QStringLiteral("登出"), QStringLiteral("logout"));
    actionCombo_->addItem(QStringLiteral("创建"), QStringLiteral("create"));
    actionCombo_->addItem(QStringLiteral("更新"), QStringLiteral("update"));
    actionCombo_->addItem(QStringLiteral("确认"), QStringLiteral("confirm"));
    actionCombo_->addItem(QStringLiteral("取消"), QStringLiteral("cancel"));
    actionCombo_->addItem(QStringLiteral("禁用"), QStringLiteral("disable"));
    actionCombo_->addItem(QStringLiteral("导出"), QStringLiteral("export"));
    actionCombo_->setCurrentIndex(0);

    targetTypeCombo_ = ui->AuditLogPage_targetTypeCombo;
    targetTypeCombo_->setPlaceholderText(QStringLiteral("请选择目标类型"));
    targetTypeCombo_->addItem(QStringLiteral("所有类型"), QVariant());
    targetTypeCombo_->addItem(QStringLiteral("用户"), QStringLiteral("user"));
    targetTypeCombo_->addItem(QStringLiteral("入库单"), QStringLiteral("inbound"));
    targetTypeCombo_->addItem(QStringLiteral("出库单"), QStringLiteral("outbound"));
    targetTypeCombo_->addItem(QStringLiteral("产品"), QStringLiteral("product"));
    targetTypeCombo_->addItem(QStringLiteral("仓库"), QStringLiteral("warehouse"));
    targetTypeCombo_->addItem(QStringLiteral("分类"), QStringLiteral("category"));
    targetTypeCombo_->addItem(QStringLiteral("库存"), QStringLiteral("inventory"));
    targetTypeCombo_->setCurrentIndex(0);

    searchBtn_ = ui->AuditLogPage_searchBtn;
    clearSearchBtn_ = ui->AuditLogPage_clearSearchBtn;
    connect(searchBtn_, &QPushButton::clicked, this, &AuditLogPage::onSearchClicked);
    connect(keywordEdit_, &QLineEdit::returnPressed, this, &AuditLogPage::onSearchClicked);
    connect(clearSearchBtn_, &QPushButton::clicked, this, &AuditLogPage::onClearSearchClicked);

    // 时间筛选控件(由复选框控制是否启用)
    fromCheck_ = ui->AuditLogPage_fromCheck;
    toCheck_ = ui->AuditLogPage_toCheck;
    fromEdit_ = ui->AuditLogPage_fromEdit;
    toEdit_ = ui->AuditLogPage_toEdit;
    fromEdit_->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    toEdit_->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    fromEdit_->setCalendarPopup(true);
    toEdit_->setCalendarPopup(true);
    fromEdit_->setDateTime(QDateTime(QDate(2000, 1, 1), QTime(0, 0, 0)));
    toEdit_->setDateTime(QDateTime::currentDateTime());
    connect(fromCheck_, &QCheckBox::toggled, this, [this](bool) { updateActions(); });
    connect(toCheck_, &QCheckBox::toggled, this, [this](bool) { updateActions(); });

    // 表格视图
    emptyLabel_ = ui->AuditLogPage_emptyLabel;
    tableView_ = ui->AuditLogPage_tableView;
    tableView_->setModel(tableModel_);
    tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView_->setSelectionMode(QAbstractItemView::SingleSelection);
    tableView_->horizontalHeader()->setStretchLastSection(true);
    tableView_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::IdColumn), 80);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::CreateAtColumn), 160);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::UserNameColumn), 110);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::ActionColumn), 80);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::TargetTypeColumn), 100);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::TargetIdColumn), 90);
    tableView_->setColumnWidth(static_cast<int>(AuditLogTableModel::Column::JsonDetailColumn), 240);

    selectionModel_ = tableView_->selectionModel();
    reloadBtn_ = ui->AuditLogPage_reloadBtn;
    detailBtn_ = ui->AuditLogPage_detailBtn;

    // 分页导航
    pageNavigator_ = ui->AuditLogPage_pageNavigator;

    // 信号槽连接
    connect(reloadBtn_, &QPushButton::clicked, this, &AuditLogPage::onReloadClicked);
    connect(detailBtn_, &QPushButton::clicked, this, &AuditLogPage::onDetailClicked);
    connect(tableView_, &QTableView::doubleClicked, this, &AuditLogPage::onDetailClicked);
    if (selectionModel_) {
        connect(selectionModel_, &QItemSelectionModel::selectionChanged, this, [this]() {
            updateActions();
        });
    }
    connect(pageNavigator_, &PageNavigator::pageChanged, this, [this](int page) {
        goToPage(page);
    });

    // 加载数据
    reloadCurrentPage();
    updateActions();
}

AuditLogPage::~AuditLogPage()
{
    delete ui;
}
// 连接审计日志服务的结果信号
void AuditLogPage::connectAuditLogServiceSignals()
{
    if (!auditLogService_)
        return;
    connect(auditLogService_, &AuditLogService::auditLogsListed, this,
        &AuditLogPage::onAuditLogsListed, Qt::UniqueConnection);
}

// 将错误映射为标题
QString AuditLogPage::errorToTitle(const AppError& error) const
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
void AuditLogPage::showOperationError(const AppError& error)
{
    if (!error.errorMessage.isEmpty()) {
        if (error.category == AppErrorCategory::Database || error.category == AppErrorCategory::System)
            log_.error(QStringLiteral("操作错误: %1").arg(error.errorMessage));
        else
            log_.warning(QStringLiteral("操作错误: %1").arg(error.errorMessage));
        QMessageBox::warning(this, QStringLiteral("AuditLogPage: ") + errorToTitle(error), error.errorMessage);
    }
}

// 显示错误消息
void AuditLogPage::showErrorMessage(const QString& message)
{
    if (!message.isEmpty()) {
        log_.warning(QStringLiteral("错误提示: %1").arg(message));
        QMessageBox::warning(this, QStringLiteral("AuditLogPage: 错误"), message);
    }
}

// 显示信息消息
void AuditLogPage::showInformationMessage(const QString& message)
{
    if (!message.isEmpty())
        QMessageBox::information(this, QStringLiteral("AuditLogPage: 信息"), message);
}

// 设置当前页的状态
void AuditLogPage::setPageState(AuditLogPageState state)
{
    currentPageState_ = state;
    if (pageNavigator_)
        pageNavigator_->setLoading(currentPageState_ == AuditLogPageState::Loading);
    if (emptyLabel_)
        emptyLabel_->setVisible(currentPageState_ == AuditLogPageState::Empty);
    updateActions();
}

// 设置当前用户
void AuditLogPage::setCurrentUser(const AuthenticatedUser& user)
{
    if (auditLogService_)
        auditLogService_->setCurrentUser(user);
    currentUser_ = user;
    updateActions();
}

// 清除当前用户
void AuditLogPage::clearCurrentUser()
{
    if (auditLogService_)
        auditLogService_->clearCurrentUser();
    currentUser_ = std::nullopt;
    if (tableModel_)
        tableModel_->clear();
    updateActions();
}

// 重新加载当前页面(最新请求为准)
void AuditLogPage::goToPage(int page)
{
    currentRequest_.page = qMax(1, page);
    if (tableModel_ && tableModel_->switchToPage(currentRequest_.page)) {
        setPageState(tableModel_->rowCount() == 0 ? AuditLogPageState::Empty : AuditLogPageState::Ready);
        if (pageNavigator_)
            pageNavigator_->updatePageInfo(tableModel_->page(), tableModel_->totalPages());
        return;
    }
    fetchCurrentWindow();
}
void AuditLogPage::reloadCurrentPage()
{
    if (tableModel_)
        tableModel_->invalidateCache();
    fetchCurrentWindow();
}
void AuditLogPage::fetchCurrentWindow()
{
    const QUuid opRequestId =
        (auditLogsListedOpRequestId_ = QUuid::createUuid()); // 当前请求的操作ID
    if (!auditLogService_) {
        setPageState(AuditLogPageState::Error);
        showErrorMessage(QStringLiteral("审计日志服务不可用"));
        return;
    }
    if (!tableModel_) {
        setPageState(AuditLogPageState::Error);
        showErrorMessage(QStringLiteral("表格模型不可用"));
        return;
    }
    setPageState(AuditLogPageState::Loading);
    const PageRequest blockRequest = PagedWindowCache<AuditLogListItemDto>::makeBlockRequest(currentRequest_.page, currentRequest_.pageSize);
    auditLogService_->listAuditLogs(currentFilter_, blockRequest, opRequestId);
}
// 审计日志分页结果
void AuditLogPage::onAuditLogsListed(QUuid opRequestId, const AuditLogPageResult& result)
{
    if (opRequestId != auditLogsListedOpRequestId_) // 以最新请求为准
        return;

    if (!result.success) {
        setPageState(AuditLogPageState::Error);
        if (result.error.has_value())
            showOperationError(result.error.value());
        else
            showErrorMessage(QStringLiteral("查询审计日志失败"));
        return;
    }

    tableModel_->setWindow(result.page, currentRequest_.page, currentRequest_.pageSize);
    if (tableModel_->rowCount() == 0) {
        setPageState(AuditLogPageState::Empty);
        pageNavigator_->updatePageInfo(tableModel_->page(), tableModel_->totalPages());
        return;
    }
    setPageState(AuditLogPageState::Ready);
    pageNavigator_->updatePageInfo(tableModel_->page(), tableModel_->totalPages());
}

// 获取选中的审计日志
std::optional<AuditLogListItemDto> AuditLogPage::selectedAuditLogDto() const
{
    if (!tableView_ || !tableModel_ || !selectionModel_)
        return std::nullopt;

    const QModelIndexList selectedRows = selectionModel_->selectedRows();
    if (selectedRows.isEmpty())
        return std::nullopt;

    const int row = selectedRows.first().row();
    const AuditLogListItemDto item = tableModel_->itemAt(row);
    if (item.id == 0)
        return std::nullopt;
    return item;
}

// 从控件读取筛选器
AuditLogFilter AuditLogPage::readFilterFromControls() const
{
    AuditLogFilter filter;
    if (!keywordEdit_ || !operatorEdit_ || !actionCombo_ || !targetTypeCombo_
        || !fromEdit_ || !toEdit_)
        return filter;

    filter.keyword = keywordEdit_->text().trimmed();
    filter.userName = operatorEdit_->text().trimmed();

    const QVariant actionData = actionCombo_->currentData();
    if (actionData.isValid() && !actionData.isNull())
        filter.action = actionData.toString();

    const QVariant targetTypeData = targetTypeCombo_->currentData();
    if (targetTypeData.isValid() && !targetTypeData.isNull())
        filter.targetType = targetTypeData.toString();

    // 时间筛选:仅当对应复选框启用时参与过滤
    if (fromCheck_ && fromCheck_->isChecked() && fromEdit_)
        filter.from = fromEdit_->dateTime();
    if (toCheck_ && toCheck_->isChecked() && toEdit_)
        filter.to = toEdit_->dateTime();

    return filter;
}

// 重置筛选器控件
void AuditLogPage::resetFilterControls()
{
    if (keywordEdit_)
        keywordEdit_->clear();
    if (operatorEdit_)
        operatorEdit_->clear();
    if (actionCombo_)
        actionCombo_->setCurrentIndex(0);
    if (targetTypeCombo_)
        targetTypeCombo_->setCurrentIndex(0);
    if (fromCheck_)
        fromCheck_->setChecked(false);
    if (toCheck_)
        toCheck_->setChecked(false);
}

// 更新操作按钮状态
void AuditLogPage::updateActions()
{
    const auto selectedDto = selectedAuditLogDto();
    const bool loading = (currentPageState_ == AuditLogPageState::Loading);
    const bool isError = (currentPageState_ == AuditLogPageState::Error);
    const bool hasSelection = selectedDto.has_value();
    const bool canViewDetail = hasSelection && currentPageState_ == AuditLogPageState::Ready;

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
    if (operatorEdit_)
        operatorEdit_->setEnabled(!loading);
    if (actionCombo_)
        actionCombo_->setEnabled(!loading);
    if (targetTypeCombo_)
        targetTypeCombo_->setEnabled(!loading);
    if (fromCheck_)
        fromCheck_->setEnabled(!loading);
    if (toCheck_)
        toCheck_->setEnabled(!loading);
    // 时间输入框的启用状态跟随复选框(加载中整体禁用)
    if (fromEdit_)
        fromEdit_->setEnabled(!loading && fromCheck_ && fromCheck_->isChecked());
    if (toEdit_)
        toEdit_->setEnabled(!loading && toCheck_ && toCheck_->isChecked());
}

// 搜索
void AuditLogPage::onSearchClicked()
{
    currentFilter_ = readFilterFromControls();
    currentRequest_.page = 1;
    reloadCurrentPage();
}

// 清除搜索
void AuditLogPage::onClearSearchClicked()
{
    resetFilterControls();
    currentFilter_ = {};
    currentRequest_.page = 1;
    reloadCurrentPage();
}

// 重新加载
void AuditLogPage::onReloadClicked()
{
    reloadCurrentPage();
}

// 查看详情
void AuditLogPage::onDetailClicked()
{
    if (!auditLogService_) {
        showErrorMessage(QStringLiteral("审计日志服务不可用"));
        return;
    }
    if (!auditLogService_->hasPermission(Permission::ViewAuditLogs)) {
        showOperationError(AppError::permissionDenied());
        return;
    }

    std::optional<AuditLogListItemDto> logDto = selectedAuditLogDto();
    if (!logDto.has_value()) {
        showInformationMessage(QStringLiteral("请选择审计日志"));
        return;
    }
    if (currentPageState_ != AuditLogPageState::Ready)
        return;

    auto* dialog = new AuditLogDetailDialog(logDto.value(), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}
