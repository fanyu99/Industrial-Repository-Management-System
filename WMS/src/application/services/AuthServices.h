#pragma once
#include "AppError.h"
#include "IService.h"
#include "AuthCredentialRecord.h"
#include "IAuthRepository.h"
#include "Logger.h"
#include "SessionManager.h"
#include <QHash>
#include <QObject>
#include <QUuid>
#include <memory>
#include <optional>
// 认证服务 AuthServices
// 作为业务协调者,协调PasswordHasher校验密码,SessionManager管理会话,IAuthRepository(MySqlAuthRepository)拿取认证数据
// 负责: 登录/登出/权限边界等
class AuthService : public QObject, public IService {
    Q_OBJECT
public:
    explicit AuthService(
        IAuthRepository* repository,
        SessionManager& sessionManager,
        QObject* parent = nullptr);
    ~AuthService() = default;
    void login(const QString& userName,
        const QString& password,
        QUuid opRequestId); // 登录
    void logout(); // 登出
    [[nodiscard]] bool isAuthenticated() const override; // 是否认证
    [[nodiscard]] std::optional<AuthenticatedUser> currentUser() const override; // 当前的用户
    [[nodiscard]] bool hasPermission(Permission permission) const noexcept override; // 是否有权限
    [[nodiscard]] std::optional<AppError> authorize(Permission permission) const override; // 进行权限认证
    void clearCurrentUser() override; // 清除当前用户
    static AppError mapPasswordHashError(PasswordHashError error); // 映射密码哈希错误
    static AppError mapPasswordVerifyError(PasswordVerifyError error); // 映射密码校验错误

signals:
    // 登录结果
    void loginFinished(QUuid opRequestId, const LoginResult& result);

private slots:
    // 仓库凭证查询结果,校验密码并开启会话后发出loginFinished
    void onCredentialFound(QUuid opRequestId, const FindCredentialResult& result);

private:
    [[nodiscard]] std::optional<AppError> validateLoginRequest(const LoginRequest& loginRequest) const; // 校验登录请求
    [[nodiscard]] AuthenticatedUser buildAuthenticatedUser(const AuthCredentialRecord& record) const; // 创建认证用户
    std::unique_ptr<IAuthRepository> repository_; // 认证仓库
    SessionManager& sessionManager_;
    QHash<QUuid, QString> pendingLoginPasswords_; // 等待凭证查询的登录请求(操作ID→密码)
    LogContext log_ { Logger::instance(), QStringLiteral("AuthService") }; // 日志上下文
};
