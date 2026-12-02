// 数据库事务集成测试
// 验证 Day 5 验收标准:
// 1. 事务中任意语句失败时，前面已执行语句全部回滚
// 2. 带守卫的 UPDATE 在 affected row 数不符合预期时会让事务失败
// 3. 待派发任务可以取消，但不强杀正在执行的 SQL
// 4. shutdown 行为确定，并能发出完成信号

#include <DatabaseExecutor.h>
#include <DatabaseTypes.h>

#include <QEventLoop>
#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTest>
#include <QTimer>

#include <optional>

// 测试表名
static constexpr auto kTableName = "wms_test_txn";

class TestDatabaseTransaction final : public QObject {
    Q_OBJECT

private:
    QSqlDatabase verifyDb_;

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void testTransactionRollbackOnFailure();
    void testAffectedRowsGuard();
    void testPendingCancelNotKillRunning();
    void testShutdownSignal();

private:
    static DatabaseConfig readConfig();
    static bool waitForReady(DatabaseExecutor& exec, int timeoutMs = 15000);
    static DatabaseResult submitAndWait(DatabaseExecutor& exec, DatabaseTask task);

    void execDirect(const QString& sql);
    int rowCount();
    QVariant valForId(int id);
};

// ---------------------------------------------------------------------------
// 读取数据库配置
// ---------------------------------------------------------------------------
DatabaseConfig TestDatabaseTransaction::readConfig()
{
    DatabaseConfig config;

    // 查找配置文件路径（从当前工作目录向上查找）
    QString configPath = QStringLiteral("config.ini");
    if (!QFile::exists(configPath)) {
        configPath = QStringLiteral("../config.ini");
    }
    if (!QFile::exists(configPath)) {
        configPath = QStringLiteral("../../config.ini");
    }
    if (!QFile::exists(configPath)) {
        return config;
    }

    QSettings settings(configPath, QSettings::IniFormat);
    settings.beginGroup(QStringLiteral("Database"));
    config.qtDriver = settings.value(QStringLiteral("qtDriver"), config.qtDriver).toString();
    config.odbcDriver = settings.value(QStringLiteral("odbcDriver"), config.odbcDriver).toString();
    config.hostName = settings.value(QStringLiteral("hostName"), config.hostName).toString();
    config.port = settings.value(QStringLiteral("port"), config.port).toInt();
    config.userName = settings.value(QStringLiteral("userName"), config.userName).toString();
    config.password = settings.value(QStringLiteral("password"), config.password).toString();
    config.databaseName = settings.value(QStringLiteral("databaseName"), config.databaseName).toString();
    config.connectionTimeoutMs = settings.value(QStringLiteral("connectionTimeoutMs"), config.connectionTimeoutMs).toInt();
    config.healthCheckIntervalMs = settings.value(QStringLiteral("healthCheckIntervalMs"), config.healthCheckIntervalMs).toInt();
    config.queueCapacity = settings.value(QStringLiteral("queueCapacity"), config.queueCapacity).toInt();
    config.maxResultRows = settings.value(QStringLiteral("maxResultRows"), config.maxResultRows).toInt();
    config.shutdownDrainTimeoutMs = settings.value(QStringLiteral("shutdownDrainTimeoutMs"), config.shutdownDrainTimeoutMs).toInt();
    settings.endGroup();

    return config;
}

// ---------------------------------------------------------------------------
// 等待 DatabaseExecutor 就绪
// ---------------------------------------------------------------------------
bool TestDatabaseTransaction::waitForReady(DatabaseExecutor& exec, int timeoutMs)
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
        qWarning("Executor 启动失败: %s", qPrintable(error.message));
    }
    return false;
}

// ---------------------------------------------------------------------------
// 同步提交任务并等待结果
// ---------------------------------------------------------------------------
DatabaseResult TestDatabaseTransaction::submitAndWait(DatabaseExecutor& exec, DatabaseTask task)
{
    if (task.requestId.isNull()) {
        task.requestId = QUuid::createUuid();
    }
    const QUuid requestId = task.requestId;

    DatabaseResult result;
    bool done = false;
    QEventLoop loop;
    QTimer watchdog;
    watchdog.setSingleShot(true);

    const auto conn = QObject::connect(&exec, &DatabaseExecutor::taskFinished,
        &loop, [&](const DatabaseResult& r) {
            if (r.requestId == requestId) {
                result = r;
                done = true;
                loop.quit();
            }
        });
    QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
    watchdog.start(15000);

    exec.submitTask(std::move(task));

    if (!done) {
        loop.exec();
    }

    QObject::disconnect(conn);
    return result;
}

