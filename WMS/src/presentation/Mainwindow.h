#pragma once
#include <QLabel>
#include <QMainWindow>
#include <QMenuBar>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolBar>
#include "AuthServices.h"
#include "AuditLogPage.h"
#include "AuditLogService.h"
#include "InboundPage.h"
#include "InventoryPage.h"
#include "LoginConfig.h"
#include "OutboundPage.h"
#include "ProductPage.h"
namespace Ui {
class MainWindow;
}
constexpr int WINDOWHEIGHT = 600;
constexpr int WINDOWWIDTH = 800;
enum class PageIndex {
    InboundPageIndex = 0,
    OutboundPageIndex,
    ProductPageIndex,
    InventoryPageIndex,
    AuditLogPageIndex
};
class Mainwindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit Mainwindow(MasterDataService* masterDataService_,
                        AuthService* authService_,
                        ProductService* productService_,
                        InboundService* inboundService_,
                        OutboundService* outboundService_,
                        InventoryService* inventoryService_,
                        AuditLogService* auditLogService_,
                        const LoginConfig& loginConfig_,
                        QWidget* parent = nullptr);

    ~Mainwindow();

    // 界面状态函数
    void setAuthenticatedUi(bool authenticated);
    // 导航页权限更新
    void updateNavigatorAction();
signals:
    void pageChanged(); // 页面切换信号
private slots:
    void Logout();               // 登出
    void switchToInboundPage();  // 切换到入库
    void switchToOutboundPage(); // 切换到出库
    void switchToProductPage();  // 切换到产品
    void switchToInventoryPage(); // 切换到库存页
    void switchToAuditLogPage(); // 切换到审计日志页
private:
    // UI
    Ui::MainWindow* ui{nullptr};
    // 服务
    AuthService* authService { nullptr };
    ProductService* productService { nullptr };
    InboundService* inboundService { nullptr };
    OutboundService* outboundService { nullptr };
    MasterDataService* masterDataService { nullptr };
    InventoryService* inventoryService{nullptr};
    AuditLogService* auditLogService{nullptr};
    // 调度页面
    QStackedWidget* stack{nullptr};
    // 页面
    InboundPage* inboundPage{nullptr};
    OutboundPage* outboundPage{nullptr};
    ProductPage* productPage{nullptr};
    InventoryPage* inventoryPage{nullptr};
    AuditLogPage* auditLogPage{nullptr};
    // 用户标签
    QLabel* userLabel{nullptr};
    // 工具栏
    QToolBar* navigatorBar{nullptr};

    // 行为
    QAction* actInbound{nullptr};
    QAction* actOutbound{nullptr};
    QAction* actProduct{nullptr};
    QAction* actLogout{nullptr};
    QAction* actInventory{nullptr};
    QAction* actAuditLog{nullptr};

    // 登录配置（登出时重新弹出登录框需要）
    LoginConfig loginConfig;

    // 登录成功后初始化各页面
    void initializePages();
};
