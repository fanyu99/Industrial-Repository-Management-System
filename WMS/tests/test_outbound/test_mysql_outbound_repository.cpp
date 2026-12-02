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

#include "AppError.h"
#include "AuthenticatedUser.h"
#include "ConfigManager.h"
#include "DatabaseExecutor.h"
#include "DatabaseTypes.h"
#include "FakeOutboundRepository.h"
#include "MySqlOutboundRepository.h"
#include "OutboundDto.h"
#include "OutboundOrder.h"
#include "OutboundRequests.h"
#include "OutboundService.h"
#include "PageDto.h"
#include "Permission.h"
#include "Role.h"
#include "SessionManager.h"

class TestMySqlOutboundRepository : public QObject {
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

    static QString uniqueRecipient()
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
        const QString connName = QStringLiteral("verify_conn_outbound");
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
        MySqlOutboundRepository& repository,
        QObject& owner,
        quint32& outId)
    {
        OutboundOrder order;
        order.recipient = uniqueRecipient();
        order.warehouseId = 1;
        order.operatorId = 1;

        OutboundOrderLine line;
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

        repository.createDraft(order, auditContext, &owner, [&](const OutboundOperationResult& result) {
            if (result.success && result.order.has_value()) {
                outId = result.order->id;
                success = true;
            }
            loop.quit();
        });

        loop.exec();
        return success;
    }

    bool ensureStock(quint32 productId, quint32 warehouseId, int quantity)
    {
        if (!openVerifyDb()) {
            return false;
        }
        QSqlQuery q(verifyDb_);
        q.prepare(QStringLiteral(
            "INSERT INTO stock_balance (product_id, warehouse_id, quantity, created_at, updated_at) "
            "VALUES (:productId, :warehouseId, :quantity, NOW(3), NOW(3)) "
            "ON DUPLICATE KEY UPDATE quantity = GREATEST(quantity, :quantity2), updated_at = NOW(3)"));
        q.bindValue(":productId", productId);
        q.bindValue(":warehouseId", warehouseId);
        q.bindValue(":quantity", quantity);
        q.bindValue(":quantity2", quantity);
        return q.exec();
    }

    qint64 getStockBalance(quint32 productId, quint32 warehouseId)
    {
        if (!openVerifyDb()) {
            return -1;
        }
        QSqlQuery q(verifyDb_);
        q.prepare(QStringLiteral(
            "SELECT COALESCE(SUM(quantity), 0) FROM stock_balance "
            "WHERE product_id = :pid AND warehouse_id = :wid"));
        q.bindValue(":pid", productId);
        q.bindValue(":wid", warehouseId);
        if (!q.exec() || !q.next()) {
            return -1;
        }
        return q.value(0).toLongLong();
    }

    void cleanupTestData(quint32 orderId)
    {
        if (!openVerifyDb()) {
            return;
        }
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral("DELETE FROM stock_movements WHERE source_type = 'outbound' AND source_id = :id"));
            q.bindValue(":id", orderId);
            q.exec();
        }
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral("DELETE FROM audit_logs WHERE target_type = 'outbound' AND target_id = :id"));
            q.bindValue(":id", orderId);
            q.exec();
        }
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral("DELETE FROM outbound_details WHERE order_id = :id"));
            q.bindValue(":id", orderId);
            q.exec();
        }
        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral("DELETE FROM outbound_orders WHERE id = :id"));
            q.bindValue(":id", orderId);
            q.exec();
        }
    }