// ---------------------------------------------------------------------------
// 通过验证连接直接执行 SQL（不参与被测事务）
// ---------------------------------------------------------------------------
void TestDatabaseTransaction::execDirect(const QString& sql)
{
    QSqlQuery q(verifyDb_);
    if (!q.exec(sql)) {
        qWarning("execDirect 失败: %s | %s",
            qPrintable(sql), qPrintable(q.lastError().text()));
    }
}

int TestDatabaseTransaction::rowCount()
{
    QSqlQuery q(verifyDb_);
    q.exec(QStringLiteral("SELECT COUNT(*) FROM %1").arg(kTableName));
    return q.next() ? q.value(0).toInt() : -1;
}

QVariant TestDatabaseTransaction::valForId(int id)
{
    QSqlQuery q(verifyDb_);
    q.prepare(QStringLiteral("SELECT val FROM %1 WHERE id = :id").arg(kTableName));
    q.bindValue(QStringLiteral(":id"), id);
    return (q.exec() && q.next()) ? q.value(0) : QVariant();
}

// ---------------------------------------------------------------------------
// 测试套件初始化
// ---------------------------------------------------------------------------
void TestDatabaseTransaction::initTestCase()
{
    // 1. 检查配置文件（复用 readConfig 的查找逻辑）
    QString configPath = QStringLiteral("config.ini");
    if (!QFile::exists(configPath)) {
        configPath = QStringLiteral("../config.ini");
    }
    if (!QFile::exists(configPath)) {
        configPath = QStringLiteral("../../config.ini");
    }
    if (!QFile::exists(configPath)) {
        QSKIP(qPrintable(QStringLiteral("未找到配置文件，跳过数据库集成测试")));
    }

    // 2. 创建独立验证连接
    const QString connName = QStringLiteral("test_verify_connection");
    if (QSqlDatabase::contains(connName)) {
        QSqlDatabase::removeDatabase(connName);
    }
    verifyDb_ = QSqlDatabase::addDatabase(QStringLiteral("QODBC"), connName);

    const DatabaseConfig config = readConfig();
    verifyDb_.setDatabaseName(
        QStringLiteral("DRIVER={%1};SERVER=%2;PORT=%3;DATABASE=%4;")
            .arg(config.odbcDriver, config.hostName)
            .arg(config.port)
            .arg(config.databaseName));
    verifyDb_.setUserName(config.userName);
    verifyDb_.setPassword(config.password);

    if (!verifyDb_.open()) {
        QSKIP(qPrintable(
            QStringLiteral("无法打开验证数据库连接: %1").arg(verifyDb_.lastError().text())));
    }

    // 3. 创建测试表（InnoDB 引擎以支持事务）
    QSqlQuery q(verifyDb_);
    const QString createSql = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS %1 ("
        "    id INT NOT NULL PRIMARY KEY,"
        "    val INT NOT NULL"
        ") ENGINE=InnoDB")
                                  .arg(kTableName);
    if (!q.exec(createSql)) {
        QSKIP(qPrintable(
            QStringLiteral("创建测试表 %1 失败: %2").arg(kTableName, q.lastError().text())));
    }
}

// ---------------------------------------------------------------------------
// 测试套件清理
// ---------------------------------------------------------------------------
void TestDatabaseTransaction::cleanupTestCase()
{
    if (verifyDb_.isValid()) {
        QSqlQuery(verifyDb_).exec(
            QStringLiteral("DROP TABLE IF EXISTS %1").arg(kTableName));
        verifyDb_.close();
    }
    verifyDb_ = QSqlDatabase();
    if (QSqlDatabase::contains(QStringLiteral("test_verify_connection"))) {
        QSqlDatabase::removeDatabase(QStringLiteral("test_verify_connection"));
    }
}

// ---------------------------------------------------------------------------
// 每个测试用例前清空表
// ---------------------------------------------------------------------------
void TestDatabaseTransaction::init()
{
    execDirect(QStringLiteral("TRUNCATE TABLE %1").arg(kTableName));
}

