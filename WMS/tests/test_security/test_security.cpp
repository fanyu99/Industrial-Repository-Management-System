#include "AuthenticatedUser.h"
#include "PasswordHasher.h"
#include "Permission.h"
#include "QtTest/qtestcase.h"
#include "Role.h"
#include "SessionManager.h"
#include <QSignalSpy>
#include <QTest>
#include <QtTest/QtTest>
class test_security : public QObject {
    Q_OBJECT

private slots:
    // PasswordHasher tests
    void test_validPolicy();
    void test_invalidPolicy();
    void test_correctPassword();
    void test_wrongPassword();
    void test_differentHashForSamePassword();
    void test_invalidRecord();
    void test_needRehashAfterPolicyUpgrade();
    void test_needRehashWithNormalPolicy();
    void test_emptySalt();
    void test_emptyHash();
    void test_invalidIterations();
    void test_invalidAlgorithmName();
    void test_corruptedRecord();
    void test_unsupportedAlgorithm();
    void test_saltLengthBelowMinimum();
    void test_hashLengthBelowMinimum();
    void test_algorithmVersionExceedsCurrent();
    void test_minimumSaltLength();
    void test_minimumHashLength();
    void test_currentAlgorithmVersion();
    // SessionManager tests
    void test_sessionInitialState();
    void test_sessionStartSession();
    void test_sessionEndSession();
    void test_sessionIsAuthenticated();
    void test_sessionHasPermission_Admin();
    void test_sessionHasPermission_Manager();
    void test_sessionHasPermission_Operator();
    void test_sessionHasPermission_WhenNotAuthenticated();
    void test_sessionSignals();
    void test_sessionChanged();
    void test_sessionStartSessionWithInvalidUser();
    void test_sessionEndSessionWhenNotAuthenticated();
};

void test_security::test_validPolicy()
{
    PasswordHashPolicy policy;
    policy.hashName = "pbkdf2_hmac_sha256";
    policy.algorithmVersion = 1;
    policy.iterations = 10000;
    policy.saltLength = 16;
    policy.hashLength = 32;

    QVERIFY(policy.isValid());
}

void test_security::test_invalidPolicy()
{
    PasswordHashPolicy invalidPolicy1;
    invalidPolicy1.hashName = "";
    invalidPolicy1.algorithmVersion = 0;
    invalidPolicy1.iterations = 0;
    invalidPolicy1.saltLength = 16;
    invalidPolicy1.hashLength = 32;
    QVERIFY(!invalidPolicy1.isValid());

    PasswordHashPolicy invalidPolicy2;
    invalidPolicy2.hashName = "pbkdf2_hmac_sha256";
    invalidPolicy2.algorithmVersion = 1;
    invalidPolicy2.iterations = 0;
    invalidPolicy2.saltLength = 16;
    invalidPolicy2.hashLength = 32;
    QVERIFY(!invalidPolicy2.isValid());

    PasswordHasher hasher;
    PasswordHashRecord record;
    auto result = hasher.hashPassword("testPassword", invalidPolicy2);
    QCOMPARE(result.second, PasswordHashError::InvalidPolicy);
}

