#include "AuthServices.h"
#include "IAuthRepository.h"
#include "PasswordHasher.h"
#include "SessionManager.h"
#include <QCoreApplication>
#include <QTimer>
#include <QtTest/QTest>
#include <optional>
#include <memory>
#include <utility>

namespace {
AuthCredentialRecord makeCredential(const QString& userName, bool active = true)
{
    PasswordHasher hasher;
    PasswordHashPolicy policy {
        QStringLiteral("pbkdf2_hmac_sha256"),
        1,
        10000,
        16,
        32
    };

    const auto [hashRecord, hashError] = hasher.hashPassword(QStringLiteral("secret123"), policy);
    if (hashError != PasswordHashError::None) {
        return {};
    }

    AuthCredentialRecord credential;
    credential.userId = 1;
    credential.userName = userName;
    credential.realName = userName;
    credential.role = Role::Operator;
    credential.active = active;
    credential.passwordHashRecord = hashRecord;
    return credential;
}
} // namespace

class FakeAuthRepositoryForTest : public IAuthRepository {
public:
    explicit FakeAuthRepositoryForTest(std::optional<AuthCredentialRecord> credential = std::nullopt, bool asyncResult = false)
        : credential_(std::move(credential))
        , asyncResult_(asyncResult)
    {
    }

    void findCredentialByUserName(const QString& userName,
        QObject* owner,
        FindCredentialCallback callback = nullptr) override
    {
        if (!callback) {
            return;
        }

        FindCredentialResult result;
        if (!credential_.has_value()) {
            result.error = AppError::invalidCredentials();
        } else if (userName != credential_->userName) {
            result.error = AppError::invalidCredentials();
        } else {
            result.credential = credential_;
        }

        deliverResult(owner, std::move(callback), result);
    }

    void findCredentialByUserId(quint32 userId,
        QObject* owner,
        FindCredentialCallback callback = nullptr) override
    {
        if (!callback) {
            return;
        }

        FindCredentialResult result;
        if (!credential_.has_value()) {
            result.error = AppError::invalidCredentials();
        } else if (userId != credential_->userId) {
            result.error = AppError::invalidCredentials();
        } else {
            result.credential = credential_;
        }

        deliverResult(owner, std::move(callback), result);
    }

private:
    void deliverResult(QObject* owner, FindCredentialCallback callback, const FindCredentialResult& result)
    {
        if (asyncResult_) {
            QTimer::singleShot(0, owner, [callback = std::move(callback), result]() mutable {
                if (callback) {
                    callback(result);
                }
            });
        } else if (callback) {
            callback(result);
        }
    }

    std::optional<AuthCredentialRecord> credential_;
    bool asyncResult_ { false };
};

class TestAuthService : public QObject {
    Q_OBJECT

private slots:
    void successfulLoginStartsSessionAndReturnsUser();
    void loginReturnsInvalidCredentialsWhenUserDoesNotExist();
    void loginReturnsUserDisabledWhenUserIsDisabled();
    void loginReturnsInvalidCredentialsWhenPasswordIsWrong();
    void loginDoesNotInvokeCallbackOrStartSessionWhenOwnerIsDestroyed();
};

void TestAuthService::successfulLoginStartsSessionAndReturnsUser()
{
    auto repository = std::make_unique<FakeAuthRepositoryForTest>(makeCredential(QStringLiteral("alice")));
    SessionManager sessionManager;
    AuthService service(std::move(repository), sessionManager);

    std::optional<LoginResult> result;
    service.login(QStringLiteral("alice"), QStringLiteral("secret123"), &service, [&result](const LoginResult& loginResult) {
        result = loginResult;
    });

    QVERIFY(result.has_value());
    QVERIFY(result->success);
    QVERIFY(result->user.has_value());
    QCOMPARE(result->user->userName, QStringLiteral("alice"));
    QVERIFY(sessionManager.isAuthenticated());
    QVERIFY(sessionManager.currentUser().has_value());
}

void TestAuthService::loginReturnsInvalidCredentialsWhenUserDoesNotExist()
{
    auto repository = std::make_unique<FakeAuthRepositoryForTest>(std::nullopt);
    SessionManager sessionManager;
    AuthService service(std::move(repository), sessionManager);

    std::optional<LoginResult> result;
    service.login(QStringLiteral("ghost"), QStringLiteral("secret123"), &service, [&result](const LoginResult& loginResult) {
        result = loginResult;
    });

    QVERIFY(result.has_value());
    QVERIFY(!result->success);
    QVERIFY(result->error.has_value());
    QCOMPARE(result->error->code, AppErrorCode::InvalidCredentials);
    QVERIFY(!sessionManager.isAuthenticated());
}

void TestAuthService::loginReturnsUserDisabledWhenUserIsDisabled()
{
    auto repository = std::make_unique<FakeAuthRepositoryForTest>(makeCredential(QStringLiteral("alice"), false));
    SessionManager sessionManager;
    AuthService service(std::move(repository), sessionManager);

    std::optional<LoginResult> result;
    service.login(QStringLiteral("alice"), QStringLiteral("secret123"), &service, [&result](const LoginResult& loginResult) {
        result = loginResult;
    });

    QVERIFY(result.has_value());
    QVERIFY(!result->success);
    QVERIFY(result->error.has_value());
    QCOMPARE(result->error->code, AppErrorCode::UserDisabled);
    QVERIFY(!sessionManager.isAuthenticated());
}

void TestAuthService::loginReturnsInvalidCredentialsWhenPasswordIsWrong()
{
    auto repository = std::make_unique<FakeAuthRepositoryForTest>(makeCredential(QStringLiteral("alice")));
    SessionManager sessionManager;
    AuthService service(std::move(repository), sessionManager);

    std::optional<LoginResult> result;
    service.login(QStringLiteral("alice"), QStringLiteral("wrong-password"), &service, [&result](const LoginResult& loginResult) {
        result = loginResult;
    });

    QVERIFY(result.has_value());
    QVERIFY(!result->success);
    QVERIFY(result->error.has_value());
    QCOMPARE(result->error->code, AppErrorCode::InvalidCredentials);
    QVERIFY(!sessionManager.isAuthenticated());
}

void TestAuthService::loginDoesNotInvokeCallbackOrStartSessionWhenOwnerIsDestroyed()
{
    auto repository = std::make_unique<FakeAuthRepositoryForTest>(std::make_optional(makeCredential(QStringLiteral("alice"))), true);
    SessionManager sessionManager;
    AuthService service(std::move(repository), sessionManager);

    auto* owner = new QObject;
    std::optional<LoginResult> result;
    service.login(QStringLiteral("alice"), QStringLiteral("secret123"), owner, [&result](const LoginResult& loginResult) {
        result = loginResult;
    });

    delete owner;
    QCoreApplication::processEvents();

    QVERIFY(!result.has_value());
    QVERIFY(!sessionManager.isAuthenticated());
}

QTEST_MAIN(TestAuthService)
#include "test_auth.moc"