// =========================================================================
// 验收标准 1: 事务中任意语句失败时，前面已执行语句全部回滚
// =========================================================================
void TestDatabaseTransaction::testTransactionRollbackOnFailure()
{
    DatabaseExecutor exec(readConfig());
    QVERIFY(waitForReady(exec));

    // 事务: INSERT(1,10) → INSERT(2,20) → INSERT(1,30) 主键冲突
    DatabaseTask task;
    task.type = DatabaseTaskType::Transaction;
    task.statements = {
        { StatementType::Command,
            QStringLiteral("INSERT INTO %1 (id, val) VALUES (:id, :val)").arg(kTableName),
            QVariantMap { { ":id", 1 }, { ":val", 10 } } },
        { StatementType::Command,
            QStringLiteral("INSERT INTO %1 (id, val) VALUES (:id, :val)").arg(kTableName),
            QVariantMap { { ":id", 2 }, { ":val", 20 } } },
        { StatementType::Command,
            QStringLiteral("INSERT INTO %1 (id, val) VALUES (:id, :val)").arg(kTableName),
            QVariantMap { { ":id", 1 }, { ":val", 30 } } } // 主键冲突 → 失败
    };

    const DatabaseResult result = submitAndWait(exec, task);

    // 验证返回状态: 事务已回滚
    QVERIFY(result.isRolledback());
    QCOMPARE(result.failedStatementIndex, 2);

    // 验证数据库: 两条 INSERT 均被回滚，表应为空
    QCOMPARE(rowCount(), 0);
}

// =========================================================================
// 验收标准 2: 带守卫的 UPDATE 在 affected row 数不符合预期时让事务失败
// =========================================================================
void TestDatabaseTransaction::testAffectedRowsGuard()
{
    DatabaseExecutor exec(readConfig());
    QVERIFY(waitForReady(exec));

    // 预置数据: id=1, val=10
    execDirect(QStringLiteral("INSERT INTO %1 (id, val) VALUES (1, 10)").arg(kTableName));
    QCOMPARE(valForId(1).toInt(), 10);

    // 事务:
    //   stmt0: UPDATE id=1, 期望影响 1 行 → 实际 1 行 → 通过
    //   stmt1: UPDATE id=999, 期望影响 1 行 → 实际 0 行 → 守卫触发 → 回滚
    const auto expectOne = std::optional(1);
    DatabaseTask task;
    task.type = DatabaseTaskType::Transaction;
    task.statements = {
        { StatementType::Command,
            QStringLiteral("UPDATE %1 SET val = 999 WHERE id = :id").arg(kTableName),
            QVariantMap { { ":id", 1 } },
            expectOne },
        { StatementType::Command,
            QStringLiteral("UPDATE %1 SET val = 888 WHERE id = :id").arg(kTableName),
            QVariantMap { { ":id", 999 } },
            expectOne }
    };

    const DatabaseResult result = submitAndWait(exec, task);

    // 验证返回状态
    QVERIFY(result.isRolledback());
    QCOMPARE(result.failedStatementIndex, 1);
    QCOMPARE(result.status, DatabaseResultStatus::AffectedRowsConditionNotMet);

    // 验证数据库: stmt0 的 UPDATE 被回滚，val 仍为 10
    QCOMPARE(valForId(1).toInt(), 10);
}