void test_security::test_correctPassword()
{
    PasswordHashPolicy policy;
    policy.hashName = "pbkdf2_hmac_sha256";
    policy.algorithmVersion = 1;
    policy.iterations = 10000;
    policy.saltLength = 16;
    policy.hashLength = 32;

    PasswordHasher hasher;
    QString password = "correctPassword123";

    auto hashResult = hasher.hashPassword(password, policy);
    QCOMPARE(hashResult.second, PasswordHashError::None);
    QVERIFY(hashResult.first.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword(password, hashResult.first);
    QCOMPARE(verifyError, PasswordVerifyError::None);
}

void test_security::test_wrongPassword()
{
    PasswordHashPolicy policy;
    policy.hashName = "pbkdf2_hmac_sha256";
    policy.algorithmVersion = 1;
    policy.iterations = 10000;
    policy.saltLength = 16;
    policy.hashLength = 32;

    PasswordHasher hasher;
    QString correctPassword = "correctPassword123";
    QString wrongPassword = "wrongPassword456";

    auto hashResult = hasher.hashPassword(correctPassword, policy);
    QCOMPARE(hashResult.second, PasswordHashError::None);

    PasswordVerifyError verifyError = hasher.verifyPassword(wrongPassword, hashResult.first);
    QCOMPARE(verifyError, PasswordVerifyError::WrongPassword);
}

void test_security::test_differentHashForSamePassword()
{
    PasswordHashPolicy policy;
    policy.hashName = "pbkdf2_hmac_sha256";
    policy.algorithmVersion = 1;
    policy.iterations = 10000;
    policy.saltLength = 16;
    policy.hashLength = 32;

    PasswordHasher hasher;
    QString password = "samePassword";

    auto result1 = hasher.hashPassword(password, policy);
    auto result2 = hasher.hashPassword(password, policy);

    QCOMPARE(result1.second, PasswordHashError::None);
    QCOMPARE(result2.second, PasswordHashError::None);

    QVERIFY(result1.first.salt != result2.first.salt);
    QVERIFY(result1.first.hash != result2.first.hash);
}

void test_security::test_invalidRecord()
{
    PasswordHasher hasher;

    PasswordHashRecord invalidRecord;
    invalidRecord.hashName = "";
    invalidRecord.algorithmVersion = -1;
    invalidRecord.iterations = -1;

    PasswordVerifyError verifyError = hasher.verifyPassword("anyPassword", invalidRecord);
    QCOMPARE(verifyError, PasswordVerifyError::InvalidRecord);

    PasswordRehashResult rehashResult = hasher.needRehash(invalidRecord, PasswordHashPolicy());
    QCOMPARE(rehashResult, PasswordRehashResult::InvalidRecord);
}

void test_security::test_needRehashAfterPolicyUpgrade()
{
    PasswordHashPolicy oldPolicy;
    oldPolicy.hashName = "pbkdf2_hmac_sha256";
    oldPolicy.algorithmVersion = 1;
    oldPolicy.iterations = 10000;
    oldPolicy.saltLength = 16;
    oldPolicy.hashLength = 32;

    PasswordHashPolicy newPolicy;
    newPolicy.hashName = "pbkdf2_hmac_sha256";
    newPolicy.algorithmVersion = 1;
    newPolicy.iterations = 20000;
    newPolicy.saltLength = 32;
    newPolicy.hashLength = 64;

    PasswordHasher hasher;
    QString password = "testPassword";
    auto hashResult = hasher.hashPassword(password, oldPolicy);
    QCOMPARE(hashResult.second, PasswordHashError::None);

    PasswordRehashResult rehashResult = hasher.needRehash(hashResult.first, newPolicy);
    QVERIFY2(rehashResult == PasswordRehashResult::Yes,
        QString("重hash出现错误，实际结果: %1").arg(static_cast<int>(rehashResult)).toUtf8().constData());
}

void test_security::test_needRehashWithNormalPolicy()
{
    PasswordHashPolicy policy;
    policy.hashName = "pbkdf2_hmac_sha256";
    policy.algorithmVersion = 1;
    policy.iterations = 10000;
    policy.saltLength = 16;
    policy.hashLength = 32;

    PasswordHasher hasher;
    QString password = "testPassword";
    auto hashResult = hasher.hashPassword(password, policy);
    QCOMPARE(hashResult.second, PasswordHashError::None);

    PasswordRehashResult rehashResult = hasher.needRehash(hashResult.first, policy);
    QVERIFY(rehashResult == PasswordRehashResult::No);
}

void test_security::test_emptySalt()
{
    PasswordHasher hasher;

    PasswordHashRecord recordWithEmptySalt;
    recordWithEmptySalt.hashName = "pbkdf2_hmac_sha256";
    recordWithEmptySalt.algorithmVersion = 1;
    recordWithEmptySalt.iterations = 10000;
    recordWithEmptySalt.salt = QByteArray();
    recordWithEmptySalt.hash = QByteArray("valid_hash");

    QVERIFY(!recordWithEmptySalt.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword("testPassword", recordWithEmptySalt);
    QCOMPARE(verifyError, PasswordVerifyError::InvalidRecord);
}

void test_security::test_emptyHash()
{
    PasswordHasher hasher;

    PasswordHashRecord recordWithEmptyHash;
    recordWithEmptyHash.hashName = "pbkdf2_hmac_sha256";
    recordWithEmptyHash.algorithmVersion = 1;
    recordWithEmptyHash.iterations = 10000;
    recordWithEmptyHash.salt = QByteArray(16, 'a');
    recordWithEmptyHash.hash = QByteArray();

    QVERIFY(!recordWithEmptyHash.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword("testPassword", recordWithEmptyHash);
    QCOMPARE(verifyError, PasswordVerifyError::InvalidRecord);
}

void test_security::test_invalidIterations()
{
    PasswordHashPolicy policyWithZeroIterations;
    policyWithZeroIterations.hashName = "pbkdf2_hmac_sha256";
    policyWithZeroIterations.algorithmVersion = 1;
    policyWithZeroIterations.iterations = 0;
    policyWithZeroIterations.saltLength = 16;
    policyWithZeroIterations.hashLength = 32;
    QVERIFY(!policyWithZeroIterations.isValid());

    PasswordHashPolicy policyWithNegativeIterations;
    policyWithNegativeIterations.hashName = "pbkdf2_hmac_sha256";
    policyWithNegativeIterations.algorithmVersion = 1;
    policyWithNegativeIterations.iterations = -1;
    policyWithNegativeIterations.saltLength = 16;
    policyWithNegativeIterations.hashLength = 32;
    QVERIFY(!policyWithNegativeIterations.isValid());

    PasswordHasher hasher;
    auto result = hasher.hashPassword("testPassword", policyWithZeroIterations);
    QCOMPARE(result.second, PasswordHashError::InvalidPolicy);

    PasswordHashRecord recordWithInvalidIterations;
    recordWithInvalidIterations.hashName = "pbkdf2_hmac_sha256";
    recordWithInvalidIterations.algorithmVersion = 1;
    recordWithInvalidIterations.iterations = 0;
    recordWithInvalidIterations.salt = QByteArray(16, 'a');
    recordWithInvalidIterations.hash = QByteArray("valid_hash");
    QVERIFY(!recordWithInvalidIterations.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword("testPassword", recordWithInvalidIterations);
    QCOMPARE(verifyError, PasswordVerifyError::InvalidRecord);
}

void test_security::test_invalidAlgorithmName()
{
    PasswordHashPolicy policyWithEmptyAlgorithmName;
    policyWithEmptyAlgorithmName.hashName = "";
    policyWithEmptyAlgorithmName.algorithmVersion = 1;
    policyWithEmptyAlgorithmName.iterations = 10000;
    policyWithEmptyAlgorithmName.saltLength = 16;
    policyWithEmptyAlgorithmName.hashLength = 32;
    QVERIFY(!policyWithEmptyAlgorithmName.isValid());

    PasswordHasher hasher;
    auto result = hasher.hashPassword("testPassword", policyWithEmptyAlgorithmName);
    QCOMPARE(result.second, PasswordHashError::InvalidPolicy);

    PasswordHashRecord recordWithEmptyAlgorithmName;
    recordWithEmptyAlgorithmName.hashName = "";
    recordWithEmptyAlgorithmName.algorithmVersion = 1;
    recordWithEmptyAlgorithmName.iterations = 10000;
    recordWithEmptyAlgorithmName.salt = QByteArray(16, 'a');
    recordWithEmptyAlgorithmName.hash = QByteArray("valid_hash");
    QVERIFY(!recordWithEmptyAlgorithmName.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword("testPassword", recordWithEmptyAlgorithmName);
    QCOMPARE(verifyError, PasswordVerifyError::InvalidRecord);
}

void test_security::test_corruptedRecord()
{
    PasswordHasher hasher;

    PasswordHashRecord corruptedRecord;
    corruptedRecord.hashName = "pbkdf2_hmac_sha256";
    corruptedRecord.algorithmVersion = 0;
    corruptedRecord.iterations = -1;
    corruptedRecord.salt = QByteArray("corrupted");
    corruptedRecord.hash = QByteArray("damaged_hash_data");

    QVERIFY(!corruptedRecord.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword("testPassword", corruptedRecord);
    QCOMPARE(verifyError, PasswordVerifyError::InvalidRecord);

    PasswordRehashResult rehashResult = hasher.needRehash(corruptedRecord, PasswordHashPolicy());
    QCOMPARE(rehashResult, PasswordRehashResult::InvalidRecord);

    PasswordHashRecord partiallyCorruptedRecord;
    partiallyCorruptedRecord.hashName = "pbkdf2_hmac_sha256";
    partiallyCorruptedRecord.algorithmVersion = 1;
    partiallyCorruptedRecord.iterations = 10000;
    partiallyCorruptedRecord.salt = QByteArray();
    partiallyCorruptedRecord.hash = QByteArray("some_hash");

    QVERIFY(!partiallyCorruptedRecord.isValid());

    PasswordVerifyError partialVerifyError = hasher.verifyPassword("testPassword", partiallyCorruptedRecord);
    QCOMPARE(partialVerifyError, PasswordVerifyError::InvalidRecord);
}

void test_security::test_unsupportedAlgorithm()
{
    PasswordHashPolicy policyWithUnsupportedAlgorithm;
    policyWithUnsupportedAlgorithm.hashName = "bcrypt";
    policyWithUnsupportedAlgorithm.algorithmVersion = 1;
    policyWithUnsupportedAlgorithm.iterations = 10000;
    policyWithUnsupportedAlgorithm.saltLength = 16;
    policyWithUnsupportedAlgorithm.hashLength = 32;
    QVERIFY(!policyWithUnsupportedAlgorithm.isValid());

    PasswordHasher hasher;
    auto result = hasher.hashPassword("testPassword", policyWithUnsupportedAlgorithm);
    QCOMPARE(result.second, PasswordHashError::InvalidPolicy);

    PasswordHashRecord recordWithUnsupportedAlgorithm;
    recordWithUnsupportedAlgorithm.hashName = "md5";
    recordWithUnsupportedAlgorithm.algorithmVersion = 1;
    recordWithUnsupportedAlgorithm.iterations = 10000;
    recordWithUnsupportedAlgorithm.salt = QByteArray(16, 'a');
    recordWithUnsupportedAlgorithm.hash = QByteArray(32, 'b');
    QVERIFY(!recordWithUnsupportedAlgorithm.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword("testPassword", recordWithUnsupportedAlgorithm);
    QCOMPARE(verifyError, PasswordVerifyError::InvalidRecord);
}

void test_security::test_saltLengthBelowMinimum()
{
    PasswordHashPolicy policyWithShortSalt;
    policyWithShortSalt.hashName = "pbkdf2_hmac_sha256";
    policyWithShortSalt.algorithmVersion = 1;
    policyWithShortSalt.iterations = 10000;
    policyWithShortSalt.saltLength = 8;
    policyWithShortSalt.hashLength = 32;
    QVERIFY(!policyWithShortSalt.isValid());

    PasswordHasher hasher;
    auto result = hasher.hashPassword("testPassword", policyWithShortSalt);
    QCOMPARE(result.second, PasswordHashError::InvalidPolicy);

    PasswordHashRecord recordWithShortSalt;
    recordWithShortSalt.hashName = "pbkdf2_hmac_sha256";
    recordWithShortSalt.algorithmVersion = 1;
    recordWithShortSalt.iterations = 10000;
    recordWithShortSalt.salt = QByteArray(8, 'a');
    recordWithShortSalt.hash = QByteArray(32, 'b');
    QVERIFY(!recordWithShortSalt.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword("testPassword", recordWithShortSalt);
    QCOMPARE(verifyError, PasswordVerifyError::InvalidRecord);
}

void test_security::test_hashLengthBelowMinimum()
{
    PasswordHashPolicy policyWithShortHash;
    policyWithShortHash.hashName = "pbkdf2_hmac_sha256";
    policyWithShortHash.algorithmVersion = 1;
    policyWithShortHash.iterations = 10000;
    policyWithShortHash.saltLength = 16;
    policyWithShortHash.hashLength = 16;
    QVERIFY(!policyWithShortHash.isValid());

    PasswordHasher hasher;
    auto result = hasher.hashPassword("testPassword", policyWithShortHash);
    QCOMPARE(result.second, PasswordHashError::InvalidPolicy);

    PasswordHashRecord recordWithShortHash;
    recordWithShortHash.hashName = "pbkdf2_hmac_sha256";
    recordWithShortHash.algorithmVersion = 1;
    recordWithShortHash.iterations = 10000;
    recordWithShortHash.salt = QByteArray(16, 'a');
    recordWithShortHash.hash = QByteArray(16, 'b');
    QVERIFY(!recordWithShortHash.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword("testPassword", recordWithShortHash);
    QCOMPARE(verifyError, PasswordVerifyError::InvalidRecord);
}

void test_security::test_algorithmVersionExceedsCurrent()
{
    PasswordHashPolicy policyWithFutureVersion;
    policyWithFutureVersion.hashName = "pbkdf2_hmac_sha256";
    policyWithFutureVersion.algorithmVersion = 2;
    policyWithFutureVersion.iterations = 10000;
    policyWithFutureVersion.saltLength = 16;
    policyWithFutureVersion.hashLength = 32;
    QVERIFY(!policyWithFutureVersion.isValid());

    PasswordHasher hasher;
    auto result = hasher.hashPassword("testPassword", policyWithFutureVersion);
    QCOMPARE(result.second, PasswordHashError::InvalidPolicy);

    PasswordHashRecord recordWithFutureVersion;
    recordWithFutureVersion.hashName = "pbkdf2_hmac_sha256";
    recordWithFutureVersion.algorithmVersion = 3;
    recordWithFutureVersion.iterations = 10000;
    recordWithFutureVersion.salt = QByteArray(16, 'a');
    recordWithFutureVersion.hash = QByteArray(32, 'b');
    QVERIFY(!recordWithFutureVersion.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword("testPassword", recordWithFutureVersion);
    QCOMPARE(verifyError, PasswordVerifyError::InvalidRecord);
}

void test_security::test_minimumSaltLength()
{
    PasswordHashPolicy policyWithMinSalt;
    policyWithMinSalt.hashName = "pbkdf2_hmac_sha256";
    policyWithMinSalt.algorithmVersion = 1;
    policyWithMinSalt.iterations = 10000;
    policyWithMinSalt.saltLength = minSaltLength;
    policyWithMinSalt.hashLength = 32;
    QVERIFY(policyWithMinSalt.isValid());

    PasswordHasher hasher;
    auto result = hasher.hashPassword("testPassword", policyWithMinSalt);
    QCOMPARE(result.second, PasswordHashError::None);
    QCOMPARE(result.first.salt.size(), minSaltLength);
    QVERIFY(result.first.isValid());
}

void test_security::test_minimumHashLength()
{
    PasswordHashPolicy policyWithMinHash;
    policyWithMinHash.hashName = "pbkdf2_hmac_sha256";
    policyWithMinHash.algorithmVersion = 1;
    policyWithMinHash.iterations = 10000;
    policyWithMinHash.saltLength = 16;
    policyWithMinHash.hashLength = minHashLength;
    QVERIFY(policyWithMinHash.isValid());

    PasswordHasher hasher;
    auto result = hasher.hashPassword("testPassword", policyWithMinHash);
    QCOMPARE(result.second, PasswordHashError::None);
    QCOMPARE(result.first.hash.size(), minHashLength);
    QVERIFY(result.first.isValid());
}

void test_security::test_currentAlgorithmVersion()
{
    PasswordHashPolicy policyWithCurrentVersion;
    policyWithCurrentVersion.hashName = "pbkdf2_hmac_sha256";
    policyWithCurrentVersion.algorithmVersion = nowAlgorithmVersion;
    policyWithCurrentVersion.iterations = 10000;
    policyWithCurrentVersion.saltLength = 16;
    policyWithCurrentVersion.hashLength = 32;
    QVERIFY(policyWithCurrentVersion.isValid());

    PasswordHasher hasher;
    auto result = hasher.hashPassword("testPassword", policyWithCurrentVersion);
    QCOMPARE(result.second, PasswordHashError::None);
    QCOMPARE(result.first.algorithmVersion, nowAlgorithmVersion);
    QVERIFY(result.first.isValid());

    PasswordVerifyError verifyError = hasher.verifyPassword("testPassword", result.first);
    QCOMPARE(verifyError, PasswordVerifyError::None);
}

void test_security::test_sessionInitialState()
{
    SessionManager manager;
    QVERIFY(!manager.isAuthenticated());
    auto user = manager.currentUser();
    QVERIFY(!user.has_value());
    QVERIFY(!manager.hasPermission(Permission::ViewDashboard));
}

void test_security::test_sessionStartSession()
{
    SessionManager manager;
    AuthenticatedUser user;
    user.id = 1;
    user.userName = "admin_001";
    user.realName = "FanYu";
    user.role = Role::Admin;

    manager.startSession(user);

    QVERIFY(manager.isAuthenticated());
    auto currentUser = manager.currentUser();
    QVERIFY(currentUser.has_value());
    QCOMPARE(currentUser->id, 1u);
    QCOMPARE(currentUser->userName, QString("admin_001"));
    QCOMPARE(currentUser->realName, QString("FanYu"));
    QCOMPARE(currentUser->role, Role::Admin);
}

void test_security::test_sessionEndSession()
{
    SessionManager manager;
    AuthenticatedUser user;
    user.id = 1;
    user.userName = "admin_001";
    user.realName = "FanYu";
    user.role = Role::Admin;

    manager.startSession(user);
    QVERIFY(manager.isAuthenticated());

    manager.endSession();

    QVERIFY(!manager.isAuthenticated());
    auto currentUser = manager.currentUser();
    QVERIFY(!currentUser.has_value());
}

void test_security::test_sessionIsAuthenticated()
{
    SessionManager manager;
    QVERIFY(!manager.isAuthenticated());

    AuthenticatedUser user;
    user.id = 1;
    user.userName = "test_user";
    user.realName = "Test User";
    user.role = Role::Operator;

    manager.startSession(user);
    QVERIFY(manager.isAuthenticated());

    manager.endSession();
    QVERIFY(!manager.isAuthenticated());
}

void test_security::test_sessionHasPermission_Admin()
{
    SessionManager manager;
    AuthenticatedUser admin;
    admin.id = 1;
    admin.userName = "admin_001";
    admin.realName = "FanYu";
    admin.role = Role::Admin;

    manager.startSession(admin);

    QVERIFY(manager.hasPermission(Permission::ViewDashboard));
    QVERIFY(manager.hasPermission(Permission::ViewProducts));
    QVERIFY(manager.hasPermission(Permission::CreateProducts));
    QVERIFY(manager.hasPermission(Permission::EditProducts));
    QVERIFY(manager.hasPermission(Permission::DisableProducts));
    QVERIFY(manager.hasPermission(Permission::ViewInboundOrders));
    QVERIFY(manager.hasPermission(Permission::CreateInboundOrders));
    QVERIFY(manager.hasPermission(Permission::ConfirmInboundOrders));
    QVERIFY(manager.hasPermission(Permission::ViewOutboundOrders));
    QVERIFY(manager.hasPermission(Permission::CreateOutboundOrders));
    QVERIFY(manager.hasPermission(Permission::ConfirmOutboundOrders));
    QVERIFY(manager.hasPermission(Permission::ViewUsers));
    QVERIFY(manager.hasPermission(Permission::ManageUsers));
    QVERIFY(manager.hasPermission(Permission::ViewAuditLogs));
    QVERIFY(manager.hasPermission(Permission::ExportData));
}

void test_security::test_sessionHasPermission_Manager()
{
    SessionManager manager;
    AuthenticatedUser managerUser;
    managerUser.id = 2;
    managerUser.userName = "manager_001";
    managerUser.realName = "Manager";
    managerUser.role = Role::Manager;

    manager.startSession(managerUser);

    QVERIFY(manager.hasPermission(Permission::ViewDashboard));
    QVERIFY(manager.hasPermission(Permission::ViewProducts));
    QVERIFY(manager.hasPermission(Permission::CreateProducts));
    QVERIFY(manager.hasPermission(Permission::EditProducts));
    QVERIFY(manager.hasPermission(Permission::DisableProducts));
    QVERIFY(manager.hasPermission(Permission::ViewInboundOrders));
    QVERIFY(manager.hasPermission(Permission::ViewOutboundOrders));
    QVERIFY(manager.hasPermission(Permission::ExportData));

    QVERIFY(!manager.hasPermission(Permission::ViewUsers));
    QVERIFY(!manager.hasPermission(Permission::ManageUsers));
}

void test_security::test_sessionHasPermission_Operator()
{
    SessionManager manager;
    AuthenticatedUser operatorUser;
    operatorUser.id = 3;
    operatorUser.userName = "operator_001";
    operatorUser.realName = "Operator";
    operatorUser.role = Role::Operator;

    manager.startSession(operatorUser);

    QVERIFY(manager.hasPermission(Permission::ViewDashboard));
    QVERIFY(manager.hasPermission(Permission::ViewProducts));
    QVERIFY(manager.hasPermission(Permission::ViewInboundOrders));
    QVERIFY(manager.hasPermission(Permission::ViewOutboundOrders));
    QVERIFY(manager.hasPermission(Permission::CreateInboundOrders));
    QVERIFY(manager.hasPermission(Permission::CreateOutboundOrders));

    QVERIFY(!manager.hasPermission(Permission::ConfirmInboundOrders));
    QVERIFY(!manager.hasPermission(Permission::ConfirmOutboundOrders));
    QVERIFY(!manager.hasPermission(Permission::EditProducts));
    QVERIFY(!manager.hasPermission(Permission::DisableProducts));
    QVERIFY(!manager.hasPermission(Permission::ViewUsers));
    QVERIFY(!manager.hasPermission(Permission::ManageUsers));
    QVERIFY(!manager.hasPermission(Permission::ViewAuditLogs));
    QVERIFY(!manager.hasPermission(Permission::ExportData));
}

void test_security::test_sessionHasPermission_WhenNotAuthenticated()
{
    SessionManager manager;
    QVERIFY(!manager.isAuthenticated());
    QVERIFY(!manager.hasPermission(Permission::ViewDashboard));
    QVERIFY(!manager.hasPermission(Permission::ViewProducts));
    QVERIFY(!manager.hasPermission(Permission::CreateProducts));
    QVERIFY(!manager.hasPermission(Permission::ManageUsers));
}

void test_security::test_sessionSignals()
{
    SessionManager manager;
    QSignalSpy spyStarted(&manager, &SessionManager::sessionStarted);
    QSignalSpy spyEnded(&manager, &SessionManager::sessionEnded);
    QSignalSpy spyChanged(&manager, &SessionManager::sessionChanged);

    AuthenticatedUser user;
    user.id = 1;
    user.userName = "admin_001";
    user.realName = "FanYu";
    user.role = Role::Admin;

    manager.startSession(user);
    QCOMPARE(spyStarted.count(), 1);
    QCOMPARE(spyChanged.count(), 1);
    QCOMPARE(spyEnded.count(), 0);

    manager.endSession();
    QCOMPARE(spyStarted.count(), 1);
    QCOMPARE(spyChanged.count(), 2);
    QCOMPARE(spyEnded.count(), 1);
}

void test_security::test_sessionChanged()
{
    SessionManager manager;
    QSignalSpy spyChanged(&manager, &SessionManager::sessionChanged);

    AuthenticatedUser user1;
    user1.id = 1;
    user1.userName = "user1";
    user1.realName = "User One";
    user1.role = Role::Admin;

    AuthenticatedUser user2;
    user2.id = 2;
    user2.userName = "user2";
    user2.realName = "User Two";
    user2.role = Role::Manager;

    manager.startSession(user1);
    QCOMPARE(spyChanged.count(), 1);

    manager.startSession(user2);
    QCOMPARE(spyChanged.count(), 1);

    auto currentUser = manager.currentUser();
    QVERIFY(currentUser.has_value());
    QCOMPARE(currentUser->id, 2u);
    QCOMPARE(currentUser->userName, QString("user2"));
}

void test_security::test_sessionStartSessionWithInvalidUser()
{
    SessionManager manager;
    AuthenticatedUser invalidUser;
    invalidUser.id = 0;
    invalidUser.userName = "";
    invalidUser.realName = "";
    invalidUser.role = Role::Operator;

    manager.startSession(invalidUser);

    QVERIFY(!manager.isAuthenticated());
    auto user = manager.currentUser();
    QVERIFY(!user.has_value());
}

void test_security::test_sessionEndSessionWhenNotAuthenticated()
{
    SessionManager manager;
    QSignalSpy spyEnded(&manager, &SessionManager::sessionEnded);
    QSignalSpy spyChanged(&manager, &SessionManager::sessionChanged);

    manager.endSession();

    QCOMPARE(spyEnded.count(), 0);
    QCOMPARE(spyChanged.count(), 0);
    QVERIFY(!manager.isAuthenticated());
}

QTEST_MAIN(test_security)
#include "test_security.moc"
