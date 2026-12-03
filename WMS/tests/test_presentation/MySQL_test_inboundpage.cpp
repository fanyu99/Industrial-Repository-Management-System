// MySQL_test_inboundpage.cpp
//
// 真实链路手动验证: MySqlInboundRepository -> InboundService -> InboundPage -> InboundEditDialog
//
// 目的: 弥补 FakeInboundRepository 覆盖不到的 SQL/DTO 映射与对话框异步加载风险。
//   1. InboundPage 真实列表加载(MySqlInboundRepository::listOrders 的 SQL/DTO 映射)。
//   2. InboundEditDialog 的“仅显示活跃仓库”CheckBox 动态刷新: 切换复选框触发
//      MasterDataService::listWarehouses 真实异步重新加载,仓库下拉框刷新且能回显。
//   3. 数据加载期间 OK 按钮保持禁用(beginWarehouseReload -> 状态置 Loading -> syncOptionControls),
//      加载成功后 OK 恢复启用(finishWarehouseReload(true))。
//   4. 仓库加载失败时 OK 始终保持禁用: 用一个"故障执行器"(错误端口)构造真实
//      MasterDataService/MySqlMasterDataRepository,listWarehouses 提交到 Failed 状态的
//      执行器被立即拒绝 -> 回调失败 -> finishWarehouseReload(false) -> OK 保持禁用。
//   5. 产品选项 activeOnly=false 的真实 MySQL 查询: 验证 MySqlProductRepository::listProductOptions
//      在 activeOnly=false 时不添加 WHERE is_active = :activeOnly 子句,SQL 直接
//      ORDER BY name,code ASC,能返回禁用产品。覆盖 SQL 参数绑定分支。
//
// 说明:
//   - 非自动化测试,需手动验证。运行后弹出窗口,入库订单列表从 MySQL 自动加载。
//   - 点击 “🔍 创建对话框(CheckBox动态刷新)” 打开创建对话框,观察仓库下拉框加载、
//     OK 按钮禁用/启用切换,以及切换“仅显示活跃仓库”复选框后的动态刷新。
//   - 点击 “🔍 仓库加载失败(OK保持禁用)” 打开创建对话框,仓库加载走故障执行器,
//     核对 OK 按钮是否始终保持禁用(无法点击确认)。
//   - 所有诊断信息(连接探针 / 完整错误 / OK 状态 / 仓库列表)都输出到窗口底部的
//     “诊断日志”面板(GUI)。
//
// 构建提示(由使用者自行在 tests/test_presentation/CMakeLists.txt 添加目标,无需修改源码):
//   qt_add_executable(mysql_test_inboundpage MySQL_test_inboundpage.cpp)
//   target_link_libraries(mysql_test_inboundpage PRIVATE
//       WmsPages WmsInboundRepository WmsMasterDataRepository WmsMasterDataServices
//       WmsDatabase WmsConfigManager
//       Qt6::Core Qt6::Widgets Qt6::Sql)

#include "AuthenticatedUser.h"
#include "DatabaseExecutor.h"
#include "DatabaseTypes.h"
#include "InboundDto.h"
#include "InboundEditDialog.h"
#include "InboundOrder.h"
#include "InboundPage.h"
#include "InboundService.h"
#include "InboundTableModel.h"
#include "MasterDataService.h"
#include "MySqlInboundRepository.h"
#include "MySqlMasterDataRepository.h"
#include "MySqlProductRepository.h"
#include "PageNavigator.h"
#include "ProductService.h"
#include "Role.h"
#include "SessionManager.h"

#include <QApplication>
#include <memory>
#include <utility>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QFile>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QList>
#include <QMessageBox>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QTableView>
#include <QTextEdit>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>
#include <QtCore/QDebug>
#include <QtCore/QStringList>
#include <QtCore/QVector>

