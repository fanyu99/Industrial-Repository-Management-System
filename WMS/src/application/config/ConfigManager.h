// 配置管理器 ConfigManager
#pragma once
#include "DatabaseConfigLoader.h"
#include "Logger.h"
#include "LoginConfigLoader.h"

// 配置管理器
class ConfigManager {
public:
  explicit ConfigManager(const QString &filePath = QString());
  ~ConfigManager() = default;
  [[nodiscard]] QString errorMessage() const; // 获取错误信息
  DatabaseConfig loadDatabaseConfig();        // 加载数据库配置
  LoginConfig loadLoginConfig();              // 加载登录配置
private:
  QString configPath_;   // 配置文件路径
  QString errorMessage_; // 错误信息
  DatabaseConfigLoader databaseConfigLoader_;
  LoginConfigLoader loginConfigLoader_;
  LogContext log_{Logger::instance(),
                  QStringLiteral("ConfigManager")}; // 日志上下文
};
