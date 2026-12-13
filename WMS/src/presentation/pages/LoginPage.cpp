#include "LoginPage.h"
#include "ui_LoginPage.h"
#include <QHBoxLayout>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QValidator>
LoginPage::LoginPage(QWidget *parent) : QDialog(parent) {}
// 初始化
void LoginPage::init(AuthService *authService, const LoginConfig &loginConfig,
                     QString userName) {
  ui = new Ui::LoginPage;
  authService_ = authService;
  loginConfig_ = loginConfig;
  // 设置UI
  ui->setupUi(this);
  setWindowTitle(QStringLiteral("登录"));
  ui->LoginPage_userNameEdit->setPlaceholderText(
      QStringLiteral("请输入用户名/姓名"));
  if (!userName.isEmpty())
    ui->LoginPage_userNameEdit->setText(userName);
  ui->LoginPage_userNameEdit->setMaxLength(loginConfig_.maxUserNameLength);
  ui->LoginPage_passwordEdit->setPlaceholderText(QStringLiteral("请输入密码"));
  ui->LoginPage_passwordEdit->setMaxLength(loginConfig_.maxPasswordLength);
  ui->LoginPage_passwordEdit->setEchoMode(QLineEdit::Password);

  // 信号槽
  connect(ui->LoginPage_loginBtn, &QPushButton::clicked, this,
          &LoginPage::onLoginClicked);

  connect(ui->LoginPage_userNameEdit, &QLineEdit::returnPressed, this,
          &LoginPage::onLoginClicked);

  connect(ui->LoginPage_passwordEdit, &QLineEdit::returnPressed, this,
          &LoginPage::onLoginClicked);

  connect(ui->LoginPage_loginCancelBtn, &QPushButton::clicked, this,
          &LoginPage::onCancelClicked);

  // 连接认证服务的结果信号
  connectAuthServiceSignals();

  // 设置空闲
  setPageState(LoginPageState::Idle);
}
LoginPage::LoginPage(AuthService *authService, const LoginConfig &loginConfig,
                     QWidget *parent, QString userName)
    : QDialog(parent), ui(new Ui::LoginPage), authService_(authService),
      loginConfig_(loginConfig) {
  ui->setupUi(this); // 设置ui

  setWindowTitle(QStringLiteral("登录"));

  ui->LoginPage_userNameEdit->setPlaceholderText(
      QStringLiteral("请输入用户名/姓名"));
  if (!userName.isEmpty())
    ui->LoginPage_userNameEdit->setText(userName);
  ui->LoginPage_userNameEdit->setMaxLength(loginConfig_.maxUserNameLength);

  ui->LoginPage_passwordEdit->setPlaceholderText(QStringLiteral("请输入密码"));
  ui->LoginPage_passwordEdit->setMaxLength(loginConfig_.maxPasswordLength);
  ui->LoginPage_passwordEdit->setEchoMode(QLineEdit::Password);

  connect(ui->LoginPage_loginBtn, &QPushButton::clicked, this,
          &LoginPage::onLoginClicked);

  connect(ui->LoginPage_userNameEdit, &QLineEdit::returnPressed, this,
          &LoginPage::onLoginClicked);

  connect(ui->LoginPage_passwordEdit, &QLineEdit::returnPressed, this,
          &LoginPage::onLoginClicked);

  connect(ui->LoginPage_loginCancelBtn, &QPushButton::clicked, this,
          &LoginPage::onCancelClicked);

  // 连接认证服务的结果信号
  connectAuthServiceSignals();

  setPageState(LoginPageState::Idle);
}
LoginPage::~LoginPage() { delete ui; }
// 连接认证服务的结果信号
void LoginPage::connectAuthServiceSignals() {
  if (!authService_)
    return;
  connect(authService_, &AuthService::loginFinished, this,
          &LoginPage::onLoginFinished, Qt::UniqueConnection);
}
// 登录
void LoginPage::onLoginClicked() {
  if (!authService_ || !ui)
    return;
  const QString userName = ui->LoginPage_userNameEdit->text().trimmed();
  const QString password = ui->LoginPage_passwordEdit->text().trimmed();
  if (userName.isEmpty() || password.isEmpty()) {
    showInformationMessage(QStringLiteral("请输入用户名和密码"));
    setPageState(LoginPageState::Idle);
    emit loginFailed(); // 失败信号
    return;
  }
  if (userName.length() < loginConfig_.minUserNameLength ||
      userName.length() > loginConfig_.maxUserNameLength) {
    showInformationMessage(QStringLiteral("用户名长度必须在%1到%2之间")
                               .arg(loginConfig_.minUserNameLength)
                               .arg(loginConfig_.maxUserNameLength));
    setPageState(LoginPageState::Idle);
    emit loginFailed();
    return;
  }
  if (password.length() < loginConfig_.minPasswordLength ||
      password.length() > loginConfig_.maxPasswordLength) {
    showInformationMessage(QStringLiteral("密码长度必须在%1到%2之间")
                               .arg(loginConfig_.minPasswordLength)
                               .arg(loginConfig_.maxPasswordLength));
    setPageState(LoginPageState::Idle);
    emit loginFailed();
    return;
  }
  setPageState(LoginPageState::Logging);
  // 发起登录请求,结果由loginFinished信号返回
  loginOpRequestId_ = QUuid::createUuid(); // 当前请求的操作ID
  authService_->login(userName, password, loginOpRequestId_);
}
// 登录结果
void LoginPage::onLoginFinished(QUuid opRequestId, const LoginResult &result) {
  // 检查是否是当前的登录请求
  if (opRequestId != loginOpRequestId_)
    return;
  if (!result.success) {
    showInformationMessage(result.error.has_value()
                               ? result.error->errorMessage
                               : QStringLiteral("登录失败,未知错误"));
    setPageState(LoginPageState::Idle);
    emit loginFailed();
    return;
  }
  if (result.error.has_value()) {
    showInformationMessage(result.error->errorMessage);
    setPageState(LoginPageState::Idle);
    emit loginFailed();
    return;
  }
  if (!result.user.has_value()) {
    showInformationMessage(QStringLiteral("登录失败,用户不存在"));
    setPageState(LoginPageState::Idle);
    emit loginFailed();
    return;
  }
  const auto &user = result.user.value();
  if (!user.isValid()) {
    showInformationMessage(QStringLiteral("登录失败,用户无效"));
    setPageState(LoginPageState::Idle);
    emit loginFailed();
    return;
  }
  if (!authService_->currentUser().has_value()) {
    showErrorMessage(QStringLiteral("登录失败,未获取用户信息"));
    setPageState(LoginPageState::Idle);
    emit loginFailed();
    return;
  }

  showInformationMessage(QStringLiteral("登录成功"));

  emit loginSucceeded(authService_->currentUser().value());

  setPageState(LoginPageState::LoginSucceeded);
  accept(); // 关闭对话框，返回 Accepted
}
void LoginPage::onCancelClicked() {
  emit loginCanceled();
  reject(); // 关闭对话框，返回 Rejected
}
// 显示信息
void LoginPage::showInformationMessage(const QString &message) {
  if (!message.isEmpty())
    QMessageBox::information(this, QStringLiteral("LoginPage: 信息"), message);
}
// 显示错误信息
void LoginPage::showErrorMessage(const QString &message) {
  if (!message.isEmpty()) {
    log_.warning(QStringLiteral("错误提示: %1").arg(message));
    QMessageBox::warning(this, QStringLiteral("LoginPage: 错误"), message);
  }
}
// 设置页面状态
void LoginPage::setPageState(LoginPageState state) {
  state_ = state;
  bool canLogin =
      state == LoginPageState::Idle || state == LoginPageState::Logging;
  ui->LoginPage_loginBtn->setEnabled(canLogin);
  ui->LoginPage_userNameEdit->setEnabled(canLogin);
  ui->LoginPage_passwordEdit->setEnabled(canLogin);
}
// 登录成功,清除密码,保留用户名
void LoginPage::onLoginSuccess() {
  ui->LoginPage_passwordEdit->clear();
  this->hide(); // 隐藏
}
// 重新登录
void LoginPage::onReLogin() {
  setPageState(LoginPageState::Idle);
  this->show();
}
// 登录失败,清空密码输入
void LoginPage::onLoginFailed() { ui->LoginPage_passwordEdit->clear(); }
