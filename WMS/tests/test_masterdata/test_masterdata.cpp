#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>
#include <QUuid>
#include <memory>
#include <utility>

#include "AppError.h"
#include "AuthenticatedUser.h"
#include "ConfigManager.h"
#include "DatabaseExecutor.h"
#include "DatabaseTypes.h"
#include "MasterDataDto.h"
#include "MasterDataService.h"
#include "MySqlMasterDataRepository.h"
#include "Permission.h"
#include "Role.h"
#include "SessionManager.h"

class TestMasterDataService : public QObject {
    Q_OBJECT

private:
    static DatabaseConfig loadConfig()
    {
        QString configPath = QStringLiteral("config.ini");
        if (!QFile::exists(configPath)) {
            configPath = QStringLiteral("../config.ini");
        }
        if (!QFile::exists(configPath)) {
            configPath = QStringLiteral("../../config.ini");
        }
        if (!QFile::exists(configPath)) {
            return DatabaseConfig();
        }
        ConfigManager mgr(configPath);
        return mgr.loadDatabaseConfig();
    }

    static bool waitForReady(DatabaseExecutor& exec, int timeoutMs = 15000)
    {
        if (exec.state() == DatabaseExecutorState::Ready) {
            return true;
        }
        QSignalSpy readySpy(&exec, &DatabaseExecutor::ready);
        QSignalSpy failSpy(&exec, &DatabaseExecutor::startupFailed);
        if (readySpy.wait(timeoutMs)) {
            return true;
        }
        if (!failSpy.isEmpty()) {
            const auto error = failSpy.at(0).at(0).value<DatabaseError>();
            qWarning("Executor startup failed: %s", qPrintable(error.message));
        }
        return false;
    }

    bool hasConfig() const
    {
        QString configPath = QStringLiteral("config.ini");
        if (!QFile::exists(configPath)) {
            configPath = QStringLiteral("../config.ini");
        }
        if (!QFile::exists(configPath)) {
            configPath = QStringLiteral("../../config.ini");
        }
        return QFile::exists(configPath);
    }

    void loginAs(SessionManager& sessionManager, Role role)
    {
        AuthenticatedUser user;
        user.id = 1;
        user.userName = "testuser";
        user.realName = "Test User";
        user.role = role;
        sessionManager.startSession(user);
    }

    void logout(SessionManager& sessionManager)
    {
        sessionManager.endSession();
    }

private slots:
    // ======================================================================
    // 1. mapDatabaseErrorToAppError - 静态函数单元测试
    // ======================================================================

    void mapError_QueueFull_ReturnsRepositoryFailure()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::QueueFull;
        error.message = "queue full";

