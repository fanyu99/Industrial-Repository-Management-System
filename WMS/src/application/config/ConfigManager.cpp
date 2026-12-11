#include "ConfigManager.h"
#include <QApplication>
#include <QFile>
#include <QString>
#include <QStringList>
// 配置管理器
ConfigManager::ConfigManager(const QString &filePath)
    : configPath_(filePath), errorMessage_(QString()) {
  // 配置路径为空时尝试查找config.ini
  if (filePath.isEmpty()) {
    log_.info(
        QStringLiteral("未指定配置文件路径，尝试在默认位置查找 config.ini"));
    QStringList candidates = {
        QStringLiteral("./config.ini"),  // cwd
        QStringLiteral("../config.ini"), // cwd 上级
        QApplication::applicationDirPath() +
            "/config.ini", // 与可执行文件同目录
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
    for (const QString &path : candidates) {
      if (QFile::exists(path)) {
        configPath_ = path;
        break;
      }
    }
  }
  if (configPath_.isEmpty()) {
    log_.error(QStringLiteral("未找到应用程序的配置文件 config.ini"));
  }
}

// 获取错误信息
QString ConfigManager::errorMessage() const { return errorMessage_; }

// 加载数据库配置
DatabaseConfig ConfigManager::loadDatabaseConfig() {
  DatabaseConfig config =
      databaseConfigLoader_.load(configPath_, errorMessage_);
  if (!errorMessage_.isEmpty()) {
    log_.error(QStringLiteral("loadDatabaseConfig 失败: path=%1, %2")
                   .arg(configPath_, errorMessage_));
  }
  return config;
}
// 加载登录配置
LoginConfig ConfigManager::loadLoginConfig() {
  LoginConfig config = loginConfigLoader_.load(configPath_, errorMessage_);
  if (!errorMessage_.isEmpty()) {
    log_.error(QStringLiteral("loadLoginConfig 失败: path=%1, %2")
                   .arg(configPath_, errorMessage_));
  }
  return config;
}
