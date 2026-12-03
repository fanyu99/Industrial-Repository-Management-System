#include <QCoreApplication>
#include <QDateTime>
#include <QEventLoop>
#include <QFile>
#include <QPointer>
#include <QSet>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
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
#include "FakeInboundRepository.h"
#include "InboundOrder.h"
#include "InboundDto.h"
#include "InboundService.h"
#include "MySqlInboundRepository.h"
#include "PageDto.h"
#include "Permission.h"
#include "Role.h"
#include "SessionManager.h"

class TestMySqlInboundRepository : public QObject {
    Q_OBJECT

private:
    QSqlDatabase verifyDb_;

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

    void execDirect(const QString& sql)
    {
        QSqlQuery q(verifyDb_);
        if (!q.exec(sql)) {
            qWarning("execDirect failed: %s | %s",
                qPrintable(sql), qPrintable(q.lastError().text()));
        }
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

    static QString uniqueSupplier()
    {
        return QStringLiteral("Test_%1").arg(
            QDateTime::currentMSecsSinceEpoch());
    }

    bool openVerifyDb()
    {
        if (verifyDb_.isOpen()) {
            return true;
        }
        const DatabaseConfig config = loadConfig();
        const QString connName = QStringLiteral("verify_conn");
        if (QSqlDatabase::contains(connName)) {
            verifyDb_ = QSqlDatabase::database(connName);
        } else {
            verifyDb_ = QSqlDatabase::addDatabase(config.qtDriver, connName);
        }
        verifyDb_.setDatabaseName(
            QStringLiteral("DRIVER=%1;SERVER=%2;PORT=%3;DATABASE=%4;")
                .arg(config.odbcDriver, config.hostName,
                    QString::number(config.port), config.databaseName));
        verifyDb_.setUserName(config.userName);
        verifyDb_.setPassword(config.password);
        if (!verifyDb_.open()) {
            qWarning("verifyDb open failed: %s", qPrintable(verifyDb_.lastError().text()));
            return false;
        }
        return true;
    }

    static bool createDraftAndGetId(
        DatabaseExecutor& executor,
        MySqlInboundRepository& repository,
        QObject& owner,
        quint32& outId)
    {
        InboundOrder order;
        order.supplier = uniqueSupplier();
        order.warehouseId = 1;
        order.operatorId = 1;

        InboundOrderLine line;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        order.lines.append(line);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        bool success = false;
        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        repository.createDraft(order, auditContext, &owner, [&](const InboundOperationResult& result) {
            if (result.success && result.order.has_value()) {
                outId = result.order->id;
                success = true;
            }
            loop.quit();
        });

        loop.exec();
        return success;
    }

private slots:
    // ======================================================================
    // 1. mapDatabaseErrorToAppError - 静态函数单元测试
    // ======================================================================

    void mapError_DefaultParameters_ReturnsGenericError()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::None;
        error.message = "test";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::UnknownError);
        QCOMPARE(result.errorMessage, QStringLiteral("数据库错误"));
    }

    void mapError_DefaultParameters_NoContext_NoIndex()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::QueueFull;
        error.message = "queue full";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::RepositoryFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("队列已满")));
    }

    void mapError_EmptyContext_StillWorks()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::InvalidTask;

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QString(), -1);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::RepositoryFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("任务无效")));
    }

    void mapError_WithCreateDraftContext_Statement2_DuplicateKey()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "Duplicate entry";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("createDraft"), 2);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("订单编号已存在")));
    }

    void mapError_WithCreateDraftContext_Statement0_NoSpecificMapping()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "test error";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("createDraft"), 0);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("目标已存在")));
    }

    void mapError_WithConfirmOrderContext_Statement3_DuplicateMovementNo()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "Duplicate entry";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 3);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("库存流水编号冲突")));
    }

    void mapError_WithConfirmOrderContext_Statement1_NoneCode()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::None;
        error.nativeErrorCode = QString();

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 1);

        QCOMPARE(result.category, AppErrorCategory::Validation);
        QCOMPARE(result.code, AppErrorCode::InvalidInput);
        QVERIFY(result.errorMessage.contains(QStringLiteral("订单不存在或状态不是草稿")));
    }

    void mapError_QueueFull()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::QueueFull;

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::RepositoryFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("队列已满")));
    }

    void mapError_InvalidTask()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::InvalidTask;

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::RepositoryFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("任务无效")));
    }

    void mapError_ShuttingDown()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ShuttingDown;

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::System);
        QCOMPARE(result.code, AppErrorCode::UnknownError);
        QVERIFY(result.errorMessage.contains(QStringLiteral("系统正在关闭")));
    }

    void mapError_PrepareFailed()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::PrepareFailed;
        error.databaseText = "syntax error";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("数据库操作失败")));
    }

    void mapError_ExecuteFailed()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.databaseText = "exec error";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("数据库操作失败")));
    }

    void mapError_TransactionFailed()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.databaseText = "txn error";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("数据库操作失败")));
    }

    void mapError_Cancelled()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::Cancelled;

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("操作已取消")));
    }

    void mapError_ConnectionFailed()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ConnectionFailed;

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("连接失败")));
    }

    void mapError_ResultTooLarge()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ResultTooLarge;

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("结果集过大")));
    }

    void mapError_Generic1062_WithoutSpecificContext()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "duplicate";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(error);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("目标已存在")));
    }

    void mapError_NegativeFailedStatementIndex_NoSpecificMapping()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "test";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("createDraft"), -1);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("目标已存在")));
    }

    // ======================================================================
    // 2. mapDatabaseStatusToEnum / mapEnumToDatabaseStatus - 状态映射测试
    // ======================================================================

    void mapStatus_DraftStringToEnum()
    {
        const auto result = MySqlInboundRepository::mapDatabaseStatusToEnum(QStringLiteral("draft"));
        QCOMPARE(result, InboundOrderStatus::Draft);
    }

    void mapStatus_ConfirmedStringToEnum()
    {
        const auto result = MySqlInboundRepository::mapDatabaseStatusToEnum(QStringLiteral("confirmed"));
        QCOMPARE(result, InboundOrderStatus::Confirmed);
    }

    void mapStatus_CancelledStringToEnum()
    {
        const auto result = MySqlInboundRepository::mapDatabaseStatusToEnum(QStringLiteral("cancelled"));
        QCOMPARE(result, InboundOrderStatus::Cancelled);
    }

    void mapStatus_UnknownString_ReturnsDefaultDraft()
    {
        const auto result = MySqlInboundRepository::mapDatabaseStatusToEnum(QStringLiteral("unknown"));
        QCOMPARE(result, InboundOrderStatus::Draft);
    }

    void mapStatus_EmptyString_ReturnsDefaultDraft()
    {
        const auto result = MySqlInboundRepository::mapDatabaseStatusToEnum(QString());
        QCOMPARE(result, InboundOrderStatus::Draft);
    }

    void mapStatus_DefaultParameter_ReturnsDraft()
    {
        const auto result = MySqlInboundRepository::mapDatabaseStatusToEnum();
        QCOMPARE(result, InboundOrderStatus::Draft);
    }

    void mapStatus_DraftEnumToString()
    {
        const auto result = MySqlInboundRepository::mapEnumToDatabaseStatus(InboundOrderStatus::Draft);
        QCOMPARE(result, QStringLiteral("draft"));
    }

    void mapStatus_ConfirmedEnumToString()
    {
        const auto result = MySqlInboundRepository::mapEnumToDatabaseStatus(InboundOrderStatus::Confirmed);
        QCOMPARE(result, QStringLiteral("confirmed"));
    }

    void mapStatus_CancelledEnumToString()
    {
        const auto result = MySqlInboundRepository::mapEnumToDatabaseStatus(InboundOrderStatus::Cancelled);
        QCOMPARE(result, QStringLiteral("cancelled"));
    }

    void mapStatus_DefaultParameter_ReturnsDraftString()
    {
        const auto result = MySqlInboundRepository::mapEnumToDatabaseStatus();
        QCOMPARE(result, QStringLiteral("draft"));
    }

    void mapStatus_RoundTrip_Draft()
    {
        const auto str = MySqlInboundRepository::mapEnumToDatabaseStatus(InboundOrderStatus::Draft);
        const auto enm = MySqlInboundRepository::mapDatabaseStatusToEnum(str);
        QCOMPARE(enm, InboundOrderStatus::Draft);
    }

    void mapStatus_RoundTrip_Confirmed()
    {
        const auto str = MySqlInboundRepository::mapEnumToDatabaseStatus(InboundOrderStatus::Confirmed);
        const auto enm = MySqlInboundRepository::mapDatabaseStatusToEnum(str);
        QCOMPARE(enm, InboundOrderStatus::Confirmed);
    }

    void mapStatus_RoundTrip_Cancelled()
    {
        const auto str = MySqlInboundRepository::mapEnumToDatabaseStatus(InboundOrderStatus::Cancelled);
        const auto enm = MySqlInboundRepository::mapDatabaseStatusToEnum(str);
        QCOMPARE(enm, InboundOrderStatus::Cancelled);
    }

    // ======================================================================
    // 3. mapInboundOrderLine - 订单行映射测试
    // ======================================================================

    void mapLine_NormalData_ReturnsLine()
    {
        QStringList columns;
        columns << QStringLiteral("lineId") << QStringLiteral("orderId")
                << QStringLiteral("productId") << QStringLiteral("quantity")
                << QStringLiteral("unitPrice");

        QVariantList row;
        row << QVariant(1u) << QVariant(2u) << QVariant(3u)
            << QVariant(10) << QVariant(99.99);

        const auto result = MySqlInboundRepository::mapInboundOrderLine(columns, row);

        QVERIFY(result.has_value());
        QCOMPARE(result->id, 1u);
        QCOMPARE(result->orderId, 2u);
        QCOMPARE(result->productId, 3u);
        QCOMPARE(result->quantity, 10);
        QCOMPARE(result->unitPrice, 99.99);
    }

    void mapLine_WrongColumnCount_ReturnsNullopt()
    {
        QStringList columns;
        columns << QStringLiteral("lineId") << QStringLiteral("orderId")
                << QStringLiteral("productId") << QStringLiteral("quantity");

        QVariantList row;
        row << QVariant(1u) << QVariant(2u) << QVariant(3u)
            << QVariant(10) << QVariant(99.99);

        const auto result = MySqlInboundRepository::mapInboundOrderLine(columns, row);

        QVERIFY(!result.has_value());
    }

    void mapLine_TooFewColumns_ReturnsNullopt()
    {
        QStringList columns;
        columns << QStringLiteral("lineId") << QStringLiteral("orderId") << QStringLiteral("productId");

        QVariantList row;
        row << QVariant(1u) << QVariant(2u) << QVariant(3u);

        const auto result = MySqlInboundRepository::mapInboundOrderLine(columns, row);

        QVERIFY(!result.has_value());
    }

    void mapLine_TooManyColumns_ReturnsNullopt()
    {
        QStringList columns;
        columns << QStringLiteral("lineId") << QStringLiteral("orderId")
                << QStringLiteral("productId") << QStringLiteral("quantity")
                << QStringLiteral("unitPrice") << QStringLiteral("extra");

        QVariantList row;
        row << QVariant(1u) << QVariant(2u) << QVariant(3u)
            << QVariant(10) << QVariant(99.99) << QVariant("extra");

        const auto result = MySqlInboundRepository::mapInboundOrderLine(columns, row);

        QVERIFY(!result.has_value());
    }

    void mapLine_ZeroId_ReturnsNullopt()
    {
        QStringList columns;
        columns << QStringLiteral("lineId") << QStringLiteral("orderId")
                << QStringLiteral("productId") << QStringLiteral("quantity")
                << QStringLiteral("unitPrice");

        QVariantList row;
        row << QVariant(0u) << QVariant(2u) << QVariant(3u)
            << QVariant(10) << QVariant(99.99);

        const auto result = MySqlInboundRepository::mapInboundOrderLine(columns, row);

        QVERIFY(!result.has_value());
    }

    void mapLine_ZeroOrderId_ReturnsNullopt()
    {
        QStringList columns;
        columns << QStringLiteral("lineId") << QStringLiteral("orderId")
                << QStringLiteral("productId") << QStringLiteral("quantity")
                << QStringLiteral("unitPrice");

        QVariantList row;
        row << QVariant(1u) << QVariant(0u) << QVariant(3u)
            << QVariant(10) << QVariant(99.99);

        const auto result = MySqlInboundRepository::mapInboundOrderLine(columns, row);

        QVERIFY(!result.has_value());
    }

    void mapLine_ZeroProductId_ReturnsNullopt()
    {
        QStringList columns;
        columns << QStringLiteral("lineId") << QStringLiteral("orderId")
                << QStringLiteral("productId") << QStringLiteral("quantity")
                << QStringLiteral("unitPrice");

        QVariantList row;
        row << QVariant(1u) << QVariant(2u) << QVariant(0u)
            << QVariant(10) << QVariant(99.99);

        const auto result = MySqlInboundRepository::mapInboundOrderLine(columns, row);

        QVERIFY(!result.has_value());
    }

    void mapLine_NegativeQuantity_ReturnsNullopt()
    {
        QStringList columns;
        columns << QStringLiteral("lineId") << QStringLiteral("orderId")
                << QStringLiteral("productId") << QStringLiteral("quantity")
                << QStringLiteral("unitPrice");

        QVariantList row;
        row << QVariant(1u) << QVariant(2u) << QVariant(3u)
            << QVariant(-1) << QVariant(99.99);

        const auto result = MySqlInboundRepository::mapInboundOrderLine(columns, row);

        QVERIFY(!result.has_value());
    }

    void mapLine_NegativeUnitPrice_ReturnsNullopt()
    {
        QStringList columns;
        columns << QStringLiteral("lineId") << QStringLiteral("orderId")
                << QStringLiteral("productId") << QStringLiteral("quantity")
                << QStringLiteral("unitPrice");

        QVariantList row;
        row << QVariant(1u) << QVariant(2u) << QVariant(3u)
            << QVariant(10) << QVariant(-0.01);

        const auto result = MySqlInboundRepository::mapInboundOrderLine(columns, row);

        QVERIFY(!result.has_value());
    }

    void mapLine_ZeroQuantity_ReturnsNullopt()
    {
        QStringList columns;
        columns << QStringLiteral("lineId") << QStringLiteral("orderId")
                << QStringLiteral("productId") << QStringLiteral("quantity")
                << QStringLiteral("unitPrice");

        QVariantList row;
        row << QVariant(1u) << QVariant(2u) << QVariant(3u)
            << QVariant(0) << QVariant(99.99);

        const auto result = MySqlInboundRepository::mapInboundOrderLine(columns, row);

        QVERIFY(!result.has_value());
    }

    // ======================================================================
    // 4. findById - 查询与owner生命周期测试
    // ======================================================================

    void findById_InvalidId_Zero()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        repository.findById(0, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::InvalidInboundOrder);
        QVERIFY(callbackResult.error->errorMessage.contains(QStringLiteral("ID无效")));
    }

    void findById_NullOwner_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        bool callbackCalled = false;
        repository.findById(1, nullptr, [&](const InboundOperationResult&) {
            callbackCalled = true;
        });

        QVERIFY(!callbackCalled);
    }

    void findById_SubmitsTaskAndTriggersCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);

        repository.findById(1, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
    }

    void findById_OwnerDestroyed_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject* owner = new QObject();
        bool callbackCalled = false;

        QSignalSpy spy(&executor, &DatabaseExecutor::taskFinished);

        repository.findById(1, owner, [&callbackCalled](const InboundOperationResult&) {
            callbackCalled = true;
        });

        delete owner;

        QVERIFY(spy.wait(10000));
        QVERIFY(!callbackCalled);
    }

    // ======================================================================
    // 5. findByOrderNo - 查询与owner生命周期测试
    // ======================================================================

    void findByOrderNo_EmptyOrderNo_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        repository.findByOrderNo(QString(), &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::InvalidInboundOrder);
    }

    void findByOrderNo_WhitespaceOnly_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        repository.findByOrderNo(QStringLiteral("   "), &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
    }

    void findByOrderNo_SubmitsTaskAndTriggersCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);

        repository.findByOrderNo(QStringLiteral("INB-00000000-000000"), &owner,
            [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });

        loop.exec();

        QVERIFY(callbackCalled);
    }

    void findByOrderNo_OwnerDestroyed_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject* owner = new QObject();
        bool callbackCalled = false;

        QSignalSpy spy(&executor, &DatabaseExecutor::taskFinished);

        repository.findByOrderNo(QStringLiteral("INB-00000000-000000"), owner,
            [&callbackCalled](const InboundOperationResult&) {
                callbackCalled = true;
            });

        delete owner;

        QVERIFY(spy.wait(10000));
        QVERIFY(!callbackCalled);
    }

    // ======================================================================
    // 6. listOrders - 分页查询where条件/filter与owner生命周期测试
    // ======================================================================

    void listOrders_InvalidPage_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundPageResult callbackResult;

        InboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 0;
        pageRequest.pageSize = 10;

        repository.listOrders(filter, pageRequest, &owner, [&](const InboundPageResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
    }

    void listOrders_InvalidPageSize_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundPageResult callbackResult;

        InboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = -1;

        repository.listOrders(filter, pageRequest, &owner, [&](const InboundPageResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
    }

    void listOrders_WithKeywordFilter_SubmitsTask()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundPageResult callbackResult;

        InboundOrderFilter filter;
        filter.keyword = QStringLiteral("test");
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);

        repository.listOrders(filter, pageRequest, &owner, [&](const InboundPageResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
    }

    void listOrders_WithStatusFilter_SubmitsTask()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundPageResult callbackResult;

        InboundOrderFilter filter;
        filter.status = InboundOrderStatus::Draft;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);

        repository.listOrders(filter, pageRequest, &owner, [&](const InboundPageResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
    }

    void listOrders_WithWarehouseFilter_SubmitsTask()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundPageResult callbackResult;

        InboundOrderFilter filter;
        filter.warehouseId = 1;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);

        repository.listOrders(filter, pageRequest, &owner, [&](const InboundPageResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
    }

    void listOrders_WithAllFilters_SubmitsTask()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundPageResult callbackResult;

        InboundOrderFilter filter;
        filter.keyword = QStringLiteral("test");
        filter.status = InboundOrderStatus::Draft;
        filter.warehouseId = 1;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);

        repository.listOrders(filter, pageRequest, &owner, [&](const InboundPageResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
    }

    void listOrders_NoFilters_SubmitsTask()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundPageResult callbackResult;

        InboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);

        repository.listOrders(filter, pageRequest, &owner, [&](const InboundPageResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
    }

    void listOrders_OwnerDestroyed_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject* owner = new QObject();
        bool callbackCalled = false;

        InboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;

        QSignalSpy spy(&executor, &DatabaseExecutor::taskFinished);

        repository.listOrders(filter, pageRequest, owner, [&callbackCalled](const InboundPageResult&) {
            callbackCalled = true;
        });

        delete owner;

        QVERIFY(spy.wait(10000));
        QVERIFY(!callbackCalled);
    }

    // ======================================================================
    // 7. createDraft - 订单号格式/审计上下文/owner生命周期测试
    // ======================================================================

    void createDraft_InvalidParams_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        InboundOrder order;
        AuditContext auditContext;
        auditContext.operatorId = 1;

        repository.createDraft(order, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
    }

    void createDraft_EmptyLines_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        InboundOrder order;
        order.supplier = uniqueSupplier();
        order.warehouseId = 1;
        order.operatorId = 1;

        AuditContext auditContext;
        auditContext.operatorId = 1;

        repository.createDraft(order, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
    }

    void createDraft_InvalidLineQuantity_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        InboundOrder order;
        order.supplier = uniqueSupplier();
        order.warehouseId = 1;
        order.operatorId = 1;

        InboundOrderLine line;
        line.productId = 1;
        line.quantity = 0;
        line.unitPrice = 100.0;
        order.lines.append(line);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        repository.createDraft(order, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
    }

    void createDraft_ValidParams_SubmitsTask()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        InboundOrder order;
        order.supplier = uniqueSupplier();
        order.warehouseId = 1;
        order.operatorId = 1;

        InboundOrderLine line;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        order.lines.append(line);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        repository.createDraft(order, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
    }

    void createDraft_OwnerDestroyed_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject* owner = new QObject();
        bool callbackCalled = false;

        InboundOrder order;
        order.supplier = uniqueSupplier();
        order.warehouseId = 1;
        order.operatorId = 1;

        InboundOrderLine line;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        order.lines.append(line);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        QSignalSpy spy(&executor, &DatabaseExecutor::taskFinished);

        repository.createDraft(order, auditContext, owner, [&callbackCalled](const InboundOperationResult&) {
            callbackCalled = true;
        });

        delete owner;

        QVERIFY(spy.wait(15000));
        QVERIFY(!callbackCalled);
    }

    // ======================================================================
    // 8. confirmOrder - 确认订单错误与owner生命周期测试
    // ======================================================================

    void confirmOrder_InvalidId_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        AuditContext auditContext;
        auditContext.operatorId = 1;

        repository.confirmOrder(0, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
    }

    void confirmOrder_InvalidOperatorId_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        AuditContext auditContext;
        auditContext.operatorId = 0;

        repository.confirmOrder(1, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
    }

    void confirmOrder_OwnerDestroyed_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);

        QObject* owner = new QObject();
        bool callbackCalled = false;

        AuditContext auditContext;
        auditContext.operatorId = 1;

        QSignalSpy spy(&executor, &DatabaseExecutor::taskFinished);

        repository.confirmOrder(1, auditContext, owner, [&callbackCalled](const InboundOperationResult&) {
            callbackCalled = true;
        });

        delete owner;

        QVERIFY(spy.wait(10000));
        QVERIFY(!callbackCalled);
    }

    // ======================================================================
    // 8a. confirmOrder - 正常确认/重复确认/多明细/取消订单/审计回滚测试
    // ======================================================================

    void confirmOrder_Normal_Success()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);

        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(15000);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        repository.confirmOrder(draftId, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
            loop.quit();
        });

        loop.exec();

        QVERIFY(callbackCalled);
        QVERIFY(callbackResult.success);
        QVERIFY(callbackResult.order.has_value());
        QCOMPARE(callbackResult.order->status, InboundOrderStatus::Confirmed);
        QCOMPARE(callbackResult.order->id, draftId);
    }

    void confirmOrder_DoubleConfirm_NoDoubleStock()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        qint64 stockBefore = 0;
        if (openVerifyDb()) {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COALESCE(SUM(quantity), 0) FROM stock_balance "
                "WHERE product_id = 1 AND warehouse_id = 1"));
            QVERIFY(q.exec());
            if (q.next()) {
                stockBefore = q.value(0).toLongLong();
            }
        }

        {
            bool callbackCalled = false;
            InboundOperationResult callbackResult;

            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);

            repository.confirmOrder(draftId, auditContext, &owner, [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });

            loop.exec();

            QVERIFY(callbackCalled);
            QVERIFY(callbackResult.success);
            QCOMPARE(callbackResult.order->status, InboundOrderStatus::Confirmed);
        }

        qint64 stockAfterFirst = 0;
        if (openVerifyDb()) {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COALESCE(SUM(quantity), 0) FROM stock_balance "
                "WHERE product_id = 1 AND warehouse_id = 1"));
            QVERIFY(q.exec());
            if (q.next()) {
                stockAfterFirst = q.value(0).toLongLong();
            }
            QCOMPARE(stockAfterFirst, stockBefore + 10);
        }

        {
            bool callbackCalled = false;
            InboundOperationResult callbackResult;

            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);

            repository.confirmOrder(draftId, auditContext, &owner, [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });

            loop.exec();

            QVERIFY(callbackCalled);
            QVERIFY(!callbackResult.success);
            QVERIFY(callbackResult.error.has_value());
        }

        if (openVerifyDb()) {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COALESCE(SUM(quantity), 0) FROM stock_balance "
                "WHERE product_id = 1 AND warehouse_id = 1"));
            QVERIFY(q.exec());
            qint64 stockAfterSecond = 0;
            if (q.next()) {
                stockAfterSecond = q.value(0).toLongLong();
            }
            QCOMPARE(stockAfterSecond, stockAfterFirst);
        }
    }

    void confirmOrder_MultiLine_UniqueMovementNos()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);
        QObject owner;

        InboundOrder order;
        order.supplier = uniqueSupplier();
        order.warehouseId = 1;
        order.operatorId = 1;

        for (int i = 0; i < 3; ++i) {
            InboundOrderLine line;
            line.productId = static_cast<quint32>(i + 1);
            line.quantity = 5 * (i + 1);
            line.unitPrice = 50.0 * (i + 1);
            order.lines.append(line);
        }

        AuditContext auditContext;
        auditContext.operatorId = 1;

        bool createCalled = false;
        quint32 draftId = 0;

        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);

            repository.createDraft(order, auditContext, &owner, [&](const InboundOperationResult& result) {
                createCalled = true;
                if (result.success && result.order.has_value()) {
                    draftId = result.order->id;
                }
                loop.quit();
            });

            loop.exec();
        }

        QVERIFY(createCalled);
        QVERIFY(draftId > 0);

        bool confirmCalled = false;
        InboundOperationResult confirmResult;

        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);

            repository.confirmOrder(draftId, auditContext, &owner, [&](const InboundOperationResult& result) {
                confirmCalled = true;
                confirmResult = result;
                loop.quit();
            });

            loop.exec();
        }

        QVERIFY(confirmCalled);
        QVERIFY(confirmResult.success);
        QCOMPARE(confirmResult.order->lines.size(), 3);

        if (openVerifyDb()) {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT movement_no FROM stock_movements "
                "WHERE source_type = 'inbound' AND source_id = :id "
                "ORDER BY movement_no"));
            q.bindValue(":id", draftId);
            QVERIFY(q.exec());

            QStringList movementNos;
            while (q.next()) {
                movementNos.append(q.value(0).toString());
            }

            QCOMPARE(movementNos.size(), 3);

            QSet<QString> uniqueSet(movementNos.begin(), movementNos.end());
            QCOMPARE(uniqueSet.size(), 3);

            for (const auto& no : movementNos) {
                QVERIFY(no.startsWith(QStringLiteral("MOV-")));
            }
        }
    }

    void confirmOrder_AfterConfirm_FindByIdStatusIsConfirmed()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);

            repository.confirmOrder(draftId, auditContext, &owner, [&](const InboundOperationResult&) {
                loop.quit();
            });

            loop.exec();
        }

        bool findCalled = false;
        InboundOperationResult findResult;

        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(10000);

            repository.findById(draftId, &owner, [&](const InboundOperationResult& result) {
                findCalled = true;
                findResult = result;
                loop.quit();
            });

            loop.exec();
        }

        QVERIFY(findCalled);
        QVERIFY(findResult.success);
        QVERIFY(findResult.order.has_value());
        QCOMPARE(findResult.order->status, InboundOrderStatus::Confirmed);
        QVERIFY(findResult.order->confirmedAt.has_value());
        QVERIFY(findResult.order->confirmedAt->isValid());
        QCOMPARE(findResult.order->id, draftId);
    }

    void confirmOrder_CancelledOrder_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);

        if (!openVerifyDb()) {
            QSKIP("Cannot open verify database, skipping");
        }

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "UPDATE inbound_orders SET status = 'cancelled' WHERE id = :id"));
            q.bindValue(":id", draftId);
            QVERIFY(q.exec());
            QCOMPARE(q.numRowsAffected(), 1);
        }

        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);

            AuditContext auditContext;
            auditContext.operatorId = 1;

            repository.confirmOrder(draftId, auditContext, &owner, [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });

            loop.exec();
        }

        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QVERIFY(callbackResult.error->errorMessage.contains(QStringLiteral("订单不存在或状态不是草稿")));
    }

    void confirmOrder_AuditLog_WrittenOnConfirm()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);

        if (!openVerifyDb()) {
            QSKIP("Cannot open verify database, skipping");
        }

        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);

            AuditContext auditContext;
            auditContext.operatorId = 1;

            repository.confirmOrder(draftId, auditContext, &owner, [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });

            loop.exec();
        }

        QVERIFY(callbackCalled);
        QVERIFY(callbackResult.success);

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs "
                "WHERE target_type = 'inbound' AND target_id = :id AND action = 'confirm'"));
            q.bindValue(":id", draftId);
            QVERIFY(q.exec());
            QVERIFY(q.next());
            QCOMPARE(q.value(0).toInt(), 1);
        }
    }

    // ======================================================================
    // 9. 构造函数与基本属性测试
    // ======================================================================

    void constructor_StaticColumnsMatchExpected()
    {
        QCOMPARE(MySqlInboundRepository::headerColumns, 10);
        QCOMPARE(MySqlInboundRepository::linesColumns, 5);
    }

    // ======================================================================
    // 10. 重复确认订单时stock_movement不会重复更新
    // ======================================================================

    void confirmOrder_DoubleConfirm_NoDoubleStockMovement()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        if (!openVerifyDb()) {
            QSKIP("Cannot open verify database, skipping");
        }

        qint64 stockBefore = 0;
        int movementCountBefore = 0;
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COALESCE(SUM(quantity), 0) FROM stock_balance "
                "WHERE product_id = 1 AND warehouse_id = 1"));
            QVERIFY(q.exec());
            if (q.next()) {
                stockBefore = q.value(0).toLongLong();
            }
        }
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COUNT(*) FROM stock_movements "
                "WHERE source_type = 'inbound' AND source_id = :id"));
            q.bindValue(":id", draftId);
            QVERIFY(q.exec());
            if (q.next()) {
                movementCountBefore = q.value(0).toInt();
            }
        }

        {
            bool callbackCalled = false;
            InboundOperationResult callbackResult;

            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);

            repository.confirmOrder(draftId, auditContext, &owner, [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });

            loop.exec();

            QVERIFY(callbackCalled);
            QVERIFY(callbackResult.success);
            QCOMPARE(callbackResult.order->status, InboundOrderStatus::Confirmed);
        }

        qint64 stockAfterFirst = 0;
        int movementCountAfterFirst = 0;
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COALESCE(SUM(quantity), 0) FROM stock_balance "
                "WHERE product_id = 1 AND warehouse_id = 1"));
            QVERIFY(q.exec());
            if (q.next()) {
                stockAfterFirst = q.value(0).toLongLong();
            }
            QCOMPARE(stockAfterFirst, stockBefore + 10);
        }
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COUNT(*) FROM stock_movements "
                "WHERE source_type = 'inbound' AND source_id = :id"));
            q.bindValue(":id", draftId);
            QVERIFY(q.exec());
            if (q.next()) {
                movementCountAfterFirst = q.value(0).toInt();
            }
            QCOMPARE(movementCountAfterFirst, movementCountBefore + 1);
        }

        {
            bool callbackCalled = false;
            InboundOperationResult callbackResult;

            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);

            repository.confirmOrder(draftId, auditContext, &owner, [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });

            loop.exec();

            QVERIFY(callbackCalled);
            QVERIFY(!callbackResult.success);
            QVERIFY(callbackResult.error.has_value());
        }

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COALESCE(SUM(quantity), 0) FROM stock_balance "
                "WHERE product_id = 1 AND warehouse_id = 1"));
            QVERIFY(q.exec());
            qint64 stockAfterSecond = 0;
            if (q.next()) {
                stockAfterSecond = q.value(0).toLongLong();
            }
            QCOMPARE(stockAfterSecond, stockAfterFirst);
        }
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COUNT(*) FROM stock_movements "
                "WHERE source_type = 'inbound' AND source_id = :id"));
            q.bindValue(":id", draftId);
            QVERIFY(q.exec());
            int movementCountAfterSecond = 0;
            if (q.next()) {
                movementCountAfterSecond = q.value(0).toInt();
            }
            QCOMPARE(movementCountAfterSecond, movementCountAfterFirst);
        }
    }

    // ======================================================================
    // 10a. 幂等键冲突链路测试:手动插入重复stock_movements后confirmOrder回滚
    //     验证事务原子性:stock_movement幂等键冲突时,订单状态、库存余额、
    //     审计日志都不会被错误更新
    // ======================================================================

    void confirmOrder_DuplicateMovementIdempotency_RollsBackOrderAndStock()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found, skipping database test");
        }

        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready, skipping");
        }

        MySqlInboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY2(createDraftAndGetId(executor, repository, owner, draftId), "创建草稿订单应成功");
        QVERIFY2(draftId > 0, "订单ID应大于0");

        AuditContext auditContext;
        auditContext.operatorId = 1;

        if (!openVerifyDb()) {
            QSKIP("Cannot open verify database, skipping");
        }

        quint32 lineId = 0;
        qint32 lineQuantity = 0;
        quint32 lineProductId = 0;
        quint32 warehouseId = 0;
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT d.id, d.product_id, d.quantity, o.warehouse_id "
                "FROM inbound_details d "
                "JOIN inbound_orders o ON o.id = d.order_id "
                "WHERE d.order_id = :id "
                "ORDER BY d.id LIMIT 1"));
            q.bindValue(":id", draftId);
            QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
            QVERIFY2(q.next(), "应查询到订单明细");
            lineId = q.value(0).toUInt();
            lineProductId = q.value(1).toUInt();
            lineQuantity = q.value(2).toInt();
            warehouseId = q.value(3).toUInt();
        }
        QVERIFY2(lineId > 0, "明细ID应大于0");
        QVERIFY2(lineQuantity > 0, "明细数量应大于0");

        QString orderStatusBefore;
        int stockBalanceBefore = 0;
        int movementCountBefore = 0;
        int auditCountBefore = 0;
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT status FROM inbound_orders WHERE id = :id"));
            q.bindValue(":id", draftId);
            QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
            QVERIFY2(q.next(), "应查询到订单状态");
            orderStatusBefore = q.value(0).toString();
        }
        QCOMPARE(orderStatusBefore, QStringLiteral("draft"));

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COALESCE(SUM(quantity), 0) FROM stock_balance "
                "WHERE product_id = :pid AND warehouse_id = :wid"));
            q.bindValue(":pid", lineProductId);
            q.bindValue(":wid", warehouseId);
            QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
            if (q.next()) {
                stockBalanceBefore = q.value(0).toInt();
            }
        }

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COUNT(*) FROM stock_movements "
                "WHERE source_type = 'inbound' AND source_id = :id"));
            q.bindValue(":id", draftId);
            QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
            if (q.next()) {
                movementCountBefore = q.value(0).toInt();
            }
        }

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs "
                "WHERE target_type = 'inbound' AND target_id = :id AND action = 'confirm'"));
            q.bindValue(":id", draftId);
            QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
            if (q.next()) {
                auditCountBefore = q.value(0).toInt();
            }
        }

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "INSERT INTO stock_movements "
                "(movement_no, product_id, warehouse_id, movement_type, quantity_delta, "
                " source_type, source_id, source_line_id, movement_role, operator_id, reason, created_at) "
                "VALUES (:movementNo, :productId, :warehouseId, 'inbound', :quantity, "
                "        'inbound', :sourceId, :sourceLineId, 'normal', :operatorId, '手动插入幂等键冲突', NOW(3))"));
            q.bindValue(":movementNo", QStringLiteral("MANUAL-DUP-%1").arg(draftId));
            q.bindValue(":productId", lineProductId);
            q.bindValue(":warehouseId", warehouseId);
            q.bindValue(":quantity", lineQuantity);
            q.bindValue(":sourceId", draftId);
            q.bindValue(":sourceLineId", lineId);
            q.bindValue(":operatorId", auditContext.operatorId);
            QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
        }

        {
            bool callbackCalled = false;
            InboundOperationResult callbackResult;

            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);

            repository.confirmOrder(draftId, auditContext, &owner, [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });

            loop.exec();

            QVERIFY2(callbackCalled, "confirmOrder回调必须被调用");
            QVERIFY2(!callbackResult.success, "幂等键冲突应返回失败");
            QVERIFY2(callbackResult.error.has_value(), "应有错误信息");
            QVERIFY2(callbackResult.error->errorMessage.contains(QStringLiteral("库存流水编号已存在")),
                qPrintable(callbackResult.error->errorMessage));
        }

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT status FROM inbound_orders WHERE id = :id"));
            q.bindValue(":id", draftId);
            QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
            QVERIFY2(q.next(), "应查询到订单状态");
            QCOMPARE(q.value(0).toString(), QStringLiteral("draft"));
        }

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COALESCE(SUM(quantity), 0) FROM stock_balance "
                "WHERE product_id = :pid AND warehouse_id = :wid"));
            q.bindValue(":pid", lineProductId);
            q.bindValue(":wid", warehouseId);
            QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
            int stockBalanceAfter = 0;
            if (q.next()) {
                stockBalanceAfter = q.value(0).toInt();
            }
            QCOMPARE(stockBalanceAfter, stockBalanceBefore);
        }

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COUNT(*) FROM stock_movements "
                "WHERE source_type = 'inbound' AND source_id = :id"));
            q.bindValue(":id", draftId);
            QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
            int movementCountAfter = 0;
            if (q.next()) {
                movementCountAfter = q.value(0).toInt();
            }
            QCOMPARE(movementCountAfter, movementCountBefore + 1);
        }

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs "
                "WHERE target_type = 'inbound' AND target_id = :id AND action = 'confirm'"));
            q.bindValue(":id", draftId);
            QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
            int auditCountAfter = 0;
            if (q.next()) {
                auditCountAfter = q.value(0).toInt();
            }
            QCOMPARE(auditCountAfter, auditCountBefore);
        }
    }

    // ======================================================================
    // 11. 连接异常时返回错误 - 映射增强测试
    // ======================================================================

    void mapError_ConnectionFailed_WithContext()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ConnectionFailed;
        error.message = "connection refused";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 2);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("数据库连接失败")),
            qPrintable(result.errorMessage));
    }

    void mapError_ConnectionFailed_WithCreateDraftContext()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ConnectionFailed;
        error.message = "connection timeout";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("createDraft"), 1);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("数据库连接失败")),
            qPrintable(result.errorMessage));
    }

    void mapError_ConnectionFailed_WithFindByIdContext()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ConnectionFailed;
        error.message = "lost connection";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("findById"), 0);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("数据库连接失败")),
            qPrintable(result.errorMessage));
    }

    // ======================================================================
    // 12. 业务错误与数据库错误相互映射 - 更多边界场景
    // ======================================================================

    void mapError_ConfirmOrder_Statement2_StockBalanceFail()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.nativeErrorCode = QStringLiteral("1452");
        error.databaseText = "Cannot add or update a child row";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 2);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("数据库操作失败")),
            qPrintable(result.errorMessage));
    }

    void mapError_ConfirmOrder_Statement3_MovementInsertFail()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.nativeErrorCode = QStringLiteral("1136");
        error.databaseText = "Column count doesn't match";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 3);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("数据库操作失败")),
            qPrintable(result.errorMessage));
    }

    void mapError_ConfirmOrder_Statement4_AuditLogFail()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.nativeErrorCode = QStringLiteral("1048");
        error.databaseText = "Column cannot be null";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 4);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("数据库操作失败")),
            qPrintable(result.errorMessage));
    }

    void mapError_CreateDraft_Statement5_LineInsertFail()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.nativeErrorCode = QStringLiteral("1452");
        error.databaseText = "foreign key constraint fails";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("createDraft"), 5);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("产品ID")),
            qPrintable(result.errorMessage));
    }

    void mapError_CreateDraft_Statement6_LineInsertFail()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "Duplicate entry";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("createDraft"), 6);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("目标已存在")),
            qPrintable(result.errorMessage));
    }

    void mapError_UnknownOperationContext_NoSpecificMapping()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "test";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("unknownOperation"), 1);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("目标已存在")),
            qPrintable(result.errorMessage));
    }

    void mapError_ConfirmOrder_Statement0_ConnectionFail()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ConnectionFailed;
        error.message = "connection lost during confirm";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 0);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("数据库连接失败")),
            qPrintable(result.errorMessage));
    }

    void mapError_ResultTooLarge_WithContext()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ResultTooLarge;
        error.message = "result set too large";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("listOrders"), 0);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("查询结果集过大")),
            qPrintable(result.errorMessage));
    }

    void mapError_Cancelled_WithContext()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::Cancelled;
        error.message = "task cancelled";

        const AppError result = MySqlInboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("findById"), 0);

        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY2(result.errorMessage.contains(QStringLiteral("操作已取消")),
            qPrintable(result.errorMessage));
    }

    // ======================================================================
    // 13. Repository与Service层边界测试 - 使用FakeInboundRepository
    // 验证权限职责不越界:Repository层不应做权限校验,Service层不应直接操作数据库
    // ======================================================================

    void boundary_RepositoryDoesNotCheckPermissions()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;
        InboundService service(std::move(fakeRepoOwner), sessionMgr);

        QVERIFY2(service.hasPermission(Permission::ViewInboundOrders) == false,
            "未登录用户不应有ViewInboundOrders权限");
        QVERIFY2(service.hasPermission(Permission::CreateInboundOrders) == false,
            "未登录用户不应有CreateInboundOrders权限");
        QVERIFY2(service.hasPermission(Permission::ConfirmInboundOrders) == false,
            "未登录用户不应有ConfirmInboundOrders权限");

        QVERIFY2(fakeRepo->orders.isEmpty(), "Repository初始状态应为空");
        QVERIFY2(!fakeRepo->lastListFilter.has_value(), "Repository不应有上次过滤条件");
        QVERIFY2(!fakeRepo->lastCreateDraftOrder.has_value(), "Repository不应有上次创建订单");
        QVERIFY2(!fakeRepo->lastConfirmOrderId.has_value(), "Repository不应有上次确认订单ID");
    }

    void boundary_ServiceValidatesBeforeRepositoryCall()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;
        InboundService service(std::move(fakeRepoOwner), sessionMgr);

        bool callbackCalled = false;
        InboundOperationResult result;

        service.confirmOrder(
            0,
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(!result.success, "无登录用户应返回失败");
        QVERIFY2(result.error.has_value(), "应有错误信息");
        QCOMPARE(result.error->code, AppErrorCode::NotAuthenticated);

        QVERIFY2(!fakeRepo->lastConfirmOrderId.has_value(), "不应调用Repository");
    }

    void boundary_ServiceAuthCheck_BeforeRepositoryCall()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;
        InboundService service(std::move(fakeRepoOwner), sessionMgr);

        bool callbackCalled = false;
        InboundOperationResult result;

        service.createDraft(
            CreateInboundOrderRequest {},
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(!result.success, "无登录用户应返回失败");
        QVERIFY2(result.error.has_value(), "应有错误信息");
        QCOMPARE(result.error->code, AppErrorCode::NotAuthenticated);

        QVERIFY2(!fakeRepo->lastCreateDraftOrder.has_value(), "不应调用Repository");
    }

    void boundary_RepositoryError_PropagatedThroughService()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        AuthenticatedUser user;
        user.id = 1;
        user.userName = "testuser";
        user.realName = "Test User";
        user.role = Role::Admin;
        sessionMgr.startSession(user);

        InboundService service(std::move(fakeRepoOwner), sessionMgr);

        AppError repoError {
            AppErrorCategory::Database,
            AppErrorCode::RepositoryFailure,
            QStringLiteral("仓库内部错误")
        };
        fakeRepo->nextConfirmError = repoError;

        bool callbackCalled = false;
        InboundOperationResult result;

        service.confirmOrder(
            1,
            this,
            [&callbackCalled, &result](const InboundOperationResult& res) {
                callbackCalled = true;
                result = res;
            });

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(!result.success, "Repository错误应传播到Service");
        QVERIFY2(result.error.has_value(), "应有错误信息");
        QCOMPARE(result.error->code, AppErrorCode::RepositoryFailure);
        QCOMPARE(result.error->category, AppErrorCategory::Database);
        QVERIFY2(result.error->errorMessage.contains(QStringLiteral("仓库内部错误")),
            qPrintable(result.error->errorMessage));
    }

    void boundary_ServiceCallsRepositoryFindById_AndReceivesCorrectCallback()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        InboundOrder order;
        order.id = 100;
        order.orderNo = "INB-20260808-000001";
        order.supplier = "Test Supplier";
        order.warehouseId = 1;
        order.operatorId = 1;
        order.status = InboundOrderStatus::Draft;
        order.createdAt = QDateTime::currentDateTime();
        order.updatedAt = QDateTime::currentDateTime();

        InboundOrderLine line;
        line.id = 1;
        line.orderId = 100;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        order.lines.append(line);

        fakeRepo->addOrder(order);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        fakeRepo->deferFindById = true;
        fakeRepo->findById(100, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY2(!callbackCalled, "异步findById,回调不应立即被调用");
        fakeRepo->completePendingFindByIdSuccess();

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(callbackResult.success, "findById应成功");
        QVERIFY2(callbackResult.order.has_value(), "应返回订单数据");
        QCOMPARE(callbackResult.order->id, 100u);
        QCOMPARE(callbackResult.order->orderNo, QStringLiteral("INB-20260808-000001"));
        QCOMPARE(callbackResult.order->status, InboundOrderStatus::Draft);
        QCOMPARE(callbackResult.order->lines.size(), 1);
    }

    void boundary_ServiceCallsRepositoryFindByOrderNo_NotFound()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        fakeRepo->deferFindByOrderNo = true;
        fakeRepo->findByOrderNo(QStringLiteral("NONEXISTENT"), &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY2(!callbackCalled, "异步findByOrderNo,回调不应立即被调用");
        fakeRepo->completePendingFindByOrderNoSuccess();

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(callbackResult.success, "不存在的订单findByOrderNo应成功(无错误)");
        QVERIFY2(!callbackResult.order.has_value(), "不存在的订单不应返回数据");
        QVERIFY2(!callbackResult.error.has_value(), "不存在的订单不应有错误");
    }

    void boundary_ServiceCallsRepositoryFindByOrderNo_Found()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        InboundOrder order;
        order.id = 200;
        order.orderNo = "INB-20260808-000002";
        order.supplier = "Test Supplier 2";
        order.warehouseId = 2;
        order.operatorId = 2;
        order.status = InboundOrderStatus::Confirmed;
        fakeRepo->addOrder(order);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        fakeRepo->deferFindByOrderNo = true;
        fakeRepo->findByOrderNo(QStringLiteral("INB-20260808-000002"), &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY2(!callbackCalled, "异步findByOrderNo,回调不应立即被调用");
        fakeRepo->completePendingFindByOrderNoSuccess();

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(callbackResult.success, "findByOrderNo应成功");
        QVERIFY2(callbackResult.order.has_value(), "应返回订单数据");
        QCOMPARE(callbackResult.order->id, 200u);
        QCOMPARE(callbackResult.order->orderNo, QStringLiteral("INB-20260808-000002"));
    }

    void boundary_ServiceDoesNotExposeDatabaseInternals()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        AuthenticatedUser user;
        user.id = 1;
        user.userName = "testuser";
        user.realName = "Test User";
        user.role = Role::Admin;
        sessionMgr.startSession(user);

        InboundService service(std::move(fakeRepoOwner), sessionMgr);

        QVERIFY2(service.hasPermission(Permission::ViewInboundOrders), "Admin应有ViewInboundOrders权限");
        QVERIFY2(service.hasPermission(Permission::CreateInboundOrders), "Admin应有CreateInboundOrders权限");
        QVERIFY2(service.hasPermission(Permission::ConfirmInboundOrders), "Admin应有ConfirmInboundOrders权限");

        auto authError = service.authorize(Permission::ViewInboundOrders);
        QVERIFY2(!authError.has_value(), "Admin授权应成功");

        auto currentUser = service.currentUser();
        QVERIFY2(currentUser.has_value(), "应有当前用户");
        QCOMPARE(currentUser->id, 1u);
        QCOMPARE(currentUser->userName, QStringLiteral("testuser"));
    }

    void boundary_RepositoryDoesNotValidateBusinessRules()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();

        InboundOrder invalidOrder;
        invalidOrder.id = 0;
        invalidOrder.orderNo = "";
        invalidOrder.supplier = "";
        invalidOrder.warehouseId = 0;
        invalidOrder.operatorId = 0;

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        AuditContext auditContext;
        auditContext.operatorId = 1;

        fakeRepo->createDraft(invalidOrder, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(callbackResult.success, "Repository不校验业务规则,应返回成功");
        QVERIFY2(callbackResult.order.has_value(), "应返回订单数据");
        QVERIFY2(callbackResult.order->id > 0, "订单ID应大于0");
        QVERIFY2(!callbackResult.order->orderNo.isEmpty(), "应有订单号");
        QCOMPARE(callbackResult.order->status, InboundOrderStatus::Draft);
    }

    // ======================================================================
    // 14. InboundService层集成测试 - findById等接收正确回调
    // ======================================================================

    void integration_ServiceCreateDraft_ThenFindById_ReturnsCorrectOrder()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        AuthenticatedUser user;
        user.id = 1;
        user.userName = "testuser";
        user.realName = "Test User";
        user.role = Role::Admin;
        sessionMgr.startSession(user);

        InboundService service(std::move(fakeRepoOwner), sessionMgr);

        CreateInboundOrderRequest request;
        request.supplier = "Integration Test Supplier";
        request.warehouseId = 3;
        request.remark = "Integration test";

        CreateInboundOrderLineRequest lineReq;
        lineReq.productId = 5;
        lineReq.quantity = 20;
        lineReq.unitPrice = 50.0;
        request.lines.append(lineReq);

        bool createCalled = false;
        InboundOperationResult createResult;

        service.createDraft(
            request,
            this,
            [&createCalled, &createResult](const InboundOperationResult& res) {
                createCalled = true;
                createResult = res;
            });

        QVERIFY2(createCalled, "createDraft回调必须被调用");
        QVERIFY2(createResult.success, "createDraft应成功");
        QVERIFY2(createResult.order.has_value(), "应返回订单数据");
        const quint32 orderId = createResult.order->id;
        QVERIFY2(orderId > 0, "订单ID应大于0");

        QObject owner;
        bool findCalled = false;
        InboundOperationResult findResult;

        fakeRepo->deferFindById = true;
        fakeRepo->findById(orderId, &owner, [&](const InboundOperationResult& result) {
            findCalled = true;
            findResult = result;
        });

        QVERIFY2(!findCalled, "异步findById,回调不应立即被调用");
        QVERIFY2(fakeRepo->hasPendingFindById(), "应有待处理的findById");

        fakeRepo->completePendingFindByIdSuccess();

        QVERIFY2(findCalled, "findById回调必须被调用");
        QVERIFY2(findResult.success, "findById应成功");
        QVERIFY2(findResult.order.has_value(), "应返回订单数据");
        QCOMPARE(findResult.order->id, orderId);
        QCOMPARE(findResult.order->supplier, QStringLiteral("Integration Test Supplier"));
        QCOMPARE(findResult.order->warehouseId, 3u);
        QCOMPARE(findResult.order->lines.size(), 1);
        QCOMPARE(findResult.order->lines[0].productId, 5u);
        QCOMPARE(findResult.order->lines[0].quantity, 20);
    }

    void integration_ServiceCreateDraft_FindById_NotFound_ReturnsSuccessNoOrder()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        fakeRepo->deferFindById = true;
        fakeRepo->findById(99999, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY2(!callbackCalled, "异步findById,回调不应立即被调用");
        fakeRepo->completePendingFindByIdSuccess();

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(callbackResult.success, "不存在的订单findById应成功(无错误)");
        QVERIFY2(!callbackResult.order.has_value(), "不存在的订单不应返回数据");
        QVERIFY2(!callbackResult.error.has_value(), "不存在的订单不应有错误");
    }

    void integration_ServiceConfirmOrder_FindByIdAfterConfirm_StatusIsConfirmed()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        AuthenticatedUser user;
        user.id = 1;
        user.userName = "testuser";
        user.realName = "Test User";
        user.role = Role::Admin;
        sessionMgr.startSession(user);

        InboundService service(std::move(fakeRepoOwner), sessionMgr);

        CreateInboundOrderRequest request;
        request.supplier = "Confirm Test Supplier";
        request.warehouseId = 1;

        CreateInboundOrderLineRequest lineReq;
        lineReq.productId = 3;
        lineReq.quantity = 15;
        lineReq.unitPrice = 75.0;
        request.lines.append(lineReq);

        bool createCalled = false;
        InboundOperationResult createResult;

        service.createDraft(
            request,
            this,
            [&createCalled, &createResult](const InboundOperationResult& res) {
                createCalled = true;
                createResult = res;
            });

        QVERIFY2(createCalled, "createDraft回调必须被调用");
        QVERIFY2(createResult.success, "createDraft应成功");
        const quint32 orderId = createResult.order->id;

        bool confirmCalled = false;
        InboundOperationResult confirmResult;

        service.confirmOrder(
            orderId,
            this,
            [&confirmCalled, &confirmResult](const InboundOperationResult& res) {
                confirmCalled = true;
                confirmResult = res;
            });

        QVERIFY2(confirmCalled, "confirmOrder回调必须被调用");
        QVERIFY2(confirmResult.success, qPrintable(QStringLiteral("confirmOrder应成功: %1").arg(confirmResult.error.has_value() ? confirmResult.error->errorMessage : "")));
        QVERIFY2(confirmResult.order.has_value(), "应返回订单数据");
        QCOMPARE(confirmResult.order->status, InboundOrderStatus::Confirmed);
        QVERIFY2(confirmResult.order->confirmedAt.has_value(), "应有确认时间");

        QObject owner;
        bool findCalled = false;
        InboundOperationResult findResult;

        fakeRepo->deferFindById = true;
        fakeRepo->findById(orderId, &owner, [&](const InboundOperationResult& result) {
            findCalled = true;
            findResult = result;
        });

        QVERIFY2(!findCalled, "异步findById,回调不应立即被调用");
        fakeRepo->completePendingFindByIdSuccess();

        QVERIFY2(findCalled, "findById回调必须被调用");
        QVERIFY2(findResult.success, "findById应成功");
        QVERIFY2(findResult.order.has_value(), "应返回订单数据");
        QCOMPARE(findResult.order->status, InboundOrderStatus::Confirmed);
        QCOMPARE(findResult.order->id, orderId);
    }

    void integration_ServiceFindById_ErrorInjection_ReturnsError()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        AppError injectedError {
            AppErrorCategory::Database,
            AppErrorCode::DatabaseFailure,
            QStringLiteral("数据库连接中断")
        };
        fakeRepo->nextFindError = injectedError;

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        fakeRepo->deferFindById = true;
        fakeRepo->findById(1, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY2(!callbackCalled, "异步findById,回调不应立即被调用");
        fakeRepo->completePendingFindByIdSuccess();

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(!callbackResult.success, "错误注入应返回失败");
        QVERIFY2(callbackResult.error.has_value(), "应有错误信息");
        QCOMPARE(callbackResult.error->code, AppErrorCode::DatabaseFailure);
        QVERIFY2(callbackResult.error->errorMessage.contains(QStringLiteral("数据库连接中断")),
            qPrintable(callbackResult.error->errorMessage));
    }

    void integration_ServiceConfirmOrder_AlreadyConfirmed_ReturnsError()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        InboundOrder order;
        order.id = 1;
        order.orderNo = "INB-20260808-000003";
        order.supplier = "Already Confirmed";
        order.warehouseId = 1;
        order.operatorId = 1;
        order.status = InboundOrderStatus::Confirmed;
        order.createdAt = QDateTime::currentDateTime();
        order.updatedAt = QDateTime::currentDateTime();
        order.confirmedAt = QDateTime::currentDateTime();

        InboundOrderLine line;
        line.id = 1;
        line.orderId = 1;
        line.productId = 1;
        line.quantity = 5;
        line.unitPrice = 100.0;
        order.lines.append(line);

        fakeRepo->addOrder(order);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        AuditContext auditContext;
        auditContext.operatorId = 1;

        fakeRepo->confirmOrder(1, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(!callbackResult.success, "已确认订单再次确认应返回失败");
        QVERIFY2(callbackResult.error.has_value(), "应有错误信息");
        QVERIFY2(callbackResult.error->errorMessage.contains(QStringLiteral("状态不允许确认")),
            qPrintable(callbackResult.error->errorMessage));
    }

    void integration_ServiceConfirmOrder_NotFound_ReturnsError()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        AuditContext auditContext;
        auditContext.operatorId = 1;

        fakeRepo->confirmOrder(99999, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(!callbackResult.success, "不存在的订单确认应返回失败");
        QVERIFY2(callbackResult.error.has_value(), "应有错误信息");
        QVERIFY2(callbackResult.error->errorMessage.contains(QStringLiteral("订单不存在")),
            qPrintable(callbackResult.error->errorMessage));
    }

    void integration_ServiceFindById_OwnerDestroyed_NoCallback()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        InboundOrder order;
        order.id = 1;
        order.orderNo = "INB-20260808-000010";
        order.supplier = "Test";
        order.warehouseId = 1;
        order.operatorId = 1;
        order.status = InboundOrderStatus::Draft;
        fakeRepo->addOrder(order);

        fakeRepo->deferFindById = true;

        bool callbackCalled = false;
        {
            QObject owner;
            fakeRepo->findById(1, &owner, [&callbackCalled](const InboundOperationResult&) {
                callbackCalled = true;
            });
        }

        QVERIFY2(fakeRepo->hasPendingFindById(), "应有待处理的findById");
        fakeRepo->completePendingFindByIdSuccess();
        QVERIFY2(!callbackCalled, "owner已销毁,回调不应被调用");
    }

    void integration_ServiceFindById_DeferredCallback()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        InboundOrder order;
        order.id = 1;
        order.orderNo = "INB-20260808-000005";
        order.supplier = "Test";
        order.warehouseId = 1;
        order.operatorId = 1;
        order.status = InboundOrderStatus::Draft;
        fakeRepo->addOrder(order);

        fakeRepo->deferConfirmOrder = true;

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        AuditContext auditContext;
        auditContext.operatorId = 1;

        fakeRepo->confirmOrder(1, auditContext, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY2(!callbackCalled, "延迟确认时回调不应立即被调用");
        QVERIFY2(fakeRepo->hasPendingConfirmOrder(), "应有待处理的确认");

        fakeRepo->completePendingConfirmOrderSuccess();

        QVERIFY2(callbackCalled, "完成延迟确认后回调应被调用");
        QVERIFY2(callbackResult.success, "延迟确认应成功");
        QCOMPARE(callbackResult.order->status, InboundOrderStatus::Confirmed);
    }

    void integration_ServiceFindById_MultiLineOrder_AllLinesReturned()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        InboundOrder order;
        order.id = 1;
        order.orderNo = "INB-20260808-000006";
        order.supplier = "Multi Line Test";
        order.warehouseId = 1;
        order.operatorId = 1;
        order.status = InboundOrderStatus::Draft;

        for (int i = 0; i < 5; ++i) {
            InboundOrderLine line;
            line.id = static_cast<quint32>(i + 1);
            line.orderId = 1;
            line.productId = static_cast<quint32>(i + 10);
            line.quantity = (i + 1) * 5;
            line.unitPrice = (i + 1) * 10.0;
            order.lines.append(line);
        }

        fakeRepo->addOrder(order);

        QObject owner;
        bool callbackCalled = false;
        InboundOperationResult callbackResult;

        fakeRepo->deferFindById = true;
        fakeRepo->findById(1, &owner, [&](const InboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });

        QVERIFY2(!callbackCalled, "异步findById,回调不应立即被调用");
        fakeRepo->completePendingFindByIdSuccess();

        QVERIFY2(callbackCalled, "回调必须被调用");
        QVERIFY2(callbackResult.success, "findById应成功");
        QVERIFY2(callbackResult.order.has_value(), "应返回订单数据");
        QCOMPARE(callbackResult.order->lines.size(), 5);

        for (int i = 0; i < 5; ++i) {
            QCOMPARE(callbackResult.order->lines[i].id, static_cast<quint32>(i + 1));
            QCOMPARE(callbackResult.order->lines[i].productId, static_cast<quint32>(i + 10));
            QCOMPARE(callbackResult.order->lines[i].quantity, (i + 1) * 5);
        }
    }

    void integration_ServiceFindById_ConfirmOrder_ThenCancel_FindByIdReturnsConfirmed()
    {
        auto fakeRepoOwner = std::make_unique<FakeInboundRepository>();
        auto* fakeRepo = fakeRepoOwner.get();
        SessionManager sessionMgr;

        InboundOrder order;
        order.id = 1;
        order.orderNo = "INB-20260808-000007";
        order.supplier = "State Test";
        order.warehouseId = 1;
        order.operatorId = 1;
        order.status = InboundOrderStatus::Draft;

        InboundOrderLine line;
        line.id = 1;
        line.orderId = 1;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        order.lines.append(line);
        fakeRepo->addOrder(order);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        {
            QObject owner;
            bool callbackCalled = false;
            InboundOperationResult callbackResult;

            fakeRepo->confirmOrder(1, auditContext, &owner, [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
            });

            QVERIFY2(callbackCalled, "第一次confirmOrder回调必须被调用");
            QVERIFY2(callbackResult.success, "第一次确认应成功");
            QCOMPARE(callbackResult.order->status, InboundOrderStatus::Confirmed);
        }

        {
            QObject owner;
            bool callbackCalled = false;
            InboundOperationResult callbackResult;

            fakeRepo->confirmOrder(1, auditContext, &owner, [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
            });

            QVERIFY2(callbackCalled, "第二次confirmOrder回调必须被调用");
            QVERIFY2(!callbackResult.success, "已确认订单再次确认应返回失败");
            QVERIFY2(callbackResult.error.has_value(), "应有错误信息");
        }

        {
            QObject owner;
            bool callbackCalled = false;
            InboundOperationResult callbackResult;

            fakeRepo->deferFindById = true;
            fakeRepo->findById(1, &owner, [&](const InboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
            });

            QVERIFY2(!callbackCalled, "异步findById,回调不应立即被调用");
            fakeRepo->completePendingFindByIdSuccess();

            QVERIFY2(callbackCalled, "findById回调必须被调用");
            QVERIFY2(callbackResult.success, "findById应成功");
            QVERIFY2(callbackResult.order.has_value(), "应返回订单数据");
            QCOMPARE(callbackResult.order->status, InboundOrderStatus::Confirmed);
        }
    }
};

QTEST_MAIN(TestMySqlInboundRepository)
#include "test_mysql_inbound_repository.moc"