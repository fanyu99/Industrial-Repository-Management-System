// MySQL_test_productpage.cpp
//
// 真实链路手动验证: MySqlProductRepository -> ProductService -> ProductPage -> ProductEditDialog
//
// 目的: 弥补 FakeProductRepository 覆盖不到的 SQL/DTO 映射风险。
//   1. listProducts 真实 SQL: JOIN categories/units, 列别名映射
//      (category_id / category_name / unit_id / unit_name / is_active AS active)。
//   2. 编辑对话框中"分类/单位"的回显(ProductEditDialog::setProduct 的 findData)。
//
// 说明:
//   - 非自动化测试,需手动验证。运行后弹出窗口,产品列表从 MySQL 自动加载。
//   - 选中一行产品后,点击顶部 "🔍 回显校验(真实分类/单位)" 打开编辑对话框,
//     核对下拉框选中的分类/单位是否与对话框标题中的"期望分类/期望单位"一致。
//   - ProductPage::loadProductDialogOptions 当前硬编码 id=1 的"默认分类/默认单位",
//     无法回显真实名称; 故本测试自行从数据库加载真实的分类/单位列表注入对话框,
//     以验证 findData 回显与名称映射。
//
// 诊断: 所有诊断信息(连接探针 / 每个失败任务的完整错误)都输出到窗口底部的
//   "诊断日志" 面板(GUI),不依赖控制台。完整错误含
//   status / errCode / message / nativeErrorCode / databaseText / driverText / failedStmt,
//   用于定位 "数据库操作失败" 的真实原因(事务不支持 / 表不存在 / 连接问题等)。
//
// 构建提示(由使用者自行在 tests/test_presentation/CMakeLists.txt 添加目标,无需修改源码):
//   qt_add_executable(mysql_test_productpage MySQL_test_productpage.cpp)
//   target_link_libraries(mysql_test_productpage PRIVATE
//       WmsPages WmsRepositories WmsDatabase WmsConfigManager
//       Qt6::Core Qt6::Widgets Qt6::Sql)
//   说明: WmsPages 已 PUBLIC 传递 ProductPage/ProductTableModel/ProductEditDialog/
//        ProductService/SessionManager; WmsRepositories 提供 MySqlProductRepository;
//        WmsDatabase 提供 DatabaseExecutor/DatabaseTypes; WmsConfigManager 提供配置加载。

#include "AuthenticatedUser.h"
#include "DatabaseExecutor.h"
#include "DatabaseTypes.h"
#include "MasterDataService.h"
#include "MySqlMasterDataRepository.h"
#include "MySqlProductRepository.h"
#include "PageNavigator.h"
#include "ProductDto.h"
#include "ProductEditDialog.h"
#include "ProductPage.h"
#include "ProductService.h"
#include "ProductTableModel.h"
#include "Role.h"
#include "SessionManager.h"

#include <QApplication>
#include <utility>
#include <QFile>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QList>
#include <QMessageBox>
#include <QModelIndex>
#include <QObject>
#include <QPair>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QTableView>
#include <QTextEdit>
#include <QUuid>
#include <QVBoxLayout>
#include <QtCore/QDebug>
#include <QtCore/QStringList>
#include <QtCore/QVector>