private slots:
    // ======================================================================
    // 1. mapDatabaseErrorToAppError
    // ======================================================================

    void mapError_DefaultParameters_ReturnsGenericError()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::None;
        error.message = "test";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::UnknownError);
        QCOMPARE(result.errorMessage, QStringLiteral("数据库错误"));
    }

    void mapError_QueueFull()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::QueueFull;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::RepositoryFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("队列已满")));
    }

    void mapError_InvalidTask()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::InvalidTask;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::RepositoryFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("任务无效")));
    }

    void mapError_ShuttingDown()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ShuttingDown;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::System);
        QCOMPARE(result.code, AppErrorCode::UnknownError);
        QVERIFY(result.errorMessage.contains(QStringLiteral("系统正在关闭")));
    }

    void mapError_PrepareFailed()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::PrepareFailed;
        error.databaseText = "syntax error";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("数据库操作失败")));
    }

    void mapError_ExecuteFailed()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.databaseText = "exec error";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("数据库操作失败")));
    }

    void mapError_TransactionFailed()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.databaseText = "txn error";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("数据库操作失败")));
    }

    void mapError_Cancelled()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::Cancelled;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("操作已取消")));
    }

    void mapError_ConnectionFailed()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ConnectionFailed;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("连接失败")));
    }

    void mapError_ResultTooLarge()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ResultTooLarge;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("结果集过大")));
    }

    void mapError_Generic1062()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "duplicate";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(error);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("目标已存在")));
    }

    // ===== confirmOrder 上下文精确映射 =====

    void mapError_ConfirmOrder_Statement1_NotDraft()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::None;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 1, 1);
        QCOMPARE(result.category, AppErrorCategory::Validation);
        QCOMPARE(result.code, AppErrorCode::InvalidOutboundOrder);
        QVERIFY(result.errorMessage.contains(QStringLiteral("订单不存在或状态不是草稿")));
    }

    void mapError_ConfirmOrder_Statement2_InsufficientStock_SingleLine()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::None;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 2, 1);
        QCOMPARE(result.category, AppErrorCategory::Validation);
        QCOMPARE(result.code, AppErrorCode::InsufficientStock);
    }

    void mapError_ConfirmOrder_Statement3_InsufficientStock_MultiLine()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::None;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 3, 3);
        QCOMPARE(result.category, AppErrorCategory::Validation);
        QCOMPARE(result.code, AppErrorCode::InsufficientStock);
    }

    void mapError_ConfirmOrder_AuditLogFailure()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::None;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 4, 1);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::RepositoryFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("审计日志写入异常")));
    }

    void mapError_ConfirmOrder_NegativeLineCount_StillMaps()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::None;
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 2, -1);
        QCOMPARE(result.category, AppErrorCategory::Validation);
        QCOMPARE(result.code, AppErrorCode::InsufficientStock);
    }

    void mapError_ConfirmOrder_DuplicateMovementNo()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "uk_movement_idem duplicate";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 3, 1);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("库存流水编号已存在")));
    }

    void mapError_ConfirmOrder_DuplicateMovementNoFallback()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "other duplicate";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 3, 1);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("库存流水编号冲突")));
    }

    void mapError_ConfirmOrder_ConnectionFailed()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ConnectionFailed;
        error.message = "connection refused";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("confirmOrder"), 2, 1);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("连接失败")));
    }

    // ===== createDraft 上下文精确映射 =====

    void mapError_CreateDraft_Statement2_DuplicateOrderNo()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "Duplicate entry";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("createDraft"), 2);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("订单编号已存在")));
    }

    void mapError_CreateDraft_ForeignKeyConstraint()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.nativeErrorCode = QStringLiteral("1452");
        error.databaseText = "foreign key constraint fails";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("createDraft"), 5);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("产品ID")));
    }

    void mapError_NegativeFailedStatementIndex_NoSpecificMapping()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::ExecuteFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "test";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("createDraft"), -1);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("目标已存在")));
    }

    void mapError_UnknownOperationContext()
    {
        DatabaseError error;
        error.code = DatabaseErrorCode::TransactionFailed;
        error.nativeErrorCode = QStringLiteral("1062");
        error.databaseText = "test";
        const AppError result = MySqlOutboundRepository::mapDatabaseErrorToAppError(
            error, QStringLiteral("unknown"), 1, -1);
        QCOMPARE(result.category, AppErrorCategory::Database);
        QCOMPARE(result.code, AppErrorCode::DatabaseFailure);
        QVERIFY(result.errorMessage.contains(QStringLiteral("目标已存在")));
    }

    // ======================================================================
    // 2. mapDatabaseStatusToEnum / mapEnumToDatabaseStatus
    // ======================================================================

    void mapStatus_DraftStringToEnum()
    {
        QCOMPARE(MySqlOutboundRepository::mapDatabaseStatusToEnum(QStringLiteral("draft")), OutboundOrderStatus::Draft);
    }

    void mapStatus_ConfirmedStringToEnum()
    {
        QCOMPARE(MySqlOutboundRepository::mapDatabaseStatusToEnum(QStringLiteral("confirmed")), OutboundOrderStatus::Confirmed);
    }

    void mapStatus_CancelledStringToEnum()
    {
        QCOMPARE(MySqlOutboundRepository::mapDatabaseStatusToEnum(QStringLiteral("cancelled")), OutboundOrderStatus::Cancelled);
    }

    void mapStatus_UnknownString_ReturnsDefaultDraft()
    {
        QCOMPARE(MySqlOutboundRepository::mapDatabaseStatusToEnum(QStringLiteral("unknown")), OutboundOrderStatus::Draft);
    }

    void mapStatus_EmptyString_ReturnsDefaultDraft()
    {
        QCOMPARE(MySqlOutboundRepository::mapDatabaseStatusToEnum(QString()), OutboundOrderStatus::Draft);
    }

    void mapStatus_DraftEnumToString()
    {
        QCOMPARE(MySqlOutboundRepository::mapEnumToDatabaseStatus(OutboundOrderStatus::Draft), QStringLiteral("draft"));
    }

    void mapStatus_ConfirmedEnumToString()
    {
        QCOMPARE(MySqlOutboundRepository::mapEnumToDatabaseStatus(OutboundOrderStatus::Confirmed), QStringLiteral("confirmed"));
    }

    void mapStatus_CancelledEnumToString()
    {
        QCOMPARE(MySqlOutboundRepository::mapEnumToDatabaseStatus(OutboundOrderStatus::Cancelled), QStringLiteral("cancelled"));
    }

    void mapStatus_RoundTrip_Draft()
    {
        const auto str = MySqlOutboundRepository::mapEnumToDatabaseStatus(OutboundOrderStatus::Draft);
        QCOMPARE(MySqlOutboundRepository::mapDatabaseStatusToEnum(str), OutboundOrderStatus::Draft);
    }

    void mapStatus_RoundTrip_Confirmed()
    {
        const auto str = MySqlOutboundRepository::mapEnumToDatabaseStatus(OutboundOrderStatus::Confirmed);
        QCOMPARE(MySqlOutboundRepository::mapDatabaseStatusToEnum(str), OutboundOrderStatus::Confirmed);
    }

    void mapStatus_RoundTrip_Cancelled()
    {
        const auto str = MySqlOutboundRepository::mapEnumToDatabaseStatus(OutboundOrderStatus::Cancelled);
        QCOMPARE(MySqlOutboundRepository::mapDatabaseStatusToEnum(str), OutboundOrderStatus::Cancelled);
    }

    // ======================================================================
    // 3. mapOutboundOrderLine
    // ======================================================================

    void mapLine_NormalData_ReturnsLine()
    {
        QStringList columns { "lineId", "orderId", "productId", "quantity", "unitPrice" };
        QVariantList row { QVariant(1u), QVariant(2u), QVariant(3u), QVariant(10), QVariant(99.99) };
        const auto result = MySqlOutboundRepository::mapOutboundOrderLine(columns, row);
        QVERIFY(result.has_value());
        QCOMPARE(result->id, 1u);
        QCOMPARE(result->orderId, 2u);
        QCOMPARE(result->productId, 3u);
        QCOMPARE(result->quantity, 10);
        QCOMPARE(result->unitPrice, 99.99);
    }

    void mapLine_WrongColumnCount_ReturnsNullopt()
    {
        QStringList columns { "lineId", "orderId", "productId", "quantity" };
        QVariantList row { QVariant(1u), QVariant(2u), QVariant(3u), QVariant(10), QVariant(99.99) };
        QVERIFY(!MySqlOutboundRepository::mapOutboundOrderLine(columns, row).has_value());
    }

    void mapLine_TooFewColumns_ReturnsNullopt()
    {
        QStringList columns { "lineId", "orderId", "productId" };
        QVariantList row { QVariant(1u), QVariant(2u), QVariant(3u) };
        QVERIFY(!MySqlOutboundRepository::mapOutboundOrderLine(columns, row).has_value());
    }

    void mapLine_TooManyColumns_ReturnsNullopt()
    {
        QStringList columns { "lineId", "orderId", "productId", "quantity", "unitPrice", "extra" };
        QVariantList row { QVariant(1u), QVariant(2u), QVariant(3u), QVariant(10), QVariant(99.99), QVariant("extra") };
        QVERIFY(!MySqlOutboundRepository::mapOutboundOrderLine(columns, row).has_value());
    }

    void mapLine_ZeroId_ReturnsNullopt()
    {
        QStringList columns { "lineId", "orderId", "productId", "quantity", "unitPrice" };
        QVariantList row { QVariant(0u), QVariant(2u), QVariant(3u), QVariant(10), QVariant(99.99) };
        QVERIFY(!MySqlOutboundRepository::mapOutboundOrderLine(columns, row).has_value());
    }

    void mapLine_ZeroOrderId_ReturnsNullopt()
    {
        QStringList columns { "lineId", "orderId", "productId", "quantity", "unitPrice" };
        QVariantList row { QVariant(1u), QVariant(0u), QVariant(3u), QVariant(10), QVariant(99.99) };
        QVERIFY(!MySqlOutboundRepository::mapOutboundOrderLine(columns, row).has_value());
    }

    void mapLine_ZeroProductId_ReturnsNullopt()
    {
        QStringList columns { "lineId", "orderId", "productId", "quantity", "unitPrice" };
        QVariantList row { QVariant(1u), QVariant(2u), QVariant(0u), QVariant(10), QVariant(99.99) };
        QVERIFY(!MySqlOutboundRepository::mapOutboundOrderLine(columns, row).has_value());
    }

    void mapLine_NegativeQuantity_ReturnsNullopt()
    {
        QStringList columns { "lineId", "orderId", "productId", "quantity", "unitPrice" };
        QVariantList row { QVariant(1u), QVariant(2u), QVariant(3u), QVariant(-1), QVariant(99.99) };
        QVERIFY(!MySqlOutboundRepository::mapOutboundOrderLine(columns, row).has_value());
    }

    void mapLine_NegativeUnitPrice_ReturnsNullopt()
    {
        QStringList columns { "lineId", "orderId", "productId", "quantity", "unitPrice" };
        QVariantList row { QVariant(1u), QVariant(2u), QVariant(3u), QVariant(10), QVariant(-0.01) };
        QVERIFY(!MySqlOutboundRepository::mapOutboundOrderLine(columns, row).has_value());
    }

    void mapLine_ZeroQuantity_ReturnsNullopt()
    {
        QStringList columns { "lineId", "orderId", "productId", "quantity", "unitPrice" };
        QVariantList row { QVariant(1u), QVariant(2u), QVariant(3u), QVariant(0), QVariant(99.99) };
        QVERIFY(!MySqlOutboundRepository::mapOutboundOrderLine(columns, row).has_value());
    }

    // ======================================================================
    // 4. findById
    // ======================================================================

    void findById_InvalidId_Zero()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        repository.findById(0, &owner, [&](const OutboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });
        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::InvalidOutboundOrder);
        QVERIFY(callbackResult.error->errorMessage.contains(QStringLiteral("ID无效")));
    }

    void findById_NullOwner_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        bool callbackCalled = false;
        repository.findById(1, nullptr, [&](const OutboundOperationResult&) {
            callbackCalled = true;
        });
        QVERIFY(!callbackCalled);
    }

    void findById_SubmitsTaskAndTriggersCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);
        repository.findById(1, &owner, [&](const OutboundOperationResult&) {
            callbackCalled = true;
            loop.quit();
        });
        loop.exec();
        QVERIFY(callbackCalled);
    }

    void findById_OwnerDestroyed_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject* owner = new QObject();
        bool callbackCalled = false;
        QSignalSpy spy(&executor, &DatabaseExecutor::taskFinished);
        repository.findById(1, owner, [&callbackCalled](const OutboundOperationResult&) {
            callbackCalled = true;
        });
        delete owner;
        QVERIFY(spy.wait(10000));
        QVERIFY(!callbackCalled);
    }

    // ======================================================================
    // 5. findByOrderNo
    // ======================================================================

    void findByOrderNo_EmptyOrderNo_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        repository.findByOrderNo(QString(), &owner, [&](const OutboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });
        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::InvalidOutboundOrder);
    }

    void findByOrderNo_WhitespaceOnly_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        repository.findByOrderNo(QStringLiteral("   "), &owner, [&](const OutboundOperationResult& result) {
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
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);
        repository.findByOrderNo(QStringLiteral("OUT-00000000-000000"), &owner,
            [&](const OutboundOperationResult&) {
                callbackCalled = true;
                loop.quit();
            });
        loop.exec();
        QVERIFY(callbackCalled);
    }

    void findByOrderNo_OwnerDestroyed_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject* owner = new QObject();
        bool callbackCalled = false;
        QSignalSpy spy(&executor, &DatabaseExecutor::taskFinished);
        repository.findByOrderNo(QStringLiteral("OUT-00000000-000000"), owner,
            [&callbackCalled](const OutboundOperationResult&) {
                callbackCalled = true;
            });
        delete owner;
        QVERIFY(spy.wait(10000));
        QVERIFY(!callbackCalled);
    }

    // ======================================================================
    // 6. listOrders
    // ======================================================================

    void listOrders_InvalidPage_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundPageResult callbackResult;
        OutboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 0;
        pageRequest.pageSize = 10;
        repository.listOrders(filter, pageRequest, &owner, [&](const OutboundPageResult& result) {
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
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundPageResult callbackResult;
        OutboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = -1;
        repository.listOrders(filter, pageRequest, &owner, [&](const OutboundPageResult& result) {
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
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOrderFilter filter;
        filter.keyword = QStringLiteral("test");
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;
        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);
        repository.listOrders(filter, pageRequest, &owner, [&](const OutboundPageResult&) {
            callbackCalled = true;
            loop.quit();
        });
        loop.exec();
        QVERIFY(callbackCalled);
    }

    void listOrders_WithStatusFilter_SubmitsTask()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOrderFilter filter;
        filter.status = OutboundOrderStatus::Draft;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;
        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);
        repository.listOrders(filter, pageRequest, &owner, [&](const OutboundPageResult&) {
            callbackCalled = true;
            loop.quit();
        });
        loop.exec();
        QVERIFY(callbackCalled);
    }

    void listOrders_WithWarehouseFilter_SubmitsTask()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOrderFilter filter;
        filter.warehouseId = 1;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;
        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);
        repository.listOrders(filter, pageRequest, &owner, [&](const OutboundPageResult&) {
            callbackCalled = true;
            loop.quit();
        });
        loop.exec();
        QVERIFY(callbackCalled);
    }

    void listOrders_WithAllFilters_SubmitsTask()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOrderFilter filter;
        filter.keyword = QStringLiteral("test");
        filter.status = OutboundOrderStatus::Draft;
        filter.warehouseId = 1;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;
        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);
        repository.listOrders(filter, pageRequest, &owner, [&](const OutboundPageResult&) {
            callbackCalled = true;
            loop.quit();
        });
        loop.exec();
        QVERIFY(callbackCalled);
    }

    void listOrders_NoFilters_SubmitsTask()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;
        QEventLoop loop;
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(10000);
        repository.listOrders(filter, pageRequest, &owner, [&](const OutboundPageResult&) {
            callbackCalled = true;
            loop.quit();
        });
        loop.exec();
        QVERIFY(callbackCalled);
    }

    void listOrders_OwnerDestroyed_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject* owner = new QObject();
        bool callbackCalled = false;
        OutboundOrderFilter filter;
        PageRequest pageRequest;
        pageRequest.page = 1;
        pageRequest.pageSize = 10;
        QSignalSpy spy(&executor, &DatabaseExecutor::taskFinished);
        repository.listOrders(filter, pageRequest, owner, [&callbackCalled](const OutboundPageResult&) {
            callbackCalled = true;
        });
        delete owner;
        QVERIFY(spy.wait(10000));
        QVERIFY(!callbackCalled);
    }

    // ======================================================================
    // 7. createDraft
    // ======================================================================

    void createDraft_InvalidParams_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        OutboundOrder order;
        AuditContext auditContext;
        auditContext.operatorId = 1;
        repository.createDraft(order, auditContext, &owner, [&](const OutboundOperationResult& result) {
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
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        OutboundOrder order;
        order.recipient = uniqueRecipient();
        order.warehouseId = 1;
        order.operatorId = 1;
        AuditContext auditContext;
        auditContext.operatorId = 1;
        repository.createDraft(order, auditContext, &owner, [&](const OutboundOperationResult& result) {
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
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        OutboundOrder order;
        order.recipient = uniqueRecipient();
        order.warehouseId = 1;
        order.operatorId = 1;
        OutboundOrderLine line;
        line.productId = 1;
        line.quantity = 0;
        line.unitPrice = 100.0;
        order.lines.append(line);
        AuditContext auditContext;
        auditContext.operatorId = 1;
        repository.createDraft(order, auditContext, &owner, [&](const OutboundOperationResult& result) {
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
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOrder order;
        order.recipient = uniqueRecipient();
        order.warehouseId = 1;
        order.operatorId = 1;
        OutboundOrderLine line;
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
        repository.createDraft(order, auditContext, &owner, [&](const OutboundOperationResult&) {
            callbackCalled = true;
            loop.quit();
        });
        loop.exec();
        QVERIFY(callbackCalled);
    }

    void createDraft_OwnerDestroyed_NoCallback()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject* owner = new QObject();
        bool callbackCalled = false;
        OutboundOrder order;
        order.recipient = uniqueRecipient();
        order.warehouseId = 1;
        order.operatorId = 1;
        OutboundOrderLine line;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        order.lines.append(line);
        AuditContext auditContext;
        auditContext.operatorId = 1;
        QSignalSpy spy(&executor, &DatabaseExecutor::taskFinished);
        repository.createDraft(order, auditContext, owner, [&callbackCalled](const OutboundOperationResult&) {
            callbackCalled = true;
        });
        delete owner;
        QVERIFY(spy.wait(15000));
        QVERIFY(!callbackCalled);
    }

    // ======================================================================
    // 8. confirmOrder - 参数校验与owner生命周期
    // ======================================================================

    void confirmOrder_InvalidId_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        AuditContext auditContext;
        auditContext.operatorId = 1;
        repository.confirmOrder(0, auditContext, &owner, [&](const OutboundOperationResult& result) {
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
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;
        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        AuditContext auditContext;
        auditContext.operatorId = 0;
        repository.confirmOrder(1, auditContext, &owner, [&](const OutboundOperationResult& result) {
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
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject* owner = new QObject();
        bool callbackCalled = false;
        AuditContext auditContext;
        auditContext.operatorId = 1;
        QSignalSpy spy(&executor, &DatabaseExecutor::taskFinished);
        repository.confirmOrder(1, auditContext, owner, [&callbackCalled](const OutboundOperationResult&) {
            callbackCalled = true;
        });
        delete owner;
        QVERIFY(spy.wait(10000));
        QVERIFY(!callbackCalled);
    }

    // ======================================================================
    // 8a. confirmOrder - 正常确认 / 重复确认 / 多行 / 库存扣减 / 回滚
    //     注意: confirmOrder 是 3 跳异步(预读→事务→回查),测试等待回调即可
    // ======================================================================

    void confirmOrder_Normal_Success()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);
        QVERIFY(ensureStock(1, 1, 100));

        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            AuditContext auditContext;
            auditContext.operatorId = 1;
            repository.confirmOrder(draftId, auditContext, &owner, [&](const OutboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(callbackCalled);
        QVERIFY(callbackResult.success);
        QVERIFY(callbackResult.order.has_value());
        QCOMPARE(callbackResult.order->status, OutboundOrderStatus::Confirmed);
        QCOMPARE(callbackResult.order->id, draftId);
        QCOMPARE(getStockBalance(1, 1), 90);

        cleanupTestData(draftId);
    }

    void confirmOrder_DuplicateConfirm_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);
        QVERIFY(ensureStock(1, 1, 100));

        // 第一次确认
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            AuditContext auditContext;
            auditContext.operatorId = 1;
            repository.confirmOrder(draftId, auditContext, &owner, [&](const OutboundOperationResult&) {
                loop.quit();
            });
            loop.exec();
        }

        // 第二次确认（重复）
        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            AuditContext auditContext;
            auditContext.operatorId = 1;
            repository.confirmOrder(draftId, auditContext, &owner, [&](const OutboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::InvalidOutboundOrder);

        cleanupTestData(draftId);
    }

    void confirmOrder_MultiLine_Success()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;

        OutboundOrder order;
        order.recipient = uniqueRecipient();
        order.warehouseId = 1;
        order.operatorId = 1;

        OutboundOrderLine line1;
        line1.productId = 1;
        line1.quantity = 5;
        line1.unitPrice = 100.0;
        order.lines.append(line1);

        OutboundOrderLine line2;
        line2.productId = 2;
        line2.quantity = 10;
        line2.unitPrice = 200.0;
        order.lines.append(line2);

        OutboundOrderLine line3;
        line3.productId = 3;
        line3.quantity = 15;
        line3.unitPrice = 300.0;
        order.lines.append(line3);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        quint32 draftId = 0;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            repository.createDraft(order, auditContext, &owner, [&](const OutboundOperationResult& result) {
                if (result.success && result.order.has_value()) {
                    draftId = result.order->id;
                }
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(draftId > 0);

        QVERIFY(ensureStock(1, 1, 100));
        QVERIFY(ensureStock(2, 1, 100));
        QVERIFY(ensureStock(3, 1, 100));

        qint64 stock1Before = getStockBalance(1, 1);
        qint64 stock2Before = getStockBalance(2, 1);
        qint64 stock3Before = getStockBalance(3, 1);

        bool confirmCalled = false;
        OutboundOperationResult confirmResult;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            repository.confirmOrder(draftId, auditContext, &owner, [&](const OutboundOperationResult& result) {
                confirmCalled = true;
                confirmResult = result;
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(confirmCalled);
        QVERIFY(confirmResult.success);
        QCOMPARE(confirmResult.order->lines.size(), 3);
        QCOMPARE(getStockBalance(1, 1), stock1Before - 5);
        QCOMPARE(getStockBalance(2, 1), stock2Before - 10);
        QCOMPARE(getStockBalance(3, 1), stock3Before - 15);

        // 验证 stock_movements 记录了3条流水且 movement_no 唯一
        if (openVerifyDb()) {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT movement_no FROM stock_movements "
                "WHERE source_type = 'outbound' AND source_id = :id "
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

        cleanupTestData(draftId);
    }

    void confirmOrder_AfterConfirm_FindByIdStatusIsConfirmed()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);
        QVERIFY(ensureStock(1, 1, 100));

        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            AuditContext auditContext;
            auditContext.operatorId = 1;
            repository.confirmOrder(draftId, auditContext, &owner, [&](const OutboundOperationResult&) {
                loop.quit();
            });
            loop.exec();
        }

        bool findCalled = false;
        OutboundOperationResult findResult;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(10000);
            repository.findById(draftId, &owner, [&](const OutboundOperationResult& result) {
                findCalled = true;
                findResult = result;
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(findCalled);
        QVERIFY(findResult.success);
        QVERIFY(findResult.order.has_value());
        QCOMPARE(findResult.order->status, OutboundOrderStatus::Confirmed);

        cleanupTestData(draftId);
    }

    void confirmOrder_AuditLog_WrittenOnConfirm()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);
        QVERIFY(ensureStock(1, 1, 100));

        if (!openVerifyDb()) {
            QSKIP("Cannot open verify database, skipping");
        }

        bool callbackCalled = false;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            AuditContext auditContext;
            auditContext.operatorId = 1;
            repository.confirmOrder(draftId, auditContext, &owner, [&](const OutboundOperationResult& result) {
                callbackCalled = true;
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(callbackCalled);

        {
            QSqlQuery q(verifyDb_);
            q.prepare(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs WHERE target_type = 'outbound' AND target_id = :id"));
            q.bindValue(":id", draftId);
            QVERIFY(q.exec());
            QVERIFY(q.next());
            QVERIFY(q.value(0).toInt() > 0);
        }

        cleanupTestData(draftId);
    }

    // ======================================================================
    // 8b. confirmOrder - 库存不足（单行/多行）—— 核心测试
    // ======================================================================

    void confirmOrder_SingleLine_InsufficientStock_ReturnsError()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);

        // 设置库存不足（需要10，仅提供5）
        QVERIFY(ensureStock(1, 1, 5));

        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            AuditContext auditContext;
            auditContext.operatorId = 1;
            repository.confirmOrder(draftId, auditContext, &owner, [&](const OutboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::InsufficientStock);
        QVERIFY(callbackResult.error->errorMessage.contains(QStringLiteral("库存不足")));

        // 验证库存未变（事务回滚）
        QCOMPARE(getStockBalance(1, 1), 5);

        cleanupTestData(draftId);
    }

    void confirmOrder_MultiLine_OneInsufficient_AllRolledBack()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;

        OutboundOrder order;
        order.recipient = uniqueRecipient();
        order.warehouseId = 1;
        order.operatorId = 1;

        OutboundOrderLine line1;
        line1.productId = 1;
        line1.quantity = 10;
        line1.unitPrice = 100.0;
        order.lines.append(line1);

        OutboundOrderLine line2;
        line2.productId = 2;
        line2.quantity = 20;
        line2.unitPrice = 200.0;
        order.lines.append(line2);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        quint32 draftId = 0;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            repository.createDraft(order, auditContext, &owner, [&](const OutboundOperationResult& result) {
                if (result.success && result.order.has_value()) {
                    draftId = result.order->id;
                }
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(draftId > 0);

        // 产品1库存充足(100)，产品2库存不足(10)
        QVERIFY(ensureStock(1, 1, 100));
        QVERIFY(ensureStock(2, 1, 10));

        qint64 stock1Before = getStockBalance(1, 1);
        qint64 stock2Before = getStockBalance(2, 1);

        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            repository.confirmOrder(draftId, auditContext, &owner, [&](const OutboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::InsufficientStock);

        // 验证库存未变（事务回滚）
        QCOMPARE(getStockBalance(1, 1), stock1Before);
        QCOMPARE(getStockBalance(2, 1), stock2Before);

        cleanupTestData(draftId);
    }

    void confirmOrder_MultiLine_AllInsufficient_AllRolledBack()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;

        OutboundOrder order;
        order.recipient = uniqueRecipient();
        order.warehouseId = 1;
        order.operatorId = 1;

        OutboundOrderLine line1;
        line1.productId = 1;
        line1.quantity = 50;
        line1.unitPrice = 100.0;
        order.lines.append(line1);

        OutboundOrderLine line2;
        line2.productId = 2;
        line2.quantity = 60;
        line2.unitPrice = 200.0;
        order.lines.append(line2);

        OutboundOrderLine line3;
        line3.productId = 3;
        line3.quantity = 70;
        line3.unitPrice = 300.0;
        order.lines.append(line3);

        AuditContext auditContext;
        auditContext.operatorId = 1;

        quint32 draftId = 0;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            repository.createDraft(order, auditContext, &owner, [&](const OutboundOperationResult& result) {
                if (result.success && result.order.has_value()) {
                    draftId = result.order->id;
                }
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(draftId > 0);

        // 所有产品库存都不足
        QVERIFY(ensureStock(1, 1, 10));
        QVERIFY(ensureStock(2, 1, 20));
        QVERIFY(ensureStock(3, 1, 30));

        qint64 stock1Before = getStockBalance(1, 1);
        qint64 stock2Before = getStockBalance(2, 1);
        qint64 stock3Before = getStockBalance(3, 1);

        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            repository.confirmOrder(draftId, auditContext, &owner, [&](const OutboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::InsufficientStock);

        // 验证所有库存未变（事务回滚）
        QCOMPARE(getStockBalance(1, 1), stock1Before);
        QCOMPARE(getStockBalance(2, 1), stock2Before);
        QCOMPARE(getStockBalance(3, 1), stock3Before);

        cleanupTestData(draftId);
    }

    void confirmOrder_ZeroStock_ReturnsInsufficientStock()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        QObject owner;

        quint32 draftId = 0;
        QVERIFY(createDraftAndGetId(executor, repository, owner, draftId));
        QVERIFY(draftId > 0);

        // 库存为0（需要10）
        QVERIFY(ensureStock(1, 1, 0));

        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        {
            QEventLoop loop;
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
            watchdog.start(15000);
            AuditContext auditContext;
            auditContext.operatorId = 1;
            repository.confirmOrder(draftId, auditContext, &owner, [&](const OutboundOperationResult& result) {
                callbackCalled = true;
                callbackResult = result;
                loop.quit();
            });
            loop.exec();
        }
        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
        QCOMPARE(callbackResult.error->code, AppErrorCode::InsufficientStock);

        cleanupTestData(draftId);
    }

    // ======================================================================
    // 9. 构造函数与边界条件
    // ======================================================================

    void constructor_StaticColumnsMatchExpected()
    {
        QCOMPARE(MySqlOutboundRepository::headerColumns, 10);
        QCOMPARE(MySqlOutboundRepository::linesColumns, 5);
    }

    void constructor_ShutDownExecutor_StillOperable()
    {
        if (!hasConfig()) {
            QSKIP("Config file not found");
        }
        DatabaseExecutor executor(loadConfig());
        if (!waitForReady(executor)) {
            QSKIP("DatabaseExecutor not ready");
        }
        MySqlOutboundRepository repository(executor);
        executor.shutdown();
        // shutdown 后调用应安全返回错误
        QObject owner;
        bool callbackCalled = false;
        OutboundOperationResult callbackResult;
        repository.findById(1, &owner, [&](const OutboundOperationResult& result) {
            callbackCalled = true;
            callbackResult = result;
        });
        QVERIFY(callbackCalled);
        QVERIFY(!callbackResult.success);
        QVERIFY(callbackResult.error.has_value());
    }
};

QTEST_MAIN(TestMySqlOutboundRepository)
#include "test_mysql_outbound_repository.moc"