// MySQL_test_loginpage.cpp
//
// 真实链路手动验证: MySqlAuthRepository -> AuthService -> LoginPage
//
// 目的: 弥补 FakeAuthRepository 覆盖不到的 SQL/DTO 映射与真实密码校验风险。
//   1. LoginPage 真实登录流程: 输入用户名/密码 -> AuthService::login ->
//      MySqlAuthRepository::findCredentialByUserName 的 SQL/DTO 映射 ->
//      PasswordHasher::verifyPassword 真实密码校验 -> SessionManager 会话建立。
//   2. 登录成功时 LoginPageState 切换: Idle -> Logging -> LoginSucceeded,
//      loginSucceeded 信号携带 AuthenticatedUser,页面自动关闭。
//   3. 登录失败时状态回退: Idle -> Logging -> Idle,显示错误信息。
//   4. 输入校验: 空用户名/密码提示、用户名/密码长度越界提示。
//   5. 故障执行器(错误端口): AuthService 走故障链路时登录必然失败,
//      确认错误处理与状态回退正常。
//   6. 数据库连接探针: 诊断连接/事务是否正常,便于定位问题。
//
// 说明:
//   - 非自动化测试,需手动验证。运行后弹出 LoginPage 窗口。
//   - 在用户名/密码输入框中输入数据库中真实存在的用户凭证,
//     点击"登录"按钮验证真实登录流程。
//   - 顶部工具栏提供快捷按钮:
//     * "🔍 探针(连接诊断)": 提交 SELECT 1 探针,检查数据库连接与事务。
//     * "🔍 故障登录(错误端口)": 用故障执行器构造 AuthService,验证登录失败处理。
//     * "🔍 输入校验测试": 自动填入空/越界输入,验证前端校验逻辑。
//   - 所有诊断信息(连接探针 / 完整错误 / 登录状态)都输出到窗口底部的
//     "诊断日志"面板(GUI)。
//
// 构建提示(由使用者自行在 tests/test_presentation/CMakeLists.txt 添加目标,无需修改源码):
//   qt_add_executable(mysql_test_loginpage MySQL_test_loginpage.cpp)
//   target_link_libraries(mysql_test_loginpage PRIVATE
//       WmsLoginPage WmsAuthRepository WmsAuthServices WmsSecurity
//       WmsDatabase WmsConfigManager
//       Qt6::Core Qt6::Widgets Qt6::Sql)

#include "AuthServices.h"
#include "AuthenticatedUser.h"
#include "DatabaseExecutor.h"
#include "DatabaseTypes.h"
#include "LoginConfig.h"
#include "LoginPage.h"
#include "MySqlAuthRepository.h"
#include "Role.h"
#include "SessionManager.h"

#include <QApplication>
#include <memory>
#include <utility>
#include <QEventLoop>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QObject>
#include <QPushButton>
#include <QSettings>
#include <QTextEdit>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>
#include <QtCore/QDebug>
#include <QtCore/QStringList>

static DatabaseConfig readDatabaseConfig(QString* usedPath = nullptr)
{
    const QStringList candidates = {
        QStringLiteral("config.ini"),
        QStringLiteral("../config.ini"),
        QStringLiteral("../../config.ini"),
        QStringLiteral("../../../config.ini"),
        QStringLiteral("../../../../config.ini"),
        QStringLiteral("../../../../../config.ini"),
    };
    QString path;
    for (const auto& c : candidates) {
        if (QFile::exists(c)) {
            path = c;
            break;
        }
    }
    if (path.isEmpty()) {
        return {};
    }
    if (usedPath)
        *usedPath = path;

    QSettings settings(path, QSettings::IniFormat);
    settings.beginGroup(QStringLiteral("Database"));
    DatabaseConfig config;
    config.qtDriver = settings.value(QStringLiteral("qtDriver")).toString();
    config.odbcDriver = settings.value(QStringLiteral("odbcDriver")).toString();
    config.hostName = settings.value(QStringLiteral("hostName")).toString();
    config.port = settings.value(QStringLiteral("port")).toInt();
    config.userName = settings.value(QStringLiteral("userName")).toString();
    config.password = settings.value(QStringLiteral("password")).toString();
    config.databaseName = settings.value(QStringLiteral("databaseName")).toString();
    config.connectionTimeoutMs = settings.value(QStringLiteral("connectionTimeoutMs")).toInt();
    config.healthCheckIntervalMs = settings.value(QStringLiteral("healthCheckIntervalMs")).toInt();
    config.queueCapacity = settings.value(QStringLiteral("queueCapacity")).toInt();
    config.maxResultRows = settings.value(QStringLiteral("maxResultRows")).toInt();
    config.shutdownDrainTimeoutMs = settings.value(QStringLiteral("shutdownDrainTimeoutMs")).toInt();
    settings.endGroup();
    return config;
}

