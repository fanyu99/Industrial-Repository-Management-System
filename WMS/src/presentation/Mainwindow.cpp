#include "Mainwindow.h"
#include <QAction>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QSplitter>
#include <QVBoxLayout>
#include "LoginPage.h"
#include "ServiceManager.h"
#include "ui_Mainwindow.h"
Mainwindow::Mainwindow(ServiceManager &serviceManager,
                       const LoginConfig &loginConfig_,
                       QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , authService(serviceManager.getService<AuthService>(ServiceType::Auth))
    , productService(serviceManager.getService<ProductService>(ServiceType::Product))
    , inboundService(serviceManager.getService<InboundService>(ServiceType::Inbound))
    , outboundService(serviceManager.getService<OutboundService>(ServiceType::Outbound))
    , masterDataService(serviceManager.getService<MasterDataService>(ServiceType::MasterData))
    , inventoryService(serviceManager.getService<InventoryService>(ServiceType::Inventory))
    , auditLogService(serviceManager.getService<AuditLogService>(ServiceType::Audit))
    , loginConfig(loginConfig_)
{
    ui->setupUi(this);
    this->setObjectName(QStringLiteral("MainWindow"));

    // 堆叠窗口
    stack = ui->stack;
    stack->setObjectName(QStringLiteral("MainWindow_stack"));

    // 用户标签
    userLabel = ui->userLabel;
    userLabel->setObjectName(QStringLiteral("MainWindow_userLabel"));
    userLabel->setVisible(false);
    statusBar()->addPermanentWidget(userLabel);

    // 创建导航工具栏
    navigatorBar = ui->navigatorBar;
    navigatorBar->setObjectName(QStringLiteral("MainWindow_navigatorBar"));
    navigatorBar->setMovable(false);

    // 添加Action
    actInbound = navigatorBar->addAction("入库");
    actOutbound = navigatorBar->addAction("出库");
    actProduct = navigatorBar->addAction("产品");
    actInventory = navigatorBar->addAction("库存");
    actAuditLog = navigatorBar->addAction("审计日志");
    actLogout = navigatorBar->addAction("登出");
    actInbound->setCheckable(true);
    actOutbound->setCheckable(true);
    actProduct->setCheckable(true);
    actInventory->setCheckable(true);
    actAuditLog->setCheckable(true);
    actLogout->setCheckable(true);

    connect(actInbound, &QAction::triggered, this, &Mainwindow::switchToInboundPage);
    connect(actOutbound, &QAction::triggered, this, &Mainwindow::switchToOutboundPage);
    connect(actProduct, &QAction::triggered, this, &Mainwindow::switchToProductPage);
    connect(actInventory, &QAction::triggered, this, &Mainwindow::switchToInventoryPage);
    connect(actAuditLog, &QAction::triggered, this, &Mainwindow::switchToAuditLogPage);
    connect(actLogout, &QAction::triggered, this, &Mainwindow::Logout);
    connect(this, &Mainwindow::pageChanged, this, &Mainwindow::updateNavigatorAction);

    // 初始未登录状态，隐藏主窗口
    this->setAuthenticatedUi(false);
    this->hide();

    // 弹出登录对话框（模态）
    LoginPage loginDialog(authService, loginConfig, this);
    if (loginDialog.exec() == QDialog::Accepted) {
        initializePages();
        this->show();
    } else {
        log_.info(QStringLiteral("用户取消登录,主窗口关闭"));
        this->close();
        return;
    }
}

Mainwindow::~Mainwindow() { }

// 设置登录状态下的UI(导航栏/标题/用户标签)
void Mainwindow::setAuthenticatedUi(bool authenticated)
{
    // 导航栏
    if (navigatorBar)
        navigatorBar->setVisible(authenticated);
    // 标题
    if (authenticated)
        setWindowTitle(QStringLiteral("仓库管理系统"));
    else
        setWindowTitle(QStringLiteral("仓库管理系统---登录"));
    // 显示用户信息
    const auto user = authService ? authService->currentUser() : std::nullopt;
    if (userLabel && user.has_value() && authenticated) {
        userLabel->setText(QStringLiteral("%1用户: %2 (%3)")
                               .arg(user->roleToString())
                               .arg(user->userName)
                               .arg(user->realName));
    } else if (!authenticated && userLabel)
        userLabel->clear();
    if (userLabel)
        userLabel->setVisible(authenticated);
}
// 导航页权限更新
void Mainwindow::updateNavigatorAction()
{
    if (!authService || !navigatorBar)
        return;

    const bool authenticated = authService->isAuthenticated();
    const PageIndex index = static_cast<PageIndex>(stack ? stack->currentIndex() : 0);

    if (actInbound) {
        const auto error = authService->authorize(Permission::ViewInboundOrders);
        actInbound->setEnabled(authenticated && !error.has_value());
        actInbound->setChecked(index == PageIndex::InboundPageIndex);
    }
    if (actOutbound) {
        const auto error = authService->authorize(Permission::ViewOutboundOrders);
        actOutbound->setEnabled(authenticated && !error.has_value());
        actOutbound->setChecked(index == PageIndex::OutboundPageIndex);
    }
    if (actProduct) {
        const auto error = authService->authorize(Permission::ViewProducts);
        actProduct->setEnabled(authenticated && !error.has_value());
        actProduct->setChecked(index == PageIndex::ProductPageIndex);
    }
    if (actInventory) {
        const auto error = inventoryService->authorize(Permission::ViewInventory);
        actInventory->setEnabled(authenticated && !error.has_value());
        actInventory->setChecked(index == PageIndex::InventoryPageIndex);
    }
    if (actAuditLog) {
        const auto error = auditLogService->authorize(Permission::ViewAuditLogs);
        actAuditLog->setEnabled(authenticated && !error.has_value());
        actAuditLog->setChecked(index == PageIndex::AuditLogPageIndex);
    }
    if (actLogout) {
        actLogout->setEnabled(authenticated);
        actLogout->setChecked(false);
    }
}

// 登录成功后初始化各页面
void Mainwindow::initializePages()
{
    if (!authService || !ui)
        return;
    const auto user = authService->currentUser();
    if (!user.has_value() || !masterDataService || !stack || !productService
        || !inboundService || !outboundService || !auditLogService)
        return;

    // 初始化/更新各页面
    if (!productPage) {
        productPage = ui->productPage;
        productPage->init(productService, masterDataService, new ProductTableModel(this));
    } else {
        productPage->setCurrentUser(user.value());
    }
    if (!inboundPage) {
        inboundPage = ui->inboundPage;
        inboundPage->init(inboundService,
                          productService,
                          masterDataService,
                          new InboundTableModel(this));
    } else {
        inboundPage->setCurrentUser(user.value());
    }
    if (!outboundPage) {
        outboundPage = ui->outboundPage;
        outboundPage->init(outboundService,
                           productService,
                           masterDataService,
                           new OutboundTableModel(this));
    } else {
        outboundPage->setCurrentUser(user.value());
    }
    if (!inventoryPage) {
        inventoryPage = ui->inventoryPage;
        inventoryPage->init(inventoryService, masterDataService, new InventoryTableModel(this));
    } else {
        inventoryPage->setCurrentUser(user.value());
    }
    if (!auditLogPage) {
        auditLogPage = ui->auditLogPage;
        auditLogPage->init(auditLogService, new AuditLogTableModel(this));
    } else {
        auditLogPage->setCurrentUser(user.value());
    }

    this->setAuthenticatedUi(true);
    this->updateNavigatorAction();

    stack->setCurrentIndex(static_cast<int>(PageIndex::InboundPageIndex));
    emit pageChanged();
}

// 登出
void Mainwindow::Logout()
{
    const auto result = QMessageBox::question(this,
        QStringLiteral("确认登出"),
        QStringLiteral("确定要退出当前账号吗?"));
    if (result != QMessageBox::Yes)
        return;
    QString prevUserName = authService->currentUser().has_value()
                               ? authService->currentUser()->userName
                               : QString();

    if (authService)
        authService->logout();

    log_.info(QStringLiteral("用户登出: userName=%1").arg(prevUserName));

    this->setAuthenticatedUi(false);
    if (inboundPage)
        inboundPage->clearCurrentUser();
    if (outboundPage)
        outboundPage->clearCurrentUser();
    if (productPage)
        productPage->clearCurrentUser();
    if (inventoryPage)
        inventoryPage->clearCurrentUser();
    if (auditLogPage)
        auditLogPage->clearCurrentUser();

    if (navigatorBar) {
        for (auto act : navigatorBar->actions()) {
            act->setChecked(false);
        }
    }

    statusBar()->clearMessage();
    this->updateNavigatorAction();
    emit pageChanged();

    // 隐藏主窗口，重新弹出登录对话框
    this->hide();

    LoginPage loginDialog(authService, loginConfig, this, prevUserName);
    if (loginDialog.exec() == QDialog::Accepted) {
        initializePages();
        this->show();
    } else {
        this->close();
    }
}

// 切换到入库
void Mainwindow::switchToInboundPage()
{
    if (!authService || !authService->isAuthenticated() || !ui || !stack)
        return;
    stack->setCurrentIndex(static_cast<int>(PageIndex::InboundPageIndex));
    inboundPage->reloadCurrentPage();
    emit pageChanged();
}

// 切换到出库
void Mainwindow::switchToOutboundPage()
{
    if (!authService || !authService->isAuthenticated() || !ui || !stack)
        return;
    stack->setCurrentIndex(static_cast<int>(PageIndex::OutboundPageIndex));
    outboundPage->reloadCurrentPage();
    emit pageChanged();
}

// 切换到产品
void Mainwindow::switchToProductPage()
{
    if (!authService || !authService->isAuthenticated() || !stack || !ui)
        return;

    stack->setCurrentIndex(static_cast<int>(PageIndex::ProductPageIndex));
    productPage->reloadCurrentPage();
    emit pageChanged();
}
// 切换到库存
void Mainwindow::switchToInventoryPage()
{
    if (!authService || !authService->isAuthenticated() || !stack || !ui)
        return;
    stack->setCurrentIndex(static_cast<int>(PageIndex::InventoryPageIndex));
    inventoryPage->reloadCurrentPage();
    emit pageChanged();
}
// 切换到审计日志
void Mainwindow::switchToAuditLogPage()
{
    if (!authService || !authService->isAuthenticated() || !stack || !ui)
        return;
    stack->setCurrentIndex(static_cast<int>(PageIndex::AuditLogPageIndex));
    auditLogPage->reloadCurrentPage();
    emit pageChanged();
}
