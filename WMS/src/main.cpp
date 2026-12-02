#include "AuditLogService.h"
#include "AuthServices.h"
#include "ConfigManager.h"
#include "DatabaseExecutor.h"
#include "Mainwindow.h"
#include "MasterDataService.h"
#include "MySqlAuditLogRepository.h"
#include "MySqlAuthRepository.h"
#include "MySqlInboundRepository.h"
#include "MySqlInventoryRepository.h"
#include "MySqlMasterDataRepository.h"
#include "MySqlOutboundRepository.h"
#include "MySqlProductRepository.h"
#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QPointer>
int main(int argc, char *argv[]) {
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
  // Config
  ConfigManager configManager(configPath);
  DatabaseConfig databaseConfig = configManager.loadDatabaseConfig();
  LoginConfig loginConfig = configManager.loadLoginConfig();

  // DatabaseExecutor
  DatabaseExecutor databaseExecutor(databaseConfig);

  // Repository / SessionManager / Service
  MySqlInboundRepository inboundRepository(databaseExecutor);
  MySqlOutboundRepository outboundRepository(databaseExecutor);
  MySqlProductRepository productRepository(databaseExecutor);
  MySqlAuthRepository authRepository(databaseExecutor);
  MySqlMasterDataRepository masterdataRepository(databaseExecutor);
  MySqlInventoryRepository inventoryRepository(databaseExecutor);
  MySqlAuditLogRepository auditLogRepository(databaseExecutor);

  // SessionManager
  SessionManager sessionManager;

  // Service
  MasterDataService masterdataService(masterdataRepository, sessionManager);
  AuthService authService(authRepository, sessionManager);
  ProductService productService(productRepository, sessionManager);
  InboundService inboundService(inboundRepository, sessionManager);
  OutboundService outboundService(outboundRepository, sessionManager);
  InventoryService inventoryService(inventoryRepository, sessionManager);
  AuditLogService auditLogService(auditLogRepository, sessionManager);

  // Mainwindow
  QPointer<Mainwindow> window;

  // 数据库连接成功,启动窗口
  QObject::connect(&databaseExecutor, &DatabaseExecutor::ready, [&] {
    window = new Mainwindow(&masterdataService, &authService, &productService,
                            &inboundService, &outboundService,
                            &inventoryService, &auditLogService, loginConfig);
    window->setAttribute(Qt::WA_DeleteOnClose);
    // 主窗口构造函数内处理登录对话框，登录成功后才显示自己
  });

  // 失败返回
  QObject::connect(&databaseExecutor, &DatabaseExecutor::startupFailed,
                   [&](const DatabaseError &error) {
                     qCritical() << "数据库启动失败:" << error.message;
                     QApplication::quit();
                   });

  return app.exec();
}