// 向上查找并读取 config.ini 中的数据库配置(与 test_database_transaction 一致的做法)。
static DatabaseConfig readDatabaseConfig(QString* usedPath = nullptr)
{
    const QStringList candidates = {
        QStringLiteral("config.ini"),
        QStringLiteral("../config.ini"),
        QStringLiteral("../../config.ini"),
        QStringLiteral("../../../config.ini"),
        QStringLiteral("../../../../config.ini"),
        QStringLiteral("../../../../../config.ini"),
    };
    QString path;
    for (const auto& c : candidates) {
        if (QFile::exists(c)) {
            path = c;
            break;
        }
    }
    if (path.isEmpty()) {
        return {};
    }
    if (usedPath)
        *usedPath = path;

    QSettings settings(path, QSettings::IniFormat);
    settings.beginGroup(QStringLiteral("Database"));
    DatabaseConfig config;
    config.qtDriver = settings.value(QStringLiteral("qtDriver")).toString();
    config.odbcDriver = settings.value(QStringLiteral("odbcDriver")).toString();
    config.hostName = settings.value(QStringLiteral("hostName")).toString();
    config.port = settings.value(QStringLiteral("port")).toInt();
    config.userName = settings.value(QStringLiteral("userName")).toString();
    config.password = settings.value(QStringLiteral("password")).toString();
    config.databaseName = settings.value(QStringLiteral("databaseName")).toString();
    config.connectionTimeoutMs = settings.value(QStringLiteral("connectionTimeoutMs")).toInt();
    config.healthCheckIntervalMs = settings.value(QStringLiteral("healthCheckIntervalMs")).toInt();
    config.queueCapacity = settings.value(QStringLiteral("queueCapacity")).toInt();
    config.maxResultRows = settings.value(QStringLiteral("maxResultRows")).toInt();
    config.shutdownDrainTimeoutMs = settings.value(QStringLiteral("shutdownDrainTimeoutMs")).toInt();
    settings.endGroup();
    return config;
}

// 把数据库结果格式化为含完整错误信息(含 ODBC 原生错误文本)的单行字符串,便于诊断。
static QString describeDatabaseResult(const DatabaseResult& r)
{
    return QStringLiteral(
        "status=%1 errCode=%2 message=%3 | native=%4 | dbText=%5 | drvText=%6 | failedStmt=%7")
        .arg(static_cast<int>(r.status))
        .arg(static_cast<int>(r.error.code))
        .arg(r.error.message)
        .arg(r.error.nativeErrorCode)
        .arg(r.error.databaseText)
        .arg(r.error.driverText)
        .arg(r.failedStatementIndex);
}

// 将订单状态枚举转为中文,便于日志阅读。
static QString statusToString(InboundOrderStatus s)
{
    switch (s) {
    case InboundOrderStatus::Draft:
        return QStringLiteral("待处理");
    case InboundOrderStatus::Confirmed:
        return QStringLiteral("已确认");
    case InboundOrderStatus::Cancelled:
        return QStringLiteral("已取消");
    default:
        return QStringLiteral("未知");
    }
}

