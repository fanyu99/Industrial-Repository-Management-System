#include "ConfigManager.h"
#include "Logger.h"
#include "Mainwindow.h"
#include "Router.h"
#include "ServiceManager.h"
#include "SessionManager.h"
#include <QApplication>
#include <QFile>
#include <memory>
// 跨线程需要注册动态类型
namespace {
void registerTypes() {
  qRegisterMetaType<StatementType>();
  qRegisterMetaType<DatabaseTaskType>();
  qRegisterMetaType<DatabaseErrorCode>();
  qRegisterMetaType<DatabaseExecutorState>();
  qRegisterMetaType<DatabaseConfig>();
  qRegisterMetaType<DatabaseStatement>();
  qRegisterMetaType<DatabaseTask>();
  qRegisterMetaType<DatabaseError>();
  qRegisterMetaType<StatementResult>();
  qRegisterMetaType<DatabaseResult>();
}
} // namespace
int main(int argc, char *argv[]) {
  // 注册动态类型
  registerTypes();
  Logger &logger = Logger::instance();
  QApplication app(argc, argv);
  // 加载配置，并连接数据库
  // Config
  ConfigManager configManager;
  DatabaseConfig databaseConfig = configManager.loadDatabaseConfig();
  LoginConfig loginConfig = configManager.loadLoginConfig();

  // Router(中间层:管理数据库执行结果路由与executor生命周期)
  Router router(databaseConfig);

  // SessionManager / ServiceManager
  SessionManager sessionManager;
  ServiceManager serviceManager(sessionManager, router);

  // Mainwindow
  std::unique_ptr<Mainwindow> window;

  // 数据库连接成功,启动窗口
  QObject::connect(&router, &Router::ready, [&] {
    window = std::make_unique<Mainwindow>(serviceManager, loginConfig);
    // 主窗口构造函数内处理登录对话框，登录成功后才显示自己
  });

  // 失败返回
  QObject::connect(&router, &Router::startupFailed,
                   [&](const DatabaseError &error) {
                     logger.error(QStringLiteral("main"),
                                  QStringLiteral("数据库启动失败: %1 %2")
                                      .arg(error.message, error.databaseText));
                     QApplication::quit();
                   });

  return app.exec();
}
