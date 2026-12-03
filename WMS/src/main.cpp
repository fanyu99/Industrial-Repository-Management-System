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
#include <memory>
#include <utility>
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
  auto inboundRepository = std::make_unique<MySqlInboundRepository>(databaseExecutor);
  auto outboundRepository = std::make_unique<MySqlOutboundRepository>(databaseExecutor);
  auto productRepository = std::make_unique<MySqlProductRepository>(databaseExecutor);
  auto authRepository = std::make_unique<MySqlAuthRepository>(databaseExecutor);
  auto masterdataRepository = std::make_unique<MySqlMasterDataRepository>(databaseExecutor);
  auto inventoryRepository = std::make_unique<MySqlInventoryRepository>(databaseExecutor);
  auto auditLogRepository = std::make_unique<MySqlAuditLogRepository>(databaseExecutor);

  // SessionManager
  SessionManager sessionManager;

  // Service
  MasterDataService masterdataService(std::move(masterdataRepository), sessionManager);
  AuthService authService(std::move(authRepository), sessionManager);
  ProductService productService(std::move(productRepository), sessionManager);
  InboundService inboundService(std::move(inboundRepository), sessionManager);
  OutboundService outboundService(std::move(outboundRepository), sessionManager);
  InventoryService inventoryService(std::move(inventoryRepository), sessionManager);
  AuditLogService auditLogService(std::move(auditLogRepository), sessionManager);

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