// =========================================================================
// 验收标准 3: 待派发任务可以取消，但不强杀正在执行的 SQL
// =========================================================================
void TestDatabaseTransaction::testPendingCancelNotKillRunning()
{
    // 短 drain 超时，使 drain 在长任务执行期间触发，取消待派发任务
    DatabaseConfig config = readConfig();
    config.shutdownDrainTimeoutMs = 200;

    DatabaseExecutor exec(config);
    QVERIFY(waitForReady(exec));

    // 任务 A: 长时间查询（确保 drain 超时期间仍在执行）
    DatabaseTask taskA;
    taskA.type = DatabaseTaskType::Single;
    taskA.statements = {
        { StatementType::Query, QStringLiteral("SELECT SLEEP(1)") }
    };
    const QUuid idA = exec.submitTask(taskA);

    // 等待 A 被工作线程拾取并开始执行
    QTest::qWait(200);

    // 任务 B, C: 待派发（应被 drain 超时取消）
    DatabaseTask taskB;
    taskB.type = DatabaseTaskType::Single;
    taskB.statements = {
        { StatementType::Command,
            QStringLiteral("INSERT INTO %1 (id, val) VALUES (:id, :val)").arg(kTableName),
            QVariantMap { { ":id", 1 }, { ":val", 10 } } }
    };
    DatabaseTask taskC;
    taskC.type = DatabaseTaskType::Single;
    taskC.statements = {
        { StatementType::Command,
            QStringLiteral("INSERT INTO %1 (id, val) VALUES (:id, :val)").arg(kTableName),
            QVariantMap { { ":id", 2 }, { ":val", 20 } } }
    };
    const QUuid idB = exec.submitTask(taskB);
    const QUuid idC = exec.submitTask(taskC);

    // 收集所有 taskFinished 结果
    QList<DatabaseResult> results;
    QEventLoop loop;
    const auto conn = QObject::connect(&exec, &DatabaseExecutor::taskFinished,
        &loop, [&](const DatabaseResult& r) {
            results.append(r);
            if (results.size() == 3) {
                loop.quit();
            }
        });

    QTimer watchdog;
    watchdog.setSingleShot(true);
    QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
    watchdog.start(10000);

    QSignalSpy shutdownSpy(&exec, &DatabaseExecutor::shutdownFinished);

    // 发起关闭
    exec.shutdown();

    // 等待所有结果
    loop.exec();
    QObject::disconnect(conn);

    // 验证: 应收到 3 个结果
    QCOMPARE(results.size(), 3);

    // 验证: 任务 A（正在执行）正常完成，未被取消
    auto itA = std::find_if(results.cbegin(), results.cend(),
        [idA](const DatabaseResult& r) { return r.requestId == idA; });
    QVERIFY(itA != results.cend());
    QVERIFY2(itA->isSucceeded(),
        qPrintable(QStringLiteral("正在执行的 SQL 应正常完成，实际状态: %1")
                       .arg(static_cast<int>(itA->status))));

    // 验证: 任务 B, C（待派发）被取消
    for (const auto& r : results) {
        if (r.requestId == idB || r.requestId == idC) {
            QCOMPARE(r.status, DatabaseResultStatus::Canceled);
        }
    }

    // 验证 shutdown 完成
    QVERIFY(shutdownSpy.wait(5000));
    QCOMPARE(shutdownSpy.count(), 1);

    // 验证最终状态
    QCOMPARE(exec.state(), DatabaseExecutorState::Stopped);
}

// =========================================================================
// 验收标准 4: shutdown 行为确定，并能发出完成信号
// =========================================================================
void TestDatabaseTransaction::testShutdownSignal()
{
    DatabaseExecutor exec(readConfig());
    QVERIFY(waitForReady(exec));
    QCOMPARE(exec.state(), DatabaseExecutorState::Ready);

    // 先执行一个普通任务，确认系统正常
    DatabaseTask work;
    work.type = DatabaseTaskType::Single;
    work.statements = {
        { StatementType::Command,
            QStringLiteral("INSERT INTO %1 (id, val) VALUES (:id, :val)").arg(kTableName),
            QVariantMap { { ":id", 1 }, { ":val", 100 } } }
    };
    DatabaseResult workResult = submitAndWait(exec, work);
    QVERIFY(workResult.isSucceeded());
    QCOMPARE(valForId(1).toInt(), 100);

    // 监听信号
    QSignalSpy shutdownSpy(&exec, &DatabaseExecutor::shutdownFinished);
    QSignalSpy stateSpy(&exec, &DatabaseExecutor::stateChanged);

    // 发起关闭
    exec.shutdown();

    // 验证 shutdownFinished 信号
    QVERIFY2(shutdownSpy.wait(10000),
        "shutdownFinished 信号应在超时内发出");
    QCOMPARE(shutdownSpy.count(), 1);

    // 验证最终状态
    QCOMPARE(exec.state(), DatabaseExecutorState::Stopped);

    // 验证: shutdown 后提交新任务被立即拒绝
    DatabaseTask rejected;
    rejected.type = DatabaseTaskType::Single;
    rejected.statements = {
        { StatementType::Command,
            QStringLiteral("INSERT INTO %1 (id, val) VALUES (:id, :val)").arg(kTableName),
            QVariantMap { { ":id", 2 }, { ":val", 200 } } }
    };
    DatabaseResult rejectResult = submitAndWait(exec, rejected);
    QCOMPARE(rejectResult.status, DatabaseResultStatus::Canceled);
    QCOMPARE(rejectResult.error.code, DatabaseErrorCode::ShuttingDown);
}

QTEST_GUILESS_MAIN(TestDatabaseTransaction)
#include "test_database_transaction.moc"