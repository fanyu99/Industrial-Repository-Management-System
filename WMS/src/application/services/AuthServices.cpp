#include "AuthServices.h"
#include "IAuthRepository.h"
#include "PasswordHasher.h"
#include <utility>

AuthService::AuthService(
    IAuthRepository* repository,
    SessionManager& sessionManager,
    QObject* parent)
    : QObject(parent)
    , repository_ { repository }
    , sessionManager_ { sessionManager }
{
    // 仓库凭证查询结果用于继续登录流程
    connect(repository_.get(), &IAuthRepository::credentialFound, this, &AuthService::onCredentialFound);
}
// 是否认证
bool AuthService::isAuthenticated() const
{
    return sessionManager_.isAuthenticated();
}
// 是否有指定权限
bool AuthService::hasPermission(Permission permission) const noexcept
{
    return sessionManager_.hasPermission(permission);
}
// 当前用户
std::optional<AuthenticatedUser> AuthService::currentUser() const
{
    return sessionManager_.currentUser();
}
// 进行权限认证
std::optional<AppError> AuthService::authorize(Permission permission) const
{
    if (!isAuthenticated()) {
        log_.warning(QStringLiteral("权限校验失败: 用户未登录"));
        return AppError {
            AppErrorCategory::Auth,
            AppErrorCode::NotAuthenticated,
            QStringLiteral("用户未登录")
        };
    }
    if (!hasPermission(permission)) {
        log_.warning(QStringLiteral("权限校验失败: 权限不足"));
        return AppError::permissionDenied();
    }
    return std::nullopt;
}
// 校验登录请求
std::optional<AppError> AuthService::validateLoginRequest(const LoginRequest& loginRequest) const
{
    if (loginRequest.userName.isEmpty() || loginRequest.password.isEmpty()) {
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::InvalidInput,
            QStringLiteral("用户名或密码不能为空")
        };
    }
    return std::nullopt;
}
// 记录转为认证用户
AuthenticatedUser AuthService::buildAuthenticatedUser(const AuthCredentialRecord& record) const
{
    if (record.active)
        return AuthenticatedUser {
            record.userId,
            record.userName,
            record.realName,
            record.role
        };
    return {};
}
// 登录
void AuthService::login(const QString& userName, const QString& password, QUuid opRequestId)
{
    LoginRequest request { userName, password };
    // 如果未通过登录请求验证
    if (auto error = validateLoginRequest(request);
        error.has_value()) {
        emit loginFinished(opRequestId, LoginResult {
            false,
            std::nullopt,
            error.value() });
        return;
    }
    // 使用repository接口findCredentialByUserName()获取认证凭证记录
    pendingLoginPasswords_.insert(opRequestId, password);
    repository_->findCredentialByUserName(userName, opRequestId);
}
// 仓库凭证查询结果,校验密码并开启会话后发出loginFinished
void AuthService::onCredentialFound(QUuid opRequestId, const FindCredentialResult& repoResult)
{
    // 取出登录密码,没有匹配的挂起登录请求则忽略
    const auto it = pendingLoginPasswords_.find(opRequestId);
    if (it == pendingLoginPasswords_.end())
        return;
    const QString password = it.value();
    pendingLoginPasswords_.erase(it);
    // 如果查询失败
    if (repoResult.error.has_value()) {
        log_.error(QStringLiteral("login 失败: 查询认证凭证异常: %1")
                       .arg(repoResult.error.value().errorMessage));
        emit loginFinished(opRequestId, LoginResult {
            false,
            std::nullopt,
            repoResult.error.value() });
        return;
    }
    // 如果未找到认证凭证记录
    if (!repoResult.credential.has_value()) {
        log_.warning(QStringLiteral("login 失败: 用户名或密码错误"));
        emit loginFinished(opRequestId, LoginResult {
            false,
            std::nullopt,
            AppError::invalidCredentials() });
        return;
    }
    const auto& record = repoResult.credential.value();
    // 如果未激活
    if (!record.active) {
        log_.warning(QStringLiteral("login 失败: 用户已被禁用 userName=%1")
                         .arg(record.userName));
        emit loginFinished(opRequestId, LoginResult {
            false,
            std::nullopt,
            AppError::userDisabled() });
        return;
    }
    PasswordHasher hasher;
    auto passwordValid = hasher.verifyPassword(password, record.passwordHashRecord);
    if (passwordValid != PasswordVerifyError::None) {
        log_.warning(QStringLiteral("login 失败: 密码校验未通过 userName=%1, error=%2")
                         .arg(record.userName)
                         .arg(static_cast<int>(passwordValid)));
        emit loginFinished(opRequestId, LoginResult {
            false,
            std::nullopt,
            AppError::invalidCredentials() });
        return;
    }
    // 密码正确开启会话,发送登录成功结果
    auto user = buildAuthenticatedUser(record);
    sessionManager_.startSession(user);
    emit loginFinished(opRequestId, LoginResult {
        true,
        std::make_optional(user),
        std::nullopt });
}
// 登出
void AuthService::clearCurrentUser()
{
    sessionManager_.clearCurrentUser();
}

void AuthService::logout()
{
    sessionManager_.endSession();
}
// 将密码哈希错误映射为应用错误
static AppError mapPasswordHashError(PasswordHashError error) // 映射密码哈希错误
{
    switch (error) {
    case PasswordHashError::None:
        return AppError::none();
    case PasswordHashError::InvalidPolicy:
        return AppError {
            AppErrorCategory::System,
            AppErrorCode::UnknownError,
            QStringLiteral("密码哈希策略无效")
        };
    case PasswordHashError::InvalidPassword:
        return AppError::invalidCredentials();
    case PasswordHashError::HashGenerateError:
        return AppError {
            AppErrorCategory::System,
            AppErrorCode::UnknownError,
            QStringLiteral("密码哈希hash生成错误")
        };
    default:
        return AppError {
            AppErrorCategory::System,
            AppErrorCode::UnknownError,
            QStringLiteral("未知错误")
        };
    }
}
// 将密码校验错误映射为应用错误
static AppError mapPasswordVerifyError(PasswordVerifyError error) // 映射密码校验错误
{
    switch (error) {
    case PasswordVerifyError::None:
        return AppError::none();
    case PasswordVerifyError::WrongPassword:
        return AppError::invalidCredentials();
    case PasswordVerifyError::InvalidRecord:
        return AppError {
            AppErrorCategory::Validation,
            AppErrorCode::UnknownError,
            QStringLiteral("密码记录无效")
        };
    case PasswordVerifyError::HashGenerateError:
        return AppError {
            AppErrorCategory::System,
            AppErrorCode::UnknownError,
            QStringLiteral("密码校验hash生成错误")
        };
    default:
        return AppError {
            AppErrorCategory::System,
            AppErrorCode::UnknownError,
            QStringLiteral("未知错误")
        };
    }
}