static QString describeDatabaseResult(const DatabaseResult& r)
{
    return QStringLiteral(
        "status=%1 errCode=%2 message=%3 | native=%4 | dbText=%5 | drvText=%6 | failedStmt=%7")
        .arg(static_cast<int>(r.status))
        .arg(static_cast<int>(r.error.code))
        .arg(r.error.message)
        .arg(r.error.nativeErrorCode)
        .arg(r.error.databaseText)
        .arg(r.error.driverText)
        .arg(r.failedStatementIndex);
}

static QString loginPageStateToString(LoginPageState s)
{
    switch (s) {
    case LoginPageState::Idle:
        return QStringLiteral("Idle");
    case LoginPageState::Logging:
        return QStringLiteral("Logging");
    case LoginPageState::Error:
        return QStringLiteral("Error");
    case LoginPageState::LoginSucceeded:
        return QStringLiteral("LoginSucceeded");
    default:
        return QStringLiteral("Unknown");
    }
}

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("WmsMySqlLoginPageVerify"));

    QString configPath;
    const DatabaseConfig config = readDatabaseConfig(&configPath);
    QString configError;
    if (!config.isValid(configError)) {
        QMessageBox::critical(nullptr,
            QStringLiteral("配置错误"),
            QStringLiteral("无法加载有效的数据库配置。\n路径: %1\n错误: %2")
                .arg(configPath.isEmpty() ? QStringLiteral("(未找到 config.ini)") : configPath,
                    configError));
        return 1;
    }

    struct VerifyState {
        QUuid pendingProbeSingleId;
        QUuid pendingProbeTxnId;
    } state;

    DatabaseExecutor executor(config);
    auto authRepository = std::make_unique<MySqlAuthRepository>(executor);
    SessionManager sessionManager;
    AuthService authService(std::move(authRepository), sessionManager);

    DatabaseConfig brokenConfig = config;
    brokenConfig.port = 3307;
    DatabaseExecutor brokenExecutor(brokenConfig);
    auto brokenAuthRepository = std::make_unique<MySqlAuthRepository>(brokenExecutor);
    SessionManager brokenSessionManager;
    AuthService brokenAuthService(std::move(brokenAuthRepository), brokenSessionManager);

    LoginConfig loginConfig;

    QWidget container;
    container.setObjectName(QStringLiteral("VerifyRoot"));
    container.setWindowTitle(QStringLiteral("LoginPage 真实链路验证 (MySQL)"));
    container.resize(600, 500);

    auto* mainLayout = new QVBoxLayout(&container);
    auto* topRow = new QHBoxLayout();
    auto* infoLabel = new QLabel(
        QStringLiteral(
            "真实链路验证: 在下方 LoginPage 中输入数据库中真实存在的用户名和密码,"
            "点击\"登录\"验证完整登录流程(MySqlAuthRepository SQL/DTO映射 + PasswordHasher密码校验 + SessionManager会话建立)。"
            "也可点击右侧快捷按钮进行探针诊断、故障登录或输入校验测试。"),
        &container);
    infoLabel->setWordWrap(true);
    auto* probeBtn = new QPushButton(QStringLiteral("🔍 探针(连接诊断)"), &container);
    probeBtn->setObjectName(QStringLiteral("VerifyProbeBtn"));
    auto* failLoginBtn = new QPushButton(QStringLiteral("🔍 故障登录(错误端口)"), &container);
    failLoginBtn->setObjectName(QStringLiteral("VerifyFailLoginBtn"));
    auto* validationBtn = new QPushButton(QStringLiteral("🔍 输入校验测试"), &container);
    validationBtn->setObjectName(QStringLiteral("VerifyValidationBtn"));
    topRow->addWidget(infoLabel, 1);
    topRow->addWidget(probeBtn);
    topRow->addWidget(failLoginBtn);
    topRow->addWidget(validationBtn);
    mainLayout->addLayout(topRow);

    auto* loginPage = new LoginPage(&authService, loginConfig, &container);
    loginPage->setObjectName(QStringLiteral("VerifyLoginPage"));
    mainLayout->addWidget(loginPage, 3);

    auto* logPanel = new QTextEdit(&container);
    logPanel->setObjectName(QStringLiteral("VerifyLogPanel"));
    logPanel->setReadOnly(true);
    logPanel->setAcceptRichText(false);
    logPanel->setPlaceholderText(QStringLiteral("诊断日志将显示在此..."));
    mainLayout->addWidget(logPanel, 2);

    auto logMsg = [logPanel](const QString& msg) {
        qDebug().noquote() << msg;
        if (logPanel)
            logPanel->append(msg);
    };

    logMsg(QStringLiteral("已加载数据库配置: %1 (host=%2:%3 db=%4)")
               .arg(configPath, config.hostName)
               .arg(config.port)
               .arg(config.databaseName));
    logMsg(QStringLiteral("LoginConfig: minUserNameLength=%1 maxUserNameLength=%2 minPasswordLength=%3 maxPasswordLength=%4")
               .arg(loginConfig.minUserNameLength)
               .arg(loginConfig.maxUserNameLength)
               .arg(loginConfig.minPasswordLength)
               .arg(loginConfig.maxPasswordLength));

    auto submitProbe = [&executor, &state]() {
        DatabaseTask singleTask;
        singleTask.type = DatabaseTaskType::Single;
        singleTask.requestId = QUuid::createUuid();
        DatabaseStatement s1;
        s1.type = StatementType::Query;
        s1.sql = QStringLiteral("SELECT 1");
        singleTask.statements = { s1 };
        state.pendingProbeSingleId = singleTask.requestId;
        executor.submitTask(singleTask);

        DatabaseTask txnTask;
        txnTask.type = DatabaseTaskType::Transaction;
        txnTask.requestId = QUuid::createUuid();
        DatabaseStatement t1;
        t1.type = StatementType::Query;
        t1.sql = QStringLiteral("SELECT 1");
        DatabaseStatement t2;
        t2.type = StatementType::Query;
        t2.sql = QStringLiteral("SELECT 2");
        txnTask.statements = { t1, t2 };
        state.pendingProbeTxnId = txnTask.requestId;
        executor.submitTask(txnTask);
    };

    QObject::connect(&executor, &DatabaseExecutor::taskFinished, &container,
        [&state, &logMsg](const DatabaseResult& result) {
            if (result.requestId == state.pendingProbeSingleId) {
                state.pendingProbeSingleId = QUuid();
                if (result.isSucceeded())
                    logMsg(QStringLiteral("[探针] 单语句 SELECT 1 => 成功(连接与执行正常)"));
                else
                    logMsg(QStringLiteral("[探针] 单语句 SELECT 1 => 失败\n") + describeDatabaseResult(result));
                return;
            }
            if (result.requestId == state.pendingProbeTxnId) {
                state.pendingProbeTxnId = QUuid();
                if (result.isSucceeded())
                    logMsg(QStringLiteral("[探针] 事务 SELECT 1/2 => 成功(事务正常)"));
                else
                    logMsg(QStringLiteral("[探针] 事务 SELECT 1/2 => 失败(可能 transaction() 不被支持)\n")
                        + describeDatabaseResult(result));
                return;
            }
            if (!result.isSucceeded()) {
                logMsg(QStringLiteral("收到失败的数据库任务结果(requestId=%1):")
                           .arg(result.requestId.toString()));
                logMsg(describeDatabaseResult(result));
            }
        });

    QObject::connect(&executor, &DatabaseExecutor::ready, &container,
        [&submitProbe, &logMsg]() {
            logMsg(QStringLiteral("数据库执行器已就绪,开始探针..."));
            submitProbe();
        });
    QObject::connect(&executor, &DatabaseExecutor::startupFailed, &container,
        [&container, &configPath, &logMsg](const DatabaseError& error) {
            logMsg(QStringLiteral("数据库启动失败: message=%1 native=%2 dbText=%3 drvText=%4")
                       .arg(error.message, error.nativeErrorCode, error.databaseText, error.driverText));
            QMessageBox::critical(&container,
                QStringLiteral("数据库启动失败"),
                QStringLiteral("配置: %1\nmessage: %2\nnative: %3\ndbText: %4\ndrvText: %5")
                    .arg(configPath, error.message, error.nativeErrorCode,
                        error.databaseText, error.driverText));
        });

    {
        QEventLoop brokenWait;
        QTimer::singleShot(5000, &brokenWait, &QEventLoop::quit);
        QObject::connect(&brokenExecutor, &DatabaseExecutor::startupFailed, &brokenWait,
            [&brokenWait, &logMsg](const DatabaseError& error) {
                logMsg(QStringLiteral("[故障执行器] 启动失败(符合预期): message=%1 native=%2")
                           .arg(error.message, error.nativeErrorCode));
                brokenWait.quit();
            });
        QObject::connect(&brokenExecutor, &DatabaseExecutor::ready, &brokenWait,
            [&brokenWait, &logMsg]() {
                logMsg(QStringLiteral("[故障执行器] 警告: 意外就绪(端口 3307 可能被占用),故障登录校验将不生效。"));
                brokenWait.quit();
            });
        brokenWait.exec();
        logMsg(QStringLiteral("[故障执行器] 当前状态=%1").arg(static_cast<int>(brokenExecutor.state())));
    }

    QObject::connect(loginPage, &LoginPage::loginSucceeded, &container,
        [&logMsg, &sessionManager](const AuthenticatedUser& user) {
            logMsg(QStringLiteral("[登录成功] loginSucceeded 信号触发: id=%1 userName=%2 realName=%3 role=%4 isValid=%5")
                       .arg(user.id)
                       .arg(user.userName, user.realName)
                       .arg(roleToString(user.role))
                       .arg(user.isValid()));
            const auto current = sessionManager.currentUser();
            if (current.has_value()) {
                logMsg(QStringLiteral("[会话] SessionManager.currentUser: id=%1 userName=%2 role=%3")
                           .arg(current->id)
                           .arg(current->userName, roleToString(current->role)));
            } else {
                logMsg(QStringLiteral("[会话] 警告: SessionManager.currentUser 为空(登录成功但会话未建立)"));
            }
        });

    auto* loginBtn = loginPage->findChild<QPushButton*>(QStringLiteral("LoginPage_loginBtn"));
    auto* userNameEdit = loginPage->findChild<QLineEdit*>(QStringLiteral("LoginPage_userNameEdit"));
    auto* passwordEdit = loginPage->findChild<QLineEdit*>(QStringLiteral("LoginPage_passwordEdit"));

    QObject::connect(probeBtn, &QPushButton::clicked, &container,
        [&submitProbe, &logMsg]() {
            logMsg(QStringLiteral("手动提交探针..."));
            submitProbe();
        });

    QObject::connect(
        failLoginBtn,
        &QPushButton::clicked,
        &container,
        [&brokenAuthService, &loginConfig, &container, &logMsg]() {
            LoginPage* failPage = new LoginPage(&brokenAuthService, loginConfig, &container);
            failPage->setWindowTitle(QStringLiteral("故障登录校验 | 登录应始终失败"));
            QObject::connect(
                failPage,
                &LoginPage::loginSucceeded,
                failPage,
                [&logMsg](const AuthenticatedUser& user) {
                    logMsg(QStringLiteral("[故障登录] 警告: 意外登录成功! id=%1 userName=%2 (应始终失败)")
                               .arg(user.id)
                               .arg(user.userName));
                });
            logMsg(QStringLiteral("打开 故障登录校验对话框: AuthService 走故障执行器(端口3307),"
                                  "登录应始终失败并显示错误信息。"));
            failPage->show();
        });

    QObject::connect(validationBtn, &QPushButton::clicked, &container,
        [userNameEdit, passwordEdit, loginBtn, &loginConfig, &logMsg]() {
            logMsg(QStringLiteral("=== 输入校验测试 ==="));

            if (!userNameEdit || !passwordEdit) {
                logMsg(QStringLiteral("错误: 找不到输入框控件"));
                return;
            }

            logMsg(QStringLiteral("[校验1] 空用户名+空密码"));
            userNameEdit->setText(QString());
            passwordEdit->setText(QString());
            if (loginBtn)
                emit loginBtn->clicked();

            QTimer::singleShot(500, [userNameEdit, passwordEdit, loginBtn, &loginConfig, &logMsg]() {
                logMsg(QStringLiteral("[校验2] 空用户名+有密码"));
                userNameEdit->setText(QString());
                passwordEdit->setText(QStringLiteral("somepassword"));
                if (loginBtn)
                    emit loginBtn->clicked();

                QTimer::singleShot(500, [userNameEdit, passwordEdit, loginBtn, &loginConfig, &logMsg]() {
                    logMsg(QStringLiteral("[校验3] 有用户名+空密码"));
                    userNameEdit->setText(QStringLiteral("someuser"));
                    passwordEdit->setText(QString());
                    if (loginBtn)
                        emit loginBtn->clicked();

                    QTimer::singleShot(500, [userNameEdit, passwordEdit, loginBtn, &loginConfig, &logMsg]() {
                        const QString shortName(loginConfig.minUserNameLength - 1, 'a');
                        logMsg(QStringLiteral("[校验4] 用户名过短(长度=%1, 最小=%2)")
                                   .arg(shortName.length())
                                   .arg(loginConfig.minUserNameLength));
                        userNameEdit->setText(shortName);
                        passwordEdit->setText(QStringLiteral("validpassword"));
                        if (loginBtn)
                            emit loginBtn->clicked();

                        QTimer::singleShot(500, [userNameEdit, passwordEdit, loginBtn, &loginConfig, &logMsg]() {
                            const QString longName(loginConfig.maxUserNameLength + 1, 'a');
                            logMsg(QStringLiteral("[校验5] 用户名过长(长度=%1, 最大=%2)")
                                       .arg(longName.length())
                                       .arg(loginConfig.maxUserNameLength));
                            userNameEdit->setText(longName);
                            passwordEdit->setText(QStringLiteral("validpassword"));
                            if (loginBtn)
                                emit loginBtn->clicked();

                            QTimer::singleShot(500, [userNameEdit, passwordEdit, loginBtn, &loginConfig, &logMsg]() {
                                const QString shortPwd(loginConfig.minPasswordLength - 1, 'p');
                                logMsg(QStringLiteral("[校验6] 密码过短(长度=%1, 最小=%2)")
                                           .arg(shortPwd.length())
                                           .arg(loginConfig.minPasswordLength));
                                userNameEdit->setText(QStringLiteral("validuser"));
                                passwordEdit->setText(shortPwd);
                                if (loginBtn)
                                    emit loginBtn->clicked();

                                QTimer::singleShot(500, [userNameEdit, passwordEdit, loginBtn, &loginConfig, &logMsg]() {
                                    const QString longPwd(loginConfig.maxPasswordLength + 1, 'p');
                                    logMsg(QStringLiteral("[校验7] 密码过长(长度=%1, 最大=%2)")
                                               .arg(longPwd.length())
                                               .arg(loginConfig.maxPasswordLength));
                                    userNameEdit->setText(QStringLiteral("validuser"));
                                    passwordEdit->setText(longPwd);
                                    if (loginBtn)
                                        emit loginBtn->clicked();

                                    QTimer::singleShot(500, [userNameEdit, passwordEdit, &logMsg]() {
                                        logMsg(QStringLiteral("[校验完成] 所有输入校验测试已执行,请查看弹出的信息框确认校验提示是否正确。"));
                                        userNameEdit->setText(QString());
                                        passwordEdit->setText(QString());
                                        userNameEdit->setFocus();
                                    });
                                });
                            });
                        });
                    });
                });
            });
        });

    logMsg(QStringLiteral(
        "========== LoginPage 真实链路手动验证 (MySQL) =========="));
    logMsg(QStringLiteral("1. 窗口显示后,LoginPage 呈现用户名/密码输入框和登录按钮。"));
    logMsg(QStringLiteral("2. 输入数据库中真实存在的用户名和密码,点击\"登录\"验证完整登录流程。"));
    logMsg(QStringLiteral("3. 登录成功时: 诊断日志打印 [登录成功] 信息(含用户ID/用户名/角色)和 [会话] 信息。"));
    logMsg(QStringLiteral("4. 登录失败时: 页面显示错误提示,诊断日志无 [登录成功] 信息。"));
    logMsg(QStringLiteral("5. 点击 \"🔍 探针(连接诊断)\" 提交数据库连接/事务探针,确认数据库可用。"));
    logMsg(QStringLiteral("6. 点击 \"🔍 故障登录(错误端口)\" 打开故障登录页面,验证登录失败时的错误处理。"));
    logMsg(QStringLiteral("7. 点击 \"🔍 输入校验测试\" 自动填入空/越界输入并点击登录,验证前端校验提示。"));
    logMsg(QStringLiteral("8. 关闭窗口即退出(自动关闭数据库工作线程)。"));
    logMsg(QStringLiteral("=========================================================="));

    container.show();

    const int code = app.exec();

    qInfo().noquote() << QStringLiteral("窗口已关闭,正在清理数据库工作线程...");
    return code;
}