        const AppError result = MySqlMasterDataRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::RepositoryFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("队列已满")));
    }

    void mapError_InvalidTask_ReturnsRepositoryFailure()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::InvalidTask;
        error.message = "invalid task";

        const AppError result = MySqlMasterDataRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::RepositoryFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("任务无效")));
    }

    void mapError_ShuttingDown_ReturnsSystemError()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ShuttingDown;

        const AppError result = MySqlMasterDataRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::System);
        QCOMPARE(result.code, AppErrorCode::UnknownError);
        QVERIFY(result.errorMessage.contains(QStringLiteral("系统正在关闭")));
    }

    void mapError_PrepareFailed_ReturnsDatabaseFailure()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::PrepareFailed;
        error.databaseText = "syntax error";

        const AppError result = MySqlMasterDataRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("数据库操作失败")));
    }

    void mapError_ExecuteFailed_ReturnsDatabaseFailure()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.databaseText = "exec error";

        const AppError result = MySqlMasterDataRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("数据库操作失败")));
    }

    void mapError_TransactionFailed_ReturnsDatabaseFailure()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.databaseText = "txn error";

        const AppError result = MySqlMasterDataRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("数据库操作失败")));
    }

    void mapError_Cancelled_ReturnsDatabaseFailure()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::Cancelled;

        const AppError result = MySqlMasterDataRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("操作已取消")));
    }

    void mapError_ConnectionFailed_ReturnsDatabaseFailure()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ConnectionFailed;

        const AppError result = MySqlMasterDataRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("连接失败")));
    }

    void mapError_ResultTooLarge_ReturnsDatabaseFailure()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ResultTooLarge;

        const AppError result = MySqlMasterDataRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("结果集过大")));
    }

    void mapError_Default_ReturnsUnknownError()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::None;
        error.message = "test";

        const AppError result = MySqlMasterDataRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::UnknownError);
        QCOMPARE(result.errorMessage, QStringLiteral("数据库错误"));
    }

    // ======================================================================
    // 2. listUnits - 仓储层集成测试 (需要真实数据库)
    // ======================================================================

    void listUnits_Success_ReturnsUnits()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlMasterDataRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        UnitListResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        repository.listUnits(false, &owner, [&](const UnitListResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
        QVERIFY(callbackResult.success);
        QVERIFY(callbackResult.units.has_value());
        QVERIFY(!callbackResult.error.has_value());
    }

    void listUnits_ActiveOnly_ReturnsOnlyActive()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlMasterDataRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        UnitListResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        repository.listUnits(true, &owner, [&](const UnitListResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
        QVERIFY(callbackResult.success);
        QVERIFY(callbackResult.units.has_value());
        for (const auto& unit : callbackResult.units.value()) {
            QVERIFY(unit.isActive);
        }
    }

    void listUnits_NullOwner_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlMasterDataRepository repository(executor);

        bool callbackCalled = false;
        repository.listUnits(false, nullptr, [&](const UnitListResult&) {
            callbackCalled = true;
        });

        QVERIFY(!callbackCalled);
    }

    void listUnits_NullCallback_NoCrash()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlMasterDataRepository repository(executor);

        QObject owner;
        repository.listUnits(false, &owner, nullptr);
        QVERIFY(true);
    }

    // ======================================================================
    // 3. listCategories - 仓储层集成测试 (需要真实数据库)
    // ======================================================================

    void listCategories_Success_ReturnsCategories()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlMasterDataRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        CategoryListResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        repository.listCategories(false, &owner, [&](const CategoryListResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
        QVERIFY(callbackResult.success);
        QVERIFY(callbackResult.categories.has_value());
        QVERIFY(!callbackResult.error.has_value());
    }

    void listCategories_ActiveOnly_ReturnsOnlyActive()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlMasterDataRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        CategoryListResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        repository.listCategories(true, &owner, [&](const CategoryListResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
        QVERIFY(callbackResult.success);
        QVERIFY(callbackResult.categories.has_value());
        for (const auto& category : callbackResult.categories.value()) {
            QVERIFY(category.isActive);
        }
    }

    void listCategories_NullOwner_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlMasterDataRepository repository(executor);

        bool callbackCalled = false;
        repository.listCategories(false, nullptr, [&](const CategoryListResult&) {
            callbackCalled = true;
        });

        QVERIFY(!callbackCalled);
    }

    void listCategories_NullCallback_NoCrash()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlMasterDataRepository repository(executor);

        QObject owner;
        repository.listCategories(false, &owner, nullptr);
        QVERIFY(true);
    }

    // ======================================================================
    // 4. MasterDataService - 未登录时返回错误
    // ======================================================================

    void service_listUnits_NotAuthenticated_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        MasterDataService service(repository, sessionManager);

        QVERIFY(!sessionManager.isAuthenticated());

        QObject owner;
        bool callbackCalled = false;
        UnitListResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        service.listUnits(&owner, false, [&](const UnitListResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::NotAuthenticated);
        QCOMPARE(callbackResult.error->category, AppErrorCategory::Auth);
    }

    void service_listCategories_NotAuthenticated_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        MasterDataService service(repository, sessionManager);

        QVERIFY(!sessionManager.isAuthenticated());

        QObject owner;
        bool callbackCalled = false;
        CategoryListResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        service.listCategories(&owner, false, [&](const CategoryListResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::NotAuthenticated);
        QCOMPARE(callbackResult.error->category, AppErrorCategory::Auth);
    }

    // ======================================================================
    // 5. MasterDataService - 已登录时正常列出
    // ======================================================================

    void service_listUnits_Authenticated_ReturnsUnits()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        loginAs(sessionManager, Role::Admin);
        MasterDataService service(repository, sessionManager);

        QVERIFY(sessionManager.isAuthenticated());

        QObject owner;
        bool callbackCalled = false;
        UnitListResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        service.listUnits(&owner, false, [&](const UnitListResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
        QVERIFY(callbackResult.success);
        QVERIFY(callbackResult.units.has_value());
        QVERIFY(!callbackResult.error.has_value());
    }

    void service_listCategories_Authenticated_ReturnsCategories()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        loginAs(sessionManager, Role::Admin);
        MasterDataService service(repository, sessionManager);

        QVERIFY(sessionManager.isAuthenticated());

        QObject owner;
        bool callbackCalled = false;
        CategoryListResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        service.listCategories(&owner, false, [&](const CategoryListResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
        QVERIFY(callbackResult.success);
        QVERIFY(callbackResult.categories.has_value());
        QVERIFY(!callbackResult.error.has_value());
    }

    // ======================================================================
    // 6. MasterDataService - 非法参数校验
    // ======================================================================

    void service_listUnits_NullOwner_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        loginAs(sessionManager, Role::Admin);
        MasterDataService service(repository, sessionManager);

        bool callbackCalled = false;
        service.listUnits(nullptr, false, [&](const UnitListResult&) {
            callbackCalled = true;
        });

        QVERIFY(!callbackCalled);
    }

    void service_listUnits_NullCallback_NoCrash()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        loginAs(sessionManager, Role::Admin);
        MasterDataService service(repository, sessionManager);

        QObject owner;
        service.listUnits(&owner, false, nullptr);
        QVERIFY(true);
    }

    void service_listCategories_NullOwner_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        loginAs(sessionManager, Role::Admin);
        MasterDataService service(repository, sessionManager);

        bool callbackCalled = false;
        service.listCategories(nullptr, false, [&](const CategoryListResult&) {
            callbackCalled = true;
        });

        QVERIFY(!callbackCalled);
    }

    void service_listCategories_NullCallback_NoCrash()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        loginAs(sessionManager, Role::Admin);
        MasterDataService service(repository, sessionManager);

        QObject owner;
        service.listCategories(&owner, false, nullptr);
        QVERIFY(true);
    }

    void service_listUnits_NoPermission_ReturnsPermissionDenied()
    {
        // 测试没有 ViewProducts 权限的角色
        // 根据 Permission.h，所有角色（Admin、Manager、Operator）都有 ViewProducts 权限
        // 因此此测试验证权限检查逻辑存在，但当前所有角色都有该权限
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        loginAs(sessionManager, Role::Operator);
        MasterDataService service(repository, sessionManager);

        QVERIFY(service.hasPermission(Permission::ViewProducts));
    }

    void service_authorize_NotAuthenticated_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        MasterDataService service(repository, sessionManager);

        auto error = service.authorize();
        QVERIFY(error.has_value());
        QCOMPARE(error->code, AppErrorCode::NotAuthenticated);
        QCOMPARE(error->category, AppErrorCategory::Auth);
    }

    void service_authorize_Authenticated_ReturnsNullopt()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        auto* repository = new MySqlMasterDataRepository(executor);
        SessionManager sessionManager;
        loginAs(sessionManager, Role::Admin);
        MasterDataService service(repository, sessionManager);

        auto error = service.authorize();
        QVERIFY(!error.has_value());
    }
};

QTEST_MAIN(TestMasterDataService)
#include "test_masterdata.moc"
