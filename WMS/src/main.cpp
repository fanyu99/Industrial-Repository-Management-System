#include "ConfigManager.h"
#include "DatabaseExecutor.h"
#include "Logger.h"
#include "Mainwindow.h"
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
  registerTypes();
  Logger &logger = Logger::instance();
  QApplication app(argc, argv);
  // ConfigPath
  QStringList candidates = {
      QStringLiteral("./config.ini"),                     // cwd
      QStringLiteral("../config.ini"),                    // cwd 上级
      QApplication::applicationDirPath() + "/config.ini", // 与可执行文件同目录
      QApplication::applicationDirPath() + "/../config.ini", // 可执行文件上级
      QApplication::applicationDirPath() +
          "/../../config.ini", // 可执行文件上两级
      QApplication::applicationDirPath() +
          "/../../../config.ini", // 可执行文件上三级
      QApplication::applicationDirPath() +
          "/../../../../config.ini", // 可执行文件上四级

      QApplication::applicationDirPath() +
          "/../../../../../config.ini", // 可执行文件上五级
  };
  QString configPath;
  for (const auto &path : candidates) {
    if (QFile::exists(path))
      configPath = path;
  }
  if (configPath.isEmpty()) {
    logger.error(QStringLiteral("main"),
                 QStringLiteral("未找到配置文件 config.ini"));
  }
  // Config
  ConfigManager configManager(configPath);
  DatabaseConfig databaseConfig = configManager.loadDatabaseConfig();
  LoginConfig loginConfig = configManager.loadLoginConfig();

  // DatabaseExecutor
  DatabaseExecutor databaseExecutor(databaseConfig);

  // SessionManager / ServiceManager
  SessionManager sessionManager;
  ServiceManager serviceManager(sessionManager, databaseExecutor);

  // Mainwindow
  std::unique_ptr<Mainwindow> window;

  // 数据库连接成功,启动窗口
  QObject::connect(&databaseExecutor, &DatabaseExecutor::ready, [&] {
    window = std::make_unique<Mainwindow>(serviceManager, loginConfig);
    // 主窗口构造函数内处理登录对话框，登录成功后才显示自己
  });

  // 失败返回
  QObject::connect(&databaseExecutor, &DatabaseExecutor::startupFailed,
                   [&](const DatabaseError &error) {
                     logger.error(QStringLiteral("main"),
                                  QStringLiteral("数据库启动失败: %1 %2")
                                      .arg(error.message, error.databaseText));
                     QApplication::quit();
                   });

  return app.exec();
}
