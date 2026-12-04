#include "ConfigManager.h"


// 配置管理器
ConfigManager::ConfigManager(const QString& filePath)
    : configPath_(filePath)
    , errorMessage_(QString())
{
}

// 获取错误信息
QString ConfigManager::errorMessage() const
{
    return errorMessage_;
}

// 加载数据库配置
DatabaseConfig ConfigManager::loadDatabaseConfig()
{
    DatabaseConfig config = databaseConfigLoader_.load(configPath_, errorMessage_);
    if (!errorMessage_.isEmpty()) {
        log_.error(QStringLiteral("loadDatabaseConfig 失败: path=%1, %2")
                       .arg(configPath_, errorMessage_));
    }
    return config;
}
// 加载登录配置
LoginConfig ConfigManager::loadLoginConfig()
{
    LoginConfig config = loginConfigLoader_.load(configPath_, errorMessage_);
    if (!errorMessage_.isEmpty()) {
        log_.error(QStringLiteral("loadLoginConfig 失败: path=%1, %2")
                       .arg(configPath_, errorMessage_));
    }
    return config;
}