#include <memory>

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

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("WmsMySqlProductPageVerify"));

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

    // 真实回显所需状态: 探针 id + 从数据库加载的全部分类/单位
    struct EchoState {
        QUuid pendingProbeSingleId;
        QUuid pendingProbeTxnId;
        QUuid pendingLookupId;
        QVector<QPair<quint32, QString>> categories; // {id, name}
        QVector<QPair<quint32, QString>> units; // {id, name}
        bool lookupDone = false;
    } state;

    // 2. 构建真实链路。声明顺序决定析构顺序(逆序):
    //    container(及page) -> service -> masterDataService -> tableModel -> sessionManager
    //    -> masterDataRepo -> repository -> executor
    //    即: page 先于 service/tableModel 销毁; repository 先于 executor 销毁;
    //    executor 最后销毁,其析构会阻塞关闭数据库工作线程。
    DatabaseExecutor executor(config);
    auto repository = std::make_unique<MySqlProductRepository>(executor);
    auto masterDataRepo = std::make_unique<MySqlMasterDataRepository>(executor);
    SessionManager sessionManager;
    ProductTableModel tableModel;
    MasterDataService masterDataService(std::move(masterDataRepo), sessionManager);
    ProductService service(std::move(repository), sessionManager);

    // 以 Admin 身份开启会话(具备全部产品权限,使创建/编辑/启停按钮可用)
    {
        AuthenticatedUser admin;
        admin.id = 1;
        admin.userName = QStringLiteral("Admin_001");
        admin.realName = QStringLiteral("FanYu");
        admin.role = Role::Admin;
        sessionManager.startSession(admin);
    }

    // 3. 构建主窗口: 容器 + 顶部工具行 + ProductPage + 诊断日志面板
    QWidget container;
    container.setObjectName(QStringLiteral("VerifyRoot"));
    container.setWindowTitle(QStringLiteral("ProductPage 真实链路验证 (MySQL)"));
    container.resize(1000, 720);

    auto* mainLayout = new QVBoxLayout(&container);
    auto* topRow = new QHBoxLayout();
    auto* infoLabel = new QLabel(
        QStringLiteral(
            "真实链路验证: 在表格中选中一行产品,点击 “🔍 回显校验” 打开编辑对话框,"
            "核对 分类/单位 下拉框是否与标题中的 “期望” 一致。"
            "若加载失败,请查看下方 “诊断日志” 面板中的探针与完整错误。"),
        &container);
    infoLabel->setWordWrap(true);
    auto* echoBtn = new QPushButton(QStringLiteral("🔍 回显校验(真实分类/单位)"), &container);
    echoBtn->setObjectName(QStringLiteral("VerifyEchoBtn"));
    auto* checkboxEchoBtn = new QPushButton(QStringLiteral("☑️ 仅激活CheckBox回显校验(真实异步)"), &container);
    checkboxEchoBtn->setObjectName(QStringLiteral("VerifyCheckboxEchoBtn"));
    auto* reloadBtn = new QPushButton(QStringLiteral("🔄 重新加载列表"), &container);
    reloadBtn->setObjectName(QStringLiteral("VerifyReloadBtn"));
    topRow->addWidget(infoLabel, 1);
    topRow->addWidget(echoBtn);
    topRow->addWidget(checkboxEchoBtn);
    topRow->addWidget(reloadBtn);
    mainLayout->addLayout(topRow);

    auto* page = new ProductPage(&service, &masterDataService, &tableModel, &container);
    mainLayout->addWidget(page, 3);

    auto* pageNavigator = page->findChild<PageNavigator*>(QStringLiteral("ProductPage_pageNavigator"));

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
    logMsg(QStringLiteral("注意: 将连接数据库 '%1'。若表/数据在其它库(如 wms),请改 config.ini 的 "
                          "databaseName,或在该库中创建 categories/units/products 表。")
               .arg(config.databaseName));

    // 表格列自适应,便于查看分类/单位列
    if (auto* tv = page->findChild<QTableView*>(QStringLiteral("ProductPage_tableView"))) {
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

    // 5. 从数据库加载全部分类/单位(用于编辑对话框真实回显)
    auto loadCategoriesAndUnits = [&executor, &state]() {
        DatabaseTask task;
        task.type = DatabaseTaskType::Transaction;
        task.requestId = QUuid::createUuid();
        DatabaseStatement catStmt;
        catStmt.type = StatementType::Query;
        catStmt.sql = QStringLiteral("SELECT id, name FROM categories ORDER BY id ASC");
        DatabaseStatement unitStmt;
        unitStmt.type = StatementType::Query;
        unitStmt.sql = QStringLiteral("SELECT id, name FROM units ORDER BY id ASC");
        task.statements = { catStmt, unitStmt };
        state.pendingLookupId = task.requestId;
        executor.submitTask(task);
    };

    // 处理数据库任务结果。
    // executor.taskFinished 同时被 MySqlProductRepository 连接处理,二者按 requestId 各取所需,互不干扰。
    // 这里: 探针结果 + 分类/单位结果 + 其它失败结果(如 ProductPage 的 listProducts)的完整诊断输出。
    QObject::connect(&executor, &DatabaseExecutor::taskFinished, &container,
        [&state, &logMsg](const DatabaseResult& result) {
            // 探针: 单语句
            if (result.requestId == state.pendingProbeSingleId) {
                state.pendingProbeSingleId = QUuid();
                if (result.isSucceeded())
                    logMsg(QStringLiteral("[探针] 单语句 SELECT 1 => 成功(连接与执行正常)"));
                else
                    logMsg(QStringLiteral("[探针] 单语句 SELECT 1 => 失败\n") + describeDatabaseResult(result));
                return;
            }
            // 探针: 事务
            if (result.requestId == state.pendingProbeTxnId) {
                state.pendingProbeTxnId = QUuid();
                if (result.isSucceeded()) {
                    logMsg(QStringLiteral("[探针] 事务 SELECT 1/2 => 成功(事务正常)"));
                } else {
                    logMsg(QStringLiteral("[探针] 事务 SELECT 1/2 => 失败(可能 transaction() 不被支持)\n")
                        + describeDatabaseResult(result));
                }
                return;
            }
            // 分类/单位查询
            if (result.requestId == state.pendingLookupId) {
                state.pendingLookupId = QUuid();
                if (!result.isSucceeded() || result.statementResults.size() != 2) {
                    logMsg(QStringLiteral("分类/单位查询失败:"));
                    logMsg(describeDatabaseResult(result));
                    state.lookupDone = false;
                    return;
                }
                const auto& catRes = result.statementResults[0];
                const auto& unitRes = result.statementResults[1];
                const int catIdIdx = catRes.columns.indexOf(QStringLiteral("id"));
                const int catNameIdx = catRes.columns.indexOf(QStringLiteral("name"));
                const int unitIdIdx = unitRes.columns.indexOf(QStringLiteral("id"));
                const int unitNameIdx = unitRes.columns.indexOf(QStringLiteral("name"));

                state.categories.clear();
                if (catIdIdx >= 0 && catNameIdx >= 0) {
                    for (const auto& row : catRes.rows) {
                        if (row.size() > catIdIdx && row.size() > catNameIdx)
                            state.categories.append(qMakePair(row[catIdIdx].toUInt(), row[catNameIdx].toString()));
                    }
                }
                state.units.clear();
                if (unitIdIdx >= 0 && unitNameIdx >= 0) {
                    for (const auto& row : unitRes.rows) {
                        if (row.size() > unitIdIdx && row.size() > unitNameIdx)
                            state.units.append(qMakePair(row[unitIdIdx].toUInt(), row[unitNameIdx].toString()));
                    }
                }
                state.lookupDone = true;

                logMsg(QStringLiteral("=== 分类(categories) 共 %1 条 ===").arg(state.categories.size()));
                for (const auto& c : state.categories)
                    logMsg(QStringLiteral("  id=%1 name=%2").arg(c.first).arg(c.second));
                logMsg(QStringLiteral("=== 单位(units) 共 %1 条 ===").arg(state.units.size()));
                for (const auto& u : state.units)
                    logMsg(QStringLiteral("  id=%1 name=%2").arg(u.first).arg(u.second));
                return;
            }
            // 其它失败结果(例如 ProductPage listProducts 的真实查询): 打印完整错误以便诊断
            if (!result.isSucceeded()) {
                logMsg(QStringLiteral("收到失败的数据库任务结果(requestId=%1):")
                           .arg(result.requestId.toString()));
                logMsg(describeDatabaseResult(result));
            }
        });

    // 6. 执行器就绪后: 探针 + 加载产品列表 + 加载分类/单位
    QObject::connect(&executor, &DatabaseExecutor::ready, &container,
        [page, &submitProbe, &loadCategoriesAndUnits, &logMsg]() {
            logMsg(QStringLiteral("数据库执行器已就绪,开始探针与加载..."));
            submitProbe();
            page->reloadCurrentPage();
            loadCategoriesAndUnits();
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

    // 7. 列表加载完成后(setPage 触发 modelReset)打印 SQL/DTO 映射结果
    QObject::connect(&tableModel, &QAbstractItemModel::modelReset, &container,
        [&tableModel, &logMsg, pageNavigator]() {
            const int n = tableModel.rowCount();
            logMsg(QStringLiteral("=== 产品列表(SQL/DTO映射) rows=%1 total=%2 ===")
                       .arg(n)
                       .arg(tableModel.total()));
            for (int i = 0; i < n; ++i) {
                const ProductListItemDto d = tableModel.itemAt(i);
                logMsg(QStringLiteral(
                    "  [id=%1 code=%2 name=%3 | categoryId=%4 categoryName=%5 "
                    "| unitId=%6 unitName=%7 | spec=%8 stock=%9 active=%10]")
                           .arg(d.id)
                           .arg(d.code, d.name)
                           .arg(d.categoryId)
                           .arg(d.categoryName)
                           .arg(d.unitId)
                           .arg(d.unitName)
                           .arg(d.specification)
                           .arg(d.safetyStock)
                           .arg(d.active));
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

    // 8. "回显校验": 用真实分类/单位打开编辑对话框并回显选中产品
    QObject::connect(echoBtn, &QPushButton::clicked, &container,
        [page, &tableModel, &state, &logMsg]() {
            if (!state.lookupDone) {
                logMsg(QStringLiteral("回显校验: 分类/单位尚未加载完成(可能查询失败,见上方诊断日志)。"));
                QMessageBox::information(page,
                    QStringLiteral("提示"),
                    QStringLiteral("分类/单位数据尚未加载完成(可能查询失败,请查看诊断日志面板)。"));
                return;
            }
            auto* tv = page->findChild<QTableView*>(QStringLiteral("ProductPage_tableView"));
            if (!tv || !tv->selectionModel()) {
                QMessageBox::warning(page, QStringLiteral("错误"), QStringLiteral("找不到表格视图。"));
                return;
            }
            const QModelIndexList selected = tv->selectionModel()->selectedRows();
            if (selected.isEmpty()) {
                QMessageBox::information(page,
                    QStringLiteral("提示"),
                    QStringLiteral("请先在列表中选中一个产品。"));
                return;
            }
            const ProductListItemDto dto = tableModel.itemAt(selected.first().row());
            if (dto.id == 0) {
                QMessageBox::warning(page, QStringLiteral("错误"), QStringLiteral("选中行数据无效。"));
                return;
            }

            ProductEditDialog dialog(ProductEditMode::Edit, page);
            QString err;
            for (const auto& c : state.categories)
                dialog.addCategory(c.second, c.first, err); // name, id
            for (const auto& u : state.units)
                dialog.addUnit(u.second, u.first, err); // name, id
            dialog.setProduct(dto); // findData(categoryId/unitId) 选中对应项
            dialog.setWindowTitle(QStringLiteral(
                "回显校验 | 产品[%1 %2] | 期望分类=%3 | 期望单位=%4")
                                      .arg(dto.code, dto.name, dto.categoryName, dto.unitName));
            logMsg(QStringLiteral("打开回显校验对话框: 产品[%1 %2] 期望分类=%3 期望单位=%4")
                       .arg(dto.code, dto.name, dto.categoryName, dto.unitName));
            dialog.exec();
        });

    // 8b. "仅激活CheckBox回显校验(真实异步)":
    //     用真实 MasterDataService(MySqlMasterDataRepository) 异步加载分类/单位,
    //     复现 ProductPage::loadProductDialogOptions 的回显与 checkbox 动态刷新逻辑。
    //     验证点: 打开对话框后分类/单位异步加载完成能正确选中(回显);
    //             切换"仅激活"CheckBox 触发重新加载后,选中项仍能正确回显;
    //             加载期间 OK 按钮保持禁用(beginMasterDataReload -> setOptionsLoading)。
    QObject::connect(checkboxEchoBtn, &QPushButton::clicked, &container,
        [page, &tableModel, &masterDataService, &logMsg]() {
            auto* tv = page->findChild<QTableView*>(QStringLiteral("ProductPage_tableView"));
            if (!tv || !tv->selectionModel()) {
                QMessageBox::warning(page, QStringLiteral("错误"), QStringLiteral("找不到表格视图。"));
                return;
            }
            const QModelIndexList selected = tv->selectionModel()->selectedRows();
            if (selected.isEmpty()) {
                QMessageBox::information(page,
                    QStringLiteral("提示"),
                    QStringLiteral("请先在列表中选中一个产品。"));
                return;
            }
            const ProductListItemDto dto = tableModel.itemAt(selected.first().row());
            if (dto.id == 0) {
                QMessageBox::warning(page, QStringLiteral("错误"), QStringLiteral("选中行数据无效。"));
                return;
            }

            ProductEditDialog dialog(ProductEditMode::Edit, page);
            // 先 setProduct: 设置 pendingCategoryId_/pendingUnitId_,供异步加载后回显选中
            dialog.setProduct(dto);

            // 真实异步加载分类/单位(复现 ProductPage::loadProductDialogOptions)
            const quint32 expectedCatId = dto.categoryId;
            const quint32 expectedUnitId = dto.unitId;
            auto reloadOptions = [&masterDataService, &logMsg, expectedCatId, expectedUnitId](
                                     ProductEditDialog& dlg, bool activeOnly) {
                const quint64 reloadId = dlg.beginMasterDataReload(); // 清空选项 + setOptionsLoading(true) -> OK禁用
                QPointer<ProductEditDialog> dlgPtr(&dlg);
                auto pending = std::make_shared<int>(2);
                auto failed = std::make_shared<bool>(false);
                logMsg(QStringLiteral("[CheckBox回显] 触发重新加载 activeOnly=%1 (此时OK应处于禁用状态)")
                           .arg(activeOnly));

                auto finishOne = [dlgPtr, pending, failed, reloadId, activeOnly, expectedCatId, expectedUnitId, &logMsg]() {
                    if (!dlgPtr || !dlgPtr->isCurrentMasterDataReload(reloadId))
                        return;
                    --(*pending);
                    if (*pending != 0)
                        return;
                    if (*failed) {
                        dlgPtr->finishMasterDataReload(reloadId, false);
                        logMsg(QStringLiteral("[CheckBox回显] 分类/单位加载失败,OK保持禁用"));
                        return;
                    }
                    dlgPtr->setOptionsLoading(false);
                    dlgPtr->finishMasterDataReload(reloadId, true);
                    // 打印当前回显选中结果,与期望对比
                    const auto combos = dlgPtr->findChildren<QComboBox*>();
                    const quint32 selCat = (combos.size() >= 1) ? combos[0]->currentData().toUInt() : 0;
                    const quint32 selUnit = (combos.size() >= 2) ? combos[1]->currentData().toUInt() : 0;
                    const bool echoOk = (selCat == expectedCatId && selUnit == expectedUnitId);
                    logMsg(QStringLiteral("[CheckBox回显] 加载完成 activeOnly=%1 | 选中 分类Id=%2 单位Id=%3 "
                                          "| 期望 分类Id=%4 单位Id=%5 | 回显%6")
                               .arg(activeOnly)
                               .arg(selCat)
                               .arg(selUnit)
                               .arg(expectedCatId)
                               .arg(expectedUnitId)
                               .arg(echoOk ? QStringLiteral("正确✓") : QStringLiteral("错误✗")));
                };

                masterDataService.listCategories(&dlg, activeOnly,
                    [dlgPtr, failed, finishOne, &logMsg](const CategoryListResult& result) {
                        if (!dlgPtr)
                            return;
                        if (!result.success) {
                            *failed = true;
                            logMsg(QStringLiteral("[CheckBox回显] 分类加载失败"));
                            finishOne();
                            return;
                        }
                        QString err;
                        int added = 0;
                        for (const auto& c : result.categories.value()) {
                            if (!dlgPtr->addCategory(c.name, c.id, err)) {
                                *failed = true;
                                break;
                            }
                            ++added;
                        }
                        logMsg(QStringLiteral("[CheckBox回显] 分类加载完成 共%1条").arg(added));
                        finishOne();
                    });
                masterDataService.listUnits(&dlg, activeOnly,
                    [dlgPtr, failed, finishOne, &logMsg](const UnitListResult& result) {
                        if (!dlgPtr)
                            return;
                        if (!result.success) {
                            *failed = true;
                            logMsg(QStringLiteral("[CheckBox回显] 单位加载失败"));
                            finishOne();
                            return;
                        }
                        QString err;
                        int added = 0;
                        for (const auto& u : result.units.value()) {
                            if (!dlgPtr->addUnit(u.name, u.id, err)) {
                                *failed = true;
                                break;
                            }
                            ++added;
                        }
                        logMsg(QStringLiteral("[CheckBox回显] 单位加载完成 共%1条").arg(added));
                        finishOne();
                    });
            };

            // checkbox 切换 -> 重新加载(动态刷新)
            QObject::connect(&dialog, &ProductEditDialog::masterdataActiveOnlyChanged, &dialog,
                [&dialog, &reloadOptions](bool activeOnly) { reloadOptions(dialog, activeOnly); });

            // 首次加载(按当前 checkbox 状态,默认仅激活)
            reloadOptions(dialog, dialog.isMasterdataActiveOnly());

            dialog.setWindowTitle(QStringLiteral(
                "CheckBox回显校验 | 产品[%1 %2] | 期望分类=%3 | 期望单位=%4")
                                      .arg(dto.code, dto.name, dto.categoryName, dto.unitName));
            logMsg(QStringLiteral("打开 CheckBox回显校验对话框: 产品[%1 %2] 期望分类=%3 期望单位=%4 "
                                  "(切换下方“仅激活的单位/分类”复选框可触发重新加载,核对回显是否始终正确)")
                       .arg(dto.code, dto.name, dto.categoryName, dto.unitName));
            dialog.exec();
        });

    // 9. "重新加载列表"
    QObject::connect(reloadBtn, &QPushButton::clicked, &container,
        [page, &logMsg]() {
            logMsg(QStringLiteral("手动重新加载列表..."));
            page->reloadCurrentPage();
        });

    logMsg(QStringLiteral(
        "========== ProductPage 真实链路手动验证 (MySQL) =========="));
    logMsg(QStringLiteral("1. 窗口显示后,产品列表自动从 MySQL 加载。"));
    logMsg(QStringLiteral("2. 查看诊断日志中 [分页导航] 状态,确认分页信息正确。"));
    logMsg(QStringLiteral("3. 点击分页导航按钮(第一页/上一页/下一页/最后一页/转到),确认页面内容刷新。"));
    logMsg(QStringLiteral("4. 在表格中选中一行产品。"));
    logMsg(QStringLiteral("5. 点击 “🔍 回显校验” 打开编辑对话框。"));
    logMsg(QStringLiteral("6. 核对标题中 “期望分类/期望单位” 与下拉框选中项是否一致。"));
    logMsg(QStringLiteral("7. 或点击 “☑️ 仅激活CheckBox回显校验(真实异步)” 打开对话框,切换“仅激活的单位/分类”"
                          "复选框,核对每次重新加载后下拉框是否仍正确回显(诊断日志会打印 选中Id/期望Id 与 回显正确/错误)。"));
    logMsg(QStringLiteral("8. 关闭窗口即退出(自动关闭数据库工作线程)。"));
    logMsg(QStringLiteral("=========================================================="));

    container.show();

    const int code = app.exec();

    qInfo().noquote() << QStringLiteral("窗口已关闭,正在清理数据库工作线程...");
    // 返回后栈对象按逆序析构: container(及page) -> service -> tableModel
    //   -> sessionManager -> repository -> executor(阻塞关闭工作线程)
    return code;
}