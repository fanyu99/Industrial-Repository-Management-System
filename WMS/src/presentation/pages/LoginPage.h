#pragma once

#include <QLineEdit>
#include <QPushButton>
#include <QString>
#include <QDialog>
#include <QUuid>
#include "AuthServices.h"
#include "AuthenticatedUser.h"
#include "LoginConfig.h"
#include "Logger.h"
namespace Ui{
    class LoginPage;
}
enum class LoginPageState {
    Idle,
    Logging,
    Error,
    LoginSucceeded,
};
class LoginPage : public QDialog
{
    Q_OBJECT
public:
    LoginPage(QWidget* parent = nullptr);
    void init(AuthService* authService,
              const LoginConfig& loginConfig,
              QString userName = QString()); // 初始化
    LoginPage(AuthService* authService,
              const LoginConfig& loginConfig,
              QWidget* parent = nullptr,
              QString userName = QString());
    ~LoginPage();

    // 显示信息
    void showInformationMessage(const QString& message);
    // 显示错误信息
    void showErrorMessage(const QString& message);
    // 设置页面状态
    void setPageState(LoginPageState state);
    
    signals:
        void loginCanceled();                               // 登录取消
        void loginSucceeded(const AuthenticatedUser& user); // 登录成功信号
        void loginFailed();                                 // 登录失败,重置密码
    public slots:
        // 登录
        void onLoginClicked();
        void onCancelClicked();
        void onLoginSuccess(); // 登录成功,清除输入框
        void onReLogin();      // 重新登录
        void onLoginFailed();  // 登录失败,清除用户密码

    private slots:
        void onLoginFinished(QUuid opRequestId, const LoginResult& result); // 登录结果

    private:
        Ui::LoginPage* ui{nullptr};                  // 登陆页面UI
        void connectAuthServiceSignals();            // 连接认证服务的结果信号
        QUuid loginOpRequestId_;                     // 登录请求的最新操作请求ID
        AuthService* authService_{nullptr};          // 校验服务,查找用户信息
        LoginPageState state_{LoginPageState::Idle}; // 当前页面状态
        LoginConfig loginConfig_;                    // 登录配置
        LogContext log_ { Logger::instance(), QStringLiteral("LoginPage") }; // 日志上下文
};