// 读取对话框 OK 按钮的启用状态(用于校验加载期间/失败时 OK 是否禁用)。
static bool okButtonEnabled(const InboundEditDialog& dlg)
{
    auto* box = dlg.findChild<QDialogButtonBox*>();
    if (!box)
        return false;
    auto* ok = box->button(QDialogButtonBox::Ok);
    return ok != nullptr && ok->isEnabled();
}

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("WmsMySqlInboundPageVerify"));

    // 1. 读取并校验数据库配置
    QString configPath;
    const DatabaseConfig config = readDatabaseConfig(&configPath);
    QString configError;
    if (!config.isValid(configError)) {
        QMessageBox::critical(nullptr,
            QStringLiteral("配置错误"),
            QStringLiteral("无法加载有效的数据库配置。\n路径: %1\n错误: %2")
                .arg(configPath.isEmpty() ? QStringLiteral("(未找到 config.ini)") : configPath,
                    configError));
        return 1;
    }

    // 真实回显所需状态: 探针 id
    struct VerifyState {
        QUuid pendingProbeSingleId;
        QUuid pendingProbeTxnId;
    } state;

    // 2. 构建真实链路。声明顺序决定析构顺序(逆序):
    //    container(及page) -> service -> productService -> masterDataService -> tableModel
    //    -> sessionManager -> masterDataRepo -> productRepo -> repository -> executor
    DatabaseExecutor executor(config);
    auto repository = std::make_unique<MySqlInboundRepository>(executor);
    auto productRepo = std::make_unique<MySqlProductRepository>(executor);
    auto masterDataRepo = std::make_unique<MySqlMasterDataRepository>(executor);
    SessionManager sessionManager;
    InboundTableModel tableModel;
    MasterDataService masterDataService(std::move(masterDataRepo), sessionManager);
    ProductService productService(std::move(productRepo), sessionManager);
    InboundService service(std::move(repository), sessionManager);

    // 故障链路(用于“仓库加载失败 -> OK 保持禁用”校验): 错误端口,执行器必然启动失败。
    DatabaseConfig brokenConfig = config;
    brokenConfig.port = 3307; // 该端口通常无 MySQL 监听,连接会被拒绝
    DatabaseExecutor brokenExecutor(brokenConfig);
    auto brokenMasterDataRepo = std::make_unique<MySqlMasterDataRepository>(brokenExecutor);
    MasterDataService brokenMasterDataService(std::move(brokenMasterDataRepo), sessionManager);

    // 以 Admin 身份开启会话(具备入库全部权限,使创建/确认按钮可用)
    {
        AuthenticatedUser admin;
        admin.id = 1;
        admin.userName = QStringLiteral("Admin_001");
        admin.realName = QStringLiteral("FanYu");
        admin.role = Role::Admin;
        sessionManager.startSession(admin);
    }

    // 3. 构建主窗口: 容器 + 顶部工具行 + InboundPage + 诊断日志面板
    QWidget container;
    container.setObjectName(QStringLiteral("VerifyRoot"));
    container.setWindowTitle(QStringLiteral("InboundPage 真实链路验证 (MySQL)"));
    container.resize(1000, 720);

    auto* mainLayout = new QVBoxLayout(&container);
    auto* topRow = new QHBoxLayout();
    auto* infoLabel = new QLabel(
        QStringLiteral(
            "真实链路验证: 点击 “🔍 创建对话框(CheckBox动态刷新)” 打开创建入库对话框,"
            "观察仓库下拉框异步加载、OK 按钮禁用/启用、以及切换“仅显示活跃仓库”复选框的动态刷新。"
            "点击 “🔍 仓库加载失败(OK保持禁用)” 核对仓库加载失败时 OK 是否始终保持禁用。"
            "若加载失败,请查看下方 “诊断日志” 面板中的探针与完整错误。"),
        &container);
    infoLabel->setWordWrap(true);
    auto* createDialogBtn = new QPushButton(QStringLiteral("🔍 创建对话框(CheckBox动态刷新)"), &container);
    createDialogBtn->setObjectName(QStringLiteral("VerifyCreateDialogBtn"));
    auto* failBtn = new QPushButton(QStringLiteral("🔍 仓库加载失败(OK保持禁用)"), &container);
    failBtn->setObjectName(QStringLiteral("VerifyFailBtn"));
    auto* inactiveProductBtn = new QPushButton(QStringLiteral("🔍 产品选项(activeOnly=false)含禁用产品"), &container);
    inactiveProductBtn->setObjectName(QStringLiteral("VerifyInactiveProductBtn"));
    auto* reloadBtn = new QPushButton(QStringLiteral("🔄 重新加载列表"), &container);
    reloadBtn->setObjectName(QStringLiteral("VerifyReloadBtn"));
    topRow->addWidget(infoLabel, 1);
    topRow->addWidget(createDialogBtn);
    topRow->addWidget(failBtn);
    topRow->addWidget(inactiveProductBtn);
    topRow->addWidget(reloadBtn);
    mainLayout->addLayout(topRow);

    auto* page = new InboundPage(&service, &productService, &masterDataService, &tableModel, &container);
    mainLayout->addWidget(page, 3);

    auto* pageNavigator = page->findChild<PageNavigator*>(QStringLiteral("InboundPage_pageNavigator"));

    auto* logPanel = new QTextEdit(&container);
    logPanel->setObjectName(QStringLiteral("VerifyLogPanel"));
    logPanel->setReadOnly(true);
    logPanel->setAcceptRichText(false);
    logPanel->setPlaceholderText(QStringLiteral("诊断日志将显示在此..."));
    mainLayout->addWidget(logPanel, 2);

    // 统一日志输出: 同时写 GUI 面板与 qDebug(若附带了控制台)。
    auto logMsg = [logPanel](const QString& msg) {
        qDebug().noquote() << msg;
        if (logPanel)
            logPanel->append(msg);
    };

    logMsg(QStringLiteral("已加载数据库配置: %1 (host=%2:%3 db=%4)")
               .arg(configPath, config.hostName)
               .arg(config.port)
               .arg(config.databaseName));

    // 表格列自适应,便于查看订单列
    if (auto* tv = page->findChild<QTableView*>(QStringLiteral("InboundPage_tableView"))) {
        tv->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    }

    // 4. 提交连接/事务探针(诊断用: 区分是连接、事务还是表/SQL 问题)
    auto submitProbe = [&executor, &state]() {
        DatabaseTask singleTask;
        singleTask.type = DatabaseTaskType::Single;
        singleTask.requestId = QUuid::createUuid();
        DatabaseStatement s1;
        s1.type = StatementType::Query;
        s1.sql = QStringLiteral("SELECT 1");
        singleTask.statements = { s1 };
        state.pendingProbeSingleId = singleTask.requestId;
        executor.submitTask(singleTask);

        DatabaseTask txnTask;
        txnTask.type = DatabaseTaskType::Transaction;
        txnTask.requestId = QUuid::createUuid();
        DatabaseStatement t1;
        t1.type = StatementType::Query;
        t1.sql = QStringLiteral("SELECT 1");
        DatabaseStatement t2;
        t2.type = StatementType::Query;
        t2.sql = QStringLiteral("SELECT 2");
        txnTask.statements = { t1, t2 };
        state.pendingProbeTxnId = txnTask.requestId;
        executor.submitTask(txnTask);
    };

    // 5. 真实异步加载仓库(复现 InboundPage::loadInboundDialogOptions):
    //    beginWarehouseReload -> 状态置 Loading + syncOptionControls 禁用 OK;
    //    listWarehouses 成功 -> addWarehouse 逐项 -> finishWarehouseReload(true) 启用 OK;
    //    listWarehouses 失败 -> finishWarehouseReload(false) 保持 OK 禁用。
    //    mds 为传入的 MasterDataService(正常或故障),可复用同一份逻辑。
    auto reloadWarehouses = [&logMsg](MasterDataService& mds, InboundEditDialog& dlg, bool activeOnly) {
        const quint64 reloadId = dlg.beginWarehouseReload(); // 清空选项 + 状态置 Loading -> OK禁用
        QPointer<InboundEditDialog> dlgPtr(&dlg);
        logMsg(QStringLiteral("[仓库加载] 触发重新加载 activeOnly=%1 | beginWarehouseReload 后 OK enabled=%2 (应为false)")
                   .arg(activeOnly)
                   .arg(okButtonEnabled(dlg)));
        mds.listWarehouses(&dlg, activeOnly,
            [dlgPtr, reloadId, &logMsg](const WarehouseListResult& result) {
                if (!dlgPtr || !dlgPtr->isCurrentWarehouseReload(reloadId))
                    return;
                if (!result.success) {
                    dlgPtr->finishWarehouseReload(reloadId, false);
                    logMsg(QStringLiteral("[仓库加载] 加载失败 -> finishWarehouseReload(false) | OK enabled=%1 (应保持false)")
                               .arg(okButtonEnabled(*dlgPtr)));
                    return;
                }
                QString err;
                int added = 0;
                for (const auto& w : result.warehouses.value()) {
                    if (!dlgPtr->addWarehouse(w.name, w.id, err)) {
                        dlgPtr->finishWarehouseReload(reloadId, false);
                        logMsg(QStringLiteral("[仓库加载] addWarehouse 失败: %1 | OK enabled=%2 (应保持false)")
                                   .arg(err)
                                   .arg(okButtonEnabled(*dlgPtr)));
                        return;
                    }
                    ++added;
                }
                dlgPtr->finishWarehouseReload(reloadId, true);
                logMsg(QStringLiteral("[仓库加载] 加载成功 共%1条 -> finishWarehouseReload(true) | OK enabled=%2 (应为true)")
                           .arg(added)
                           .arg(okButtonEnabled(*dlgPtr)));
                // 打印仓库列表
                auto* combo = dlgPtr->findChild<QComboBox*>();
                if (combo) {
                    for (int i = 0; i < combo->count(); ++i) {
                        logMsg(QStringLiteral("  仓库[id=%1 name=%2]")
                                   .arg(combo->itemData(i).toUInt())
                                   .arg(combo->itemText(i)));
                    }
                }
            });
    };

    // 5b. 真实异步加载产品选项(复现 InboundPage::loadInboundDialogProductOptions):
    //     beginProductReload -> 状态置 Loading + syncOptionControls;
    //     listProductOptions 成功 -> setProductOptions + finishProductReload(true);
    //     失败 -> finishProductReload(false)。
    auto reloadProducts = [&logMsg](ProductService& ps, InboundEditDialog& dlg) {
        const quint64 reloadId = dlg.beginProductReload();
        QPointer<InboundEditDialog> dlgPtr(&dlg);
        ps.listProductOptions(
            &dlg,
            [dlgPtr, reloadId, &logMsg](const ProductOptionsResult& result) {
                if (!dlgPtr || !dlgPtr->isCurrentProductReload(reloadId))
                    return;
                if (!result.success) {
                    dlgPtr->finishProductReload(reloadId, false);
                    logMsg(QStringLiteral("[产品加载] 失败 -> finishProductReload(false) | OK enabled=%1 (应保持false)")
                               .arg(okButtonEnabled(*dlgPtr)));
                    return;
                }
                dlgPtr->setProductOptions(result.productOptions);
                dlgPtr->finishProductReload(reloadId, true);
                logMsg(QStringLiteral("[产品加载] 成功 共%1条 -> finishProductReload(true) | OK enabled=%2 (应为true)")
                           .arg(result.productOptions.size())
                           .arg(okButtonEnabled(*dlgPtr)));
            },
            true);
    };

    // 处理数据库任务结果(探针诊断)。
    QObject::connect(&executor, &DatabaseExecutor::taskFinished, &container,
        [&state, &logMsg](const DatabaseResult& result) {
            if (result.requestId == state.pendingProbeSingleId) {
                state.pendingProbeSingleId = QUuid();
                if (result.isSucceeded())
                    logMsg(QStringLiteral("[探针] 单语句 SELECT 1 => 成功(连接与执行正常)"));
                else
                    logMsg(QStringLiteral("[探针] 单语句 SELECT 1 => 失败\n") + describeDatabaseResult(result));
                return;
            }
            if (result.requestId == state.pendingProbeTxnId) {
                state.pendingProbeTxnId = QUuid();
                if (result.isSucceeded())
                    logMsg(QStringLiteral("[探针] 事务 SELECT 1/2 => 成功(事务正常)"));
                else
                    logMsg(QStringLiteral("[探针] 事务 SELECT 1/2 => 失败(可能 transaction() 不被支持)\n")
                        + describeDatabaseResult(result));
                return;
            }
            // 其它失败结果(例如 InboundPage listOrders 的真实查询): 打印完整错误以便诊断
            if (!result.isSucceeded()) {
                logMsg(QStringLiteral("收到失败的数据库任务结果(requestId=%1):")
                           .arg(result.requestId.toString()));
                logMsg(describeDatabaseResult(result));
            }
        });

    // 6. 执行器就绪后: 探针 + 加载订单列表; 同时等待故障执行器进入 Failed 状态。
    QObject::connect(&executor, &DatabaseExecutor::ready, &container,
        [page, &submitProbe, &logMsg]() {
            logMsg(QStringLiteral("数据库执行器已就绪,开始探针与加载..."));
            submitProbe();
            page->reloadCurrentPage();
        });
    QObject::connect(&executor, &DatabaseExecutor::startupFailed, &container,
        [&container, &configPath, &logMsg](const DatabaseError& error) {
            logMsg(QStringLiteral("数据库启动失败: message=%1 native=%2 dbText=%3 drvText=%4")
                       .arg(error.message, error.nativeErrorCode, error.databaseText, error.driverText));
            QMessageBox::critical(&container,
                QStringLiteral("数据库启动失败"),
                QStringLiteral("配置: %1\nmessage: %2\nnative: %3\ndbText: %4\ndrvText: %5")
                    .arg(configPath, error.message, error.nativeErrorCode,
                        error.databaseText, error.driverText));
        });

    // 等待故障执行器进入 Failed 状态(用于“仓库加载失败”校验)。不阻塞主流程超过 5s。
    {
        QEventLoop brokenWait;
        QTimer::singleShot(5000, &brokenWait, &QEventLoop::quit);
        QObject::connect(&brokenExecutor, &DatabaseExecutor::startupFailed, &brokenWait,
            [&brokenWait, &logMsg](const DatabaseError& error) {
                logMsg(QStringLiteral("[故障执行器] 启动失败(符合预期): message=%1 native=%2")
                           .arg(error.message, error.nativeErrorCode));
                brokenWait.quit();
            });
        QObject::connect(&brokenExecutor, &DatabaseExecutor::ready, &brokenWait,
            [&brokenWait, &logMsg]() {
                logMsg(QStringLiteral("[故障执行器] 警告: 意外就绪(端口 3307 可能被占用),仓库加载失败校验将不生效。"));
                brokenWait.quit();
            });
        brokenWait.exec();
        logMsg(QStringLiteral("[故障执行器] 当前状态=%1").arg(static_cast<int>(brokenExecutor.state())));
    }

    // 7. 订单列表加载完成后(setPage 触发 modelReset)打印 SQL/DTO 映射结果
    QObject::connect(&tableModel, &QAbstractItemModel::modelReset, &container,
        [&tableModel, &logMsg, pageNavigator]() {
            const int n = tableModel.rowCount();
            logMsg(QStringLiteral("=== 入库订单列表(SQL/DTO映射) rows=%1 total=%2 ===")
                       .arg(n)
                       .arg(tableModel.total()));
            for (int i = 0; i < n; ++i) {
                const InboundOrderListItemDto d = tableModel.itemAt(i);
                logMsg(QStringLiteral(
                    "  [id=%1 orderNo=%2 supplier=%3 | status=%4 | operatorId=%5 operatorName=%6 "
                    "| warehouseId=%7 warehouseName=%8 | lineCount=%9 totalQty=%10]")
                           .arg(d.id)
                           .arg(d.orderNo, d.supplier)
                           .arg(statusToString(d.status))
                           .arg(d.operatorId)
                           .arg(d.operatorName)
                           .arg(d.warehouseId)
                           .arg(d.warehouseName)
                           .arg(d.lineCount)
                           .arg(d.totalQuantity));
            }
            if (pageNavigator) {
                auto* label = pageNavigator->findChild<QLabel*>();
                auto* spinBox = pageNavigator->findChild<QSpinBox*>();
                logMsg(QStringLiteral("[分页导航] 状态: label=\"%1\" spinBox=%2/%3 totalPages=%4")
                           .arg(label ? label->text() : QStringLiteral("(null)"))
                           .arg(spinBox ? spinBox->value() : -1)
                           .arg(spinBox ? spinBox->maximum() : -1)
                           .arg(tableModel.totalPages()));
            }
        });

    // 8. “创建对话框(CheckBox动态刷新)”: 真实 MasterDataService 异步加载仓库 + checkbox 动态刷新
    QObject::connect(createDialogBtn, &QPushButton::clicked, &container,
        [page, &masterDataService, &productService, &reloadWarehouses, &reloadProducts, &logMsg]() {
            InboundEditDialog dialog(InboundEditMode::Create, page);
            // checkbox 切换 -> 重新加载(动态刷新)
            QObject::connect(&dialog, &InboundEditDialog::masterdataActiveOnlyChanged, &dialog,
                [&dialog, &reloadWarehouses, &masterDataService](bool activeOnly) {
                    reloadWarehouses(masterDataService, dialog, activeOnly);
                });
            // 首次加载(按当前 checkbox 状态,默认仅活跃); 同时加载产品选项
            reloadWarehouses(masterDataService, dialog, dialog.isMasterdataActiveOnly());
            reloadProducts(productService, dialog);
            logMsg(QStringLiteral("打开 创建对话框(CheckBox动态刷新): 观察仓库下拉框加载与 OK 按钮状态;"
                                  "切换“仅显示活跃仓库”复选框可触发重新加载。"));
            dialog.exec();
        });

    // 9. “仓库加载失败(OK保持禁用)”: 走故障执行器,仓库加载必然失败,OK 应始终保持禁用。
    QObject::connect(failBtn, &QPushButton::clicked, &container,
        [page, &brokenMasterDataService, &productService, &reloadWarehouses, &reloadProducts, &logMsg]() {
            InboundEditDialog dialog(InboundEditMode::Create, page);
            // checkbox 切换同样走故障链路,确保切换后 OK 仍保持禁用
            QObject::connect(&dialog, &InboundEditDialog::masterdataActiveOnlyChanged, &dialog,
                [&dialog, &reloadWarehouses, &brokenMasterDataService](bool activeOnly) {
                    reloadWarehouses(brokenMasterDataService, dialog, activeOnly);
                });
            // 首次加载(走故障执行器); 产品选项仍走真实服务
            reloadWarehouses(brokenMasterDataService, dialog, dialog.isMasterdataActiveOnly());
            reloadProducts(productService, dialog);
            dialog.setWindowTitle(QStringLiteral("仓库加载失败校验 | OK 应始终保持禁用"));
            logMsg(QStringLiteral("打开 仓库加载失败校验对话框: 仓库加载走故障执行器(端口3307),"
                                  "OK 按钮应始终保持禁用,无法点击确认。"));
            dialog.exec();
        });

    QObject::connect(inactiveProductBtn, &QPushButton::clicked, &container,
        [&productService, &container, &logMsg]() {
            logMsg(QStringLiteral("[产品选项] 发起 listProductOptions(activeOnly=false)..."));
            productService.listProductOptions(
                &container,
                [&logMsg](const ProductOptionsResult& result) {
                    if (!result.success) {
                        const QString errMsg = result.error.has_value()
                            ? result.error->errorMessage
                            : QStringLiteral("(未知错误)");
                        logMsg(QStringLiteral("[产品选项] 加载失败: %1").arg(errMsg));
                        return;
                    }
                    const auto& opts = result.productOptions;
                    logMsg(QStringLiteral("[产品选项] activeOnly=false 返回 %1 条产品").arg(opts.size()));
                    for (const auto& opt : opts) {
                        logMsg(QStringLiteral("  [id=%1 code=%2 name=%3]")
                                   .arg(opt.id)
                                   .arg(opt.code, opt.name));
                    }
                    if (opts.isEmpty()) {
                        logMsg(QStringLiteral("[产品选项] 警告: 结果为空,数据库中可能没有产品数据。"));
                    }
                },
                false);
        });

    // 10. "重新加载列表"
    QObject::connect(reloadBtn, &QPushButton::clicked, &container,
        [page, &logMsg]() {
            logMsg(QStringLiteral("手动重新加载列表..."));
            page->reloadCurrentPage();
        });

    logMsg(QStringLiteral(
        "========== InboundPage 真实链路手动验证 (MySQL) =========="));
    logMsg(QStringLiteral("1. 窗口显示后,入库订单列表自动从 MySQL 加载。"));
    logMsg(QStringLiteral("2. 查看诊断日志中 [分页导航] 状态,确认分页信息正确。"));
    logMsg(QStringLiteral("3. 点击分页导航按钮(第一页/上一页/下一页/最后一页/转到),确认页面内容刷新。"));
    logMsg(QStringLiteral("4. 点击 “🔍 创建对话框(CheckBox动态刷新)” 打开创建对话框。"));
    logMsg(QStringLiteral("5. 观察仓库下拉框异步加载完成、OK 按钮从禁用恢复为启用。"));
    logMsg(QStringLiteral("6. 切换“仅显示活跃仓库”复选框,核对仓库列表动态刷新且 OK 状态正确切换。"));
    logMsg(QStringLiteral("7. 点击 \"🔍 仓库加载失败(OK保持禁用)\",核对 OK 始终保持禁用。"));
    logMsg(QStringLiteral("8. 点击 \"🔍 产品选项(activeOnly=false)含禁用产品\",核对 activeOnly=false 的 SQL 不带 WHERE 子句,返回含禁用产品的完整列表。"));
    logMsg(QStringLiteral("9. 关闭窗口即退出(自动关闭数据库工作线程)。"));
    logMsg(QStringLiteral("=========================================================="));

    container.show();

    const int code = app.exec();

    qInfo().noquote() << QStringLiteral("窗口已关闭,正在清理数据库工作线程...");
    return code;
}