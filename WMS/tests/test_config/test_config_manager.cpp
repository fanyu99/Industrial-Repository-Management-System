#include "ConfigManager.h"
#include "IniHelper.h"
#include "LoginConfigLoader.h"
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class ConfigManagerTest final : public QObject {
    Q_OBJECT

private:
    QTemporaryDir tempDir_;
    QString createTempIniFile(const QString& content) const;

private slots:
    void initTestCase();
    void cleanupTestCase();

    // 正常配置加载测试
    void test_loadValidConfig();
    void test_loadValidConfig_withAllFields();

    // 必填字段缺失测试
    void test_missingRequiredField_hostName();
    void test_missingRequiredField_userName();
    void test_missingRequiredField_password();
    void test_missingRequiredField_databaseName();
    void test_missingRequiredField_qtDriver();
    void test_missingRequiredField_odbcDriver();

    // 非法值测试
    void test_invalidPort_zero();
    void test_invalidPort_negative();
    void test_invalidPort_exceedRange();
    void test_negativeTimeout_connectionTimeout();
    void test_negativeTimeout_healthCheckInterval();
    void test_queueCapacity_zero();
    void test_queueCapacity_negative();
    void test_maxResultRows_zero();
    void test_shutdownDrainTimeout_negative();

    // 配置文件不存在测试
    void test_fileNotFound();

    // 错误不污染测试
    void test_noPollution_betweenLoads();

    // IniHelper 测试
    void test_IniHelper_keyNotFound();
    void test_IniHelper_typeError();
    void test_IniHelper_validValue();
    void test_IniHelper_contains();
    void test_IniHelper_isValid();

    // 默认值测试
    void test_defaultValue_optionalFields();
    void test_defaultValue_notOverrideRequired();

    // ==================== LoginConfigLoader 测试 ====================

    // 正常配置加载测试
    void test_loginConfig_loadValidConfig();
    void test_loginConfig_loadValidConfig_customValues();

    // 必填字段缺失测试
    void test_loginConfig_missingRequiredField_maxUserNameLength();
    void test_loginConfig_missingRequiredField_minUserNameLength();
    void test_loginConfig_missingRequiredField_maxPasswordLength();
    void test_loginConfig_missingRequiredField_minPasswordLength();

    // 非法值测试
    void test_loginConfig_minPasswordLength_zero();
    void test_loginConfig_minPasswordLength_negative();
    void test_loginConfig_maxPasswordLength_le_minPasswordLength();
    void test_loginConfig_minUserNameLength_zero();
    void test_loginConfig_minUserNameLength_negative();
    void test_loginConfig_maxUserNameLength_le_minUserNameLength();

    // 配置文件不存在测试
    void test_loginConfig_fileNotFound();

    // ConfigManager.loadLoginConfig 测试
    void test_configManager_loadLoginConfig_valid();
    void test_configManager_loadLoginConfig_invalid();

    // 错误不污染测试
    void test_loginConfig_noPollution_betweenLoads();
};

QString ConfigManagerTest::createTempIniFile(const QString& content) const
{
    const QString filePath = tempDir_.path() + "/test_config.ini";
    QFile file(filePath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);
        out << content;
        file.close();
    }
    return filePath;
}

void ConfigManagerTest::initTestCase()
{
    QVERIFY(tempDir_.isValid());
}

void ConfigManagerTest::cleanupTestCase()
{
}

// ==================== 正常配置加载测试 ====================

void ConfigManagerTest::test_loadValidConfig()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n"
                               "connectionTimeoutMs=5000\n"
                               "healthCheckIntervalMs=30000\n"
                               "queueCapacity=1000\n"
                               "maxResultRows=10000\n"
                               "shutdownDrainTimeoutMs=3000\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(configManager.errorMessage().isEmpty(),
        qPrintable("加载失败: " + configManager.errorMessage()));
    QCOMPARE(config.qtDriver, QStringLiteral("QODBC"));
    QCOMPARE(config.odbcDriver, QStringLiteral("MariaDB Unicode"));
    QCOMPARE(config.hostName, QStringLiteral("127.0.0.1"));
    QCOMPARE(config.port, 3306);
    QCOMPARE(config.userName, QStringLiteral("fanyu"));
    QCOMPARE(config.password, QStringLiteral("862531981"));
    QCOMPARE(config.databaseName, QStringLiteral("test"));
    QCOMPARE(config.connectionTimeoutMs, 5000);
    QCOMPARE(config.healthCheckIntervalMs, 30000);
    QCOMPARE(config.queueCapacity, 1000);
    QCOMPARE(config.maxResultRows, 10000);
    QCOMPARE(config.shutdownDrainTimeoutMs, 3000);
}

void ConfigManagerTest::test_loadValidConfig_withAllFields()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=192.168.1.100\n"
                               "port=5432\n"
                               "userName=admin\n"
                               "password=secret123\n"
                               "databaseName=production_db\n"
                               "connectionTimeoutMs=10000\n"
                               "healthCheckIntervalMs=60000\n"
                               "queueCapacity=5000\n"
                               "maxResultRows=50000\n"
                               "shutdownDrainTimeoutMs=5000\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(configManager.errorMessage().isEmpty(),
        qPrintable("加载失败: " + configManager.errorMessage()));
    QCOMPARE(config.hostName, QStringLiteral("192.168.1.100"));
    QCOMPARE(config.port, 5432);
    QCOMPARE(config.userName, QStringLiteral("admin"));
    QCOMPARE(config.databaseName, QStringLiteral("production_db"));
    QCOMPARE(config.connectionTimeoutMs, 10000);
    QCOMPARE(config.queueCapacity, 5000);
}

// ==================== 必填字段缺失测试 ====================

void ConfigManagerTest::test_missingRequiredField_hostName()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "应该返回错误信息");
    QVERIFY2(configManager.errorMessage().contains("hostName"),
        qPrintable("错误信息应包含字段名 'hostName'，实际: " + configManager.errorMessage()));
}

void ConfigManagerTest::test_missingRequiredField_userName()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "password=862531981\n"
                               "databaseName=test\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "应该返回错误信息");
    QVERIFY2(configManager.errorMessage().contains("userName"),
        qPrintable("错误信息应包含字段名 'userName'，实际: " + configManager.errorMessage()));
}

void ConfigManagerTest::test_missingRequiredField_password()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "databaseName=test\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "应该返回错误信息");
    QVERIFY2(configManager.errorMessage().contains("password"),
        qPrintable("错误信息应包含字段名 'password'，实际: " + configManager.errorMessage()));
}

void ConfigManagerTest::test_missingRequiredField_databaseName()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "应该返回错误信息");
    QVERIFY2(configManager.errorMessage().contains("databaseName"),
        qPrintable("错误信息应包含字段名 'databaseName'，实际: " + configManager.errorMessage()));
}

void ConfigManagerTest::test_missingRequiredField_qtDriver()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "应该返回错误信息");
    QVERIFY2(configManager.errorMessage().contains("qtDriver"),
        qPrintable("错误信息应包含字段名 'qtDriver'，实际: " + configManager.errorMessage()));
}

void ConfigManagerTest::test_missingRequiredField_odbcDriver()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "应该返回错误信息");
    QVERIFY2(configManager.errorMessage().contains("odbcDriver"),
        qPrintable("错误信息应包含字段名 'odbcDriver'，实际: " + configManager.errorMessage()));
}

// ==================== 非法值测试 ====================

void ConfigManagerTest::test_invalidPort_zero()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=0\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "port=0 应该被拒绝");
    QVERIFY2(configManager.errorMessage().contains("port", Qt::CaseInsensitive),
        qPrintable("错误信息应包含 'port'，实际: " + configManager.errorMessage()));
}

void ConfigManagerTest::test_invalidPort_negative()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=-1\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "port=-1 应该被拒绝");
}

void ConfigManagerTest::test_invalidPort_exceedRange()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=70000\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "port=70000 应该被拒绝");
}

void ConfigManagerTest::test_negativeTimeout_connectionTimeout()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n"
                               "connectionTimeoutMs=-100\n"
                               "healthCheckIntervalMs=30000\n"
                               "queueCapacity=1000\n"
                               "maxResultRows=10000\n"
                               "shutdownDrainTimeoutMs=3000\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "connectionTimeoutMs=-100 应该被拒绝");
    QVERIFY2(configManager.errorMessage().contains("connectionTimeoutMs"),
        qPrintable("错误信息应包含字段名，实际: " + configManager.errorMessage()));
}

void ConfigManagerTest::test_negativeTimeout_healthCheckInterval()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n"
                               "connectionTimeoutMs=5000\n"
                               "healthCheckIntervalMs=-5000\n"
                               "queueCapacity=1000\n"
                               "maxResultRows=10000\n"
                               "shutdownDrainTimeoutMs=3000\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "healthCheckIntervalMs=-5000 应该被拒绝");
}

void ConfigManagerTest::test_queueCapacity_zero()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n"
                               "connectionTimeoutMs=5000\n"
                               "healthCheckIntervalMs=30000\n"
                               "queueCapacity=0\n"
                               "maxResultRows=10000\n"
                               "shutdownDrainTimeoutMs=3000\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "queueCapacity=0 应该被拒绝");
    QVERIFY2(configManager.errorMessage().contains("queueCapacity"),
        qPrintable("错误信息应包含字段名，实际: " + configManager.errorMessage()));
}

void ConfigManagerTest::test_queueCapacity_negative()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n"
                               "connectionTimeoutMs=5000\n"
                               "healthCheckIntervalMs=30000\n"
                               "queueCapacity=-100\n"
                               "maxResultRows=10000\n"
                               "shutdownDrainTimeoutMs=3000\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "queueCapacity=-100 应该被拒绝");
}

void ConfigManagerTest::test_maxResultRows_zero()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n"
                               "connectionTimeoutMs=5000\n"
                               "healthCheckIntervalMs=30000\n"
                               "queueCapacity=1000\n"
                               "maxResultRows=0\n"
                               "shutdownDrainTimeoutMs=3000\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "maxResultRows=0 应该被拒绝");
}

void ConfigManagerTest::test_shutdownDrainTimeout_negative()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n"
                               "connectionTimeoutMs=5000\n"
                               "healthCheckIntervalMs=30000\n"
                               "queueCapacity=1000\n"
                               "maxResultRows=10000\n"
                               "shutdownDrainTimeoutMs=-1\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "shutdownDrainTimeoutMs=-1 应该被拒绝");
}

// ==================== 配置文件不存在测试 ====================

void ConfigManagerTest::test_fileNotFound()
{
    ConfigManager configManager("/nonexistent/path/to/config.ini");
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(), "配置文件不存在时应返回错误");
    QVERIFY2(configManager.errorMessage().contains("不存在", Qt::CaseInsensitive)
            || configManager.errorMessage().contains("加载失败", Qt::CaseInsensitive),
        qPrintable("错误信息应明确说明文件不存在，实际: " + configManager.errorMessage()));
}

// ==================== 错误不污染测试 ====================

void ConfigManagerTest::test_noPollution_betweenLoads()
{
    const QString invalidIniContent = "[Database]\n"
                                      "qtDriver=QODBC\n"
                                      "odbcDriver=MariaDB Unicode\n"
                                      "hostName=127.0.0.1\n"
                                      "port=-1\n"
                                      "userName=fanyu\n"
                                      "password=862531981\n"
                                      "databaseName=test\n";

    const QString invalidFilePath = createTempIniFile(invalidIniContent);
    ConfigManager invalidConfigManager(invalidFilePath);
    invalidConfigManager.loadDatabaseConfig();
    QVERIFY2(!invalidConfigManager.errorMessage().isEmpty(), "第一次加载应该失败");

    const QString validIniContent = "[Database]\n"
                                    "qtDriver=QODBC\n"
                                    "odbcDriver=MariaDB Unicode\n"
                                    "hostName=127.0.0.1\n"
                                    "port=3306\n"
                                    "userName=fanyu\n"
                                    "password=862531981\n"
                                    "databaseName=test\n"
                                    "connectionTimeoutMs=5000\n"
                                    "healthCheckIntervalMs=30000\n"
                                    "queueCapacity=1000\n"
                                    "maxResultRows=10000\n"
                                    "shutdownDrainTimeoutMs=3000\n";

    const QString validFilePath = createTempIniFile(validIniContent);
    ConfigManager validConfigManager(validFilePath);
    const DatabaseConfig config = validConfigManager.loadDatabaseConfig();

    QVERIFY2(validConfigManager.errorMessage().isEmpty(),
        qPrintable("第二次加载应该成功，错误信息: " + validConfigManager.errorMessage()));
    QCOMPARE(config.port, 3306);
    QCOMPARE(config.hostName, QStringLiteral("127.0.0.1"));
}

// ==================== IniHelper 测试 ====================

void ConfigManagerTest::test_IniHelper_keyNotFound()
{
    const QString iniContent = "[Test]\n"
                               "existingKey=value\n";

    const QString filePath = createTempIniFile(iniContent);
    IniHelper helper(filePath);

    QVERIFY2(!helper.contains("Test/nonExistentKey"), "键不存在时 contains 应返回 false");

    const ConfigValueResult result = helper.readValue("Test/nonExistentKey", ConfigValueType::String);
    QVERIFY2(!result.success, "读取不存在的键应该失败");
    QVERIFY2(result.error == ConfigError::KeyNotFound, "错误类型应为 KeyNotFound");
}

void ConfigManagerTest::test_IniHelper_typeError()
{
    const QString iniContent = "[Test]\n"
                               "stringValue=not_a_number\n"
                               "intValue=42\n";

    const QString filePath = createTempIniFile(iniContent);
    IniHelper helper(filePath);

    const ConfigValueResult result = helper.readValue("Test/stringValue", ConfigValueType::Int);
    QVERIFY2(!result.success, "类型错误时应该失败");
    QVERIFY2(result.error == ConfigError::InvalidValue, "错误类型应为 InvalidValue");
    QVERIFY2(result.errorMessage.contains("整数"),
        qPrintable("错误信息应说明类型错误，实际: " + result.errorMessage));
}

void ConfigManagerTest::test_IniHelper_validValue()
{
    const QString iniContent = "[Test]\n"
                               "stringValue=hello\n"
                               "intValue=123\n"
                               "boolValue=true\n";

    const QString filePath = createTempIniFile(iniContent);
    IniHelper helper(filePath);

    const ConfigValueResult stringResult = helper.readValue("Test/stringValue", ConfigValueType::String);
    QVERIFY2(stringResult.success, "读取字符串应该成功");
    QCOMPARE(stringResult.value.toString(), QStringLiteral("hello"));

    const ConfigValueResult intResult = helper.readValue("Test/intValue", ConfigValueType::Int);
    QVERIFY2(intResult.success, "读取整数应该成功");
    QCOMPARE(intResult.value.toInt(), 123);

    const ConfigValueResult boolResult = helper.readValue("Test/boolValue", ConfigValueType::Bool);
    QVERIFY2(boolResult.success, "读取布尔值应该成功");
    QCOMPARE(boolResult.value.toBool(), true);
}

void ConfigManagerTest::test_IniHelper_contains()
{
    const QString iniContent = "[Test]\n"
                               "key1=value1\n";

    const QString filePath = createTempIniFile(iniContent);
    IniHelper helper(filePath);

    QVERIFY2(helper.contains("Test/key1"), "存在的键 should return true");
    QVERIFY2(!helper.contains("Test/key2"), "不存在的键 should return false");
    QVERIFY2(!helper.contains("NonExistent/key1"), "不存在的节 should return false");
}

void ConfigManagerTest::test_IniHelper_isValid()
{
    const QString iniContent = "[Test]\nkey=value\n";
    const QString filePath = createTempIniFile(iniContent);

    IniHelper validHelper(filePath);
    QVERIFY2(validHelper.isValid(), "有效的配置文件 isValid 应返回 true");

    IniHelper invalidHelper("/nonexistent/file.ini");
    QVERIFY2(!invalidHelper.isValid(), "无效的配置文件 isValid 应返回 false");
}

// ==================== 默认值测试 ====================

void ConfigManagerTest::test_defaultValue_optionalFields()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n"
                               "connectionTimeoutMs=5000\n"
                               "healthCheckIntervalMs=30000\n"
                               "queueCapacity=1000\n"
                               "maxResultRows=10000\n"
                               "shutdownDrainTimeoutMs=3000\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(configManager.errorMessage().isEmpty(),
        qPrintable("使用默认值的可选字段应该加载成功，错误: " + configManager.errorMessage()));
    QCOMPARE(config.qtDriver, QStringLiteral("QODBC"));
    QCOMPARE(config.odbcDriver, QStringLiteral("MariaDB Unicode"));
    QCOMPARE(config.connectionTimeoutMs, 5000);
    QCOMPARE(config.healthCheckIntervalMs, 30000);
    QCOMPARE(config.queueCapacity, 1000);
    QCOMPARE(config.maxResultRows, 10000);
    QCOMPARE(config.shutdownDrainTimeoutMs, 3000);
}

void ConfigManagerTest::test_defaultValue_notOverrideRequired()
{
    const QString iniContent = "[Database]\n"
                               "port=3306\n"
                               "connectionTimeoutMs=5000\n"
                               "healthCheckIntervalMs=30000\n"
                               "queueCapacity=1000\n"
                               "maxResultRows=10000\n"
                               "shutdownDrainTimeoutMs=3000\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const DatabaseConfig config = configManager.loadDatabaseConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(),
        "缺少必填字段时应该失败，默认值不应掩盖必填字段缺失");
    QVERIFY2(configManager.errorMessage().contains("qtDriver")
            || configManager.errorMessage().contains("hostName")
            || configManager.errorMessage().contains("userName")
            || configManager.errorMessage().contains("password")
            || configManager.errorMessage().contains("databaseName"),
        qPrintable("错误信息应指出必填字段缺失，实际: " + configManager.errorMessage()));
}

// ==================== LoginConfigLoader 测试 ====================

void ConfigManagerTest::test_loginConfig_loadValidConfig()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=50\n"
                               "minUserNameLength=2\n"
                               "maxPasswordLength=128\n"
                               "minPasswordLength=8\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    const LoginConfig config = loader.load(filePath, errorMessage);

    QVERIFY2(errorMessage.isEmpty(), qPrintable("加载失败: " + errorMessage));
    QCOMPARE(config.maxUserNameLength, 50);
    QCOMPARE(config.minUserNameLength, 2);
    QCOMPARE(config.maxPasswordLength, 128);
    QCOMPARE(config.minPasswordLength, 8);
    QVERIFY2(config.isValid(), "加载的配置应有效");
}

void ConfigManagerTest::test_loginConfig_loadValidConfig_customValues()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=100\n"
                               "minUserNameLength=3\n"
                               "maxPasswordLength=256\n"
                               "minPasswordLength=12\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    const LoginConfig config = loader.load(filePath, errorMessage);

    QVERIFY2(errorMessage.isEmpty(), qPrintable("加载失败: " + errorMessage));
    QCOMPARE(config.maxUserNameLength, 100);
    QCOMPARE(config.minUserNameLength, 3);
    QCOMPARE(config.maxPasswordLength, 256);
    QCOMPARE(config.minPasswordLength, 12);
    QVERIFY2(config.isValid(), "加载的配置应有效");
}

void ConfigManagerTest::test_loginConfig_missingRequiredField_maxUserNameLength()
{
    const QString iniContent = "[Login]\n"
                               "minUserNameLength=2\n"
                               "maxPasswordLength=128\n"
                               "minPasswordLength=8\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    const LoginConfig config = loader.load(filePath, errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "缺少maxUserNameLength应返回错误");
    QVERIFY2(errorMessage.contains("maxUserNameLength"),
        qPrintable("错误信息应包含 'maxUserNameLength'，实际: " + errorMessage));
}

void ConfigManagerTest::test_loginConfig_missingRequiredField_minUserNameLength()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=50\n"
                               "maxPasswordLength=128\n"
                               "minPasswordLength=8\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    const LoginConfig config = loader.load(filePath, errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "缺少minUserNameLength应返回错误");
    QVERIFY2(errorMessage.contains("minUserNameLength"),
        qPrintable("错误信息应包含 'minUserNameLength'，实际: " + errorMessage));
}

void ConfigManagerTest::test_loginConfig_missingRequiredField_maxPasswordLength()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=50\n"
                               "minUserNameLength=2\n"
                               "minPasswordLength=8\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    const LoginConfig config = loader.load(filePath, errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "缺少maxPasswordLength应返回错误");
    QVERIFY2(errorMessage.contains("maxPasswordLength"),
        qPrintable("错误信息应包含 'maxPasswordLength'，实际: " + errorMessage));
}

void ConfigManagerTest::test_loginConfig_missingRequiredField_minPasswordLength()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=50\n"
                               "minUserNameLength=2\n"
                               "maxPasswordLength=128\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    const LoginConfig config = loader.load(filePath, errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "缺少minPasswordLength应返回错误");
    QVERIFY2(errorMessage.contains("minPasswordLength"),
        qPrintable("错误信息应包含 'minPasswordLength'，实际: " + errorMessage));
}

void ConfigManagerTest::test_loginConfig_minPasswordLength_zero()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=50\n"
                               "minUserNameLength=2\n"
                               "maxPasswordLength=128\n"
                               "minPasswordLength=0\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    loader.load(filePath, errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "minPasswordLength=0 应该被拒绝");
    QVERIFY2(errorMessage.contains("minPasswordLength"),
        qPrintable("错误信息应包含 'minPasswordLength'，实际: " + errorMessage));
}

void ConfigManagerTest::test_loginConfig_minPasswordLength_negative()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=50\n"
                               "minUserNameLength=2\n"
                               "maxPasswordLength=128\n"
                               "minPasswordLength=-5\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    loader.load(filePath, errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "minPasswordLength=-5 应该被拒绝");
    QVERIFY2(errorMessage.contains("minPasswordLength"),
        qPrintable("错误信息应包含 'minPasswordLength'，实际: " + errorMessage));
}

void ConfigManagerTest::test_loginConfig_maxPasswordLength_le_minPasswordLength()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=50\n"
                               "minUserNameLength=2\n"
                               "maxPasswordLength=8\n"
                               "minPasswordLength=8\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    loader.load(filePath, errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "maxPasswordLength<=minPasswordLength 应该被拒绝");
    QVERIFY2(errorMessage.contains("maxPasswordLength"),
        qPrintable("错误信息应包含 'maxPasswordLength'，实际: " + errorMessage));
}

void ConfigManagerTest::test_loginConfig_minUserNameLength_zero()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=50\n"
                               "minUserNameLength=0\n"
                               "maxPasswordLength=128\n"
                               "minPasswordLength=8\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    loader.load(filePath, errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "minUserNameLength=0 应该被拒绝");
    QVERIFY2(errorMessage.contains("minUserNameLength"),
        qPrintable("错误信息应包含 'minUserNameLength'，实际: " + errorMessage));
}

void ConfigManagerTest::test_loginConfig_minUserNameLength_negative()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=50\n"
                               "minUserNameLength=-1\n"
                               "maxPasswordLength=128\n"
                               "minPasswordLength=8\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    loader.load(filePath, errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "minUserNameLength=-1 应该被拒绝");
    QVERIFY2(errorMessage.contains("minUserNameLength"),
        qPrintable("错误信息应包含 'minUserNameLength'，实际: " + errorMessage));
}

void ConfigManagerTest::test_loginConfig_maxUserNameLength_le_minUserNameLength()
{
    const QString iniContent = "[Login]\n"
                               "maxUserNameLength=2\n"
                               "minUserNameLength=2\n"
                               "maxPasswordLength=128\n"
                               "minPasswordLength=8\n";

    const QString filePath = createTempIniFile(iniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    loader.load(filePath, errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "maxUserNameLength<=minUserNameLength 应该被拒绝");
    QVERIFY2(errorMessage.contains("maxUserNameLength"),
        qPrintable("错误信息应包含 'maxUserNameLength'，实际: " + errorMessage));
}

void ConfigManagerTest::test_loginConfig_fileNotFound()
{
    LoginConfigLoader loader;
    QString errorMessage;
    const LoginConfig config = loader.load("/nonexistent/path/to/login.ini", errorMessage);

    QVERIFY2(!errorMessage.isEmpty(), "配置文件不存在时应返回错误");
    QVERIFY2(errorMessage.contains("加载失败"),
        qPrintable("错误信息应说明加载失败，实际: " + errorMessage));
}

void ConfigManagerTest::test_configManager_loadLoginConfig_valid()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n"
                               "connectionTimeoutMs=5000\n"
                               "healthCheckIntervalMs=30000\n"
                               "queueCapacity=1000\n"
                               "maxResultRows=10000\n"
                               "shutdownDrainTimeoutMs=3000\n"
                               "\n"
                               "[Login]\n"
                               "maxUserNameLength=50\n"
                               "minUserNameLength=2\n"
                               "maxPasswordLength=128\n"
                               "minPasswordLength=8\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const LoginConfig config = configManager.loadLoginConfig();

    QVERIFY2(configManager.errorMessage().isEmpty(),
        qPrintable("加载登录配置失败: " + configManager.errorMessage()));
    QCOMPARE(config.maxUserNameLength, 50);
    QCOMPARE(config.minUserNameLength, 2);
    QCOMPARE(config.maxPasswordLength, 128);
    QCOMPARE(config.minPasswordLength, 8);
}

void ConfigManagerTest::test_configManager_loadLoginConfig_invalid()
{
    const QString iniContent = "[Database]\n"
                               "qtDriver=QODBC\n"
                               "odbcDriver=MariaDB Unicode\n"
                               "hostName=127.0.0.1\n"
                               "port=3306\n"
                               "userName=fanyu\n"
                               "password=862531981\n"
                               "databaseName=test\n"
                               "connectionTimeoutMs=5000\n"
                               "healthCheckIntervalMs=30000\n"
                               "queueCapacity=1000\n"
                               "maxResultRows=10000\n"
                               "shutdownDrainTimeoutMs=3000\n"
                               "\n"
                               "[Login]\n"
                               "maxUserNameLength=2\n"
                               "minUserNameLength=5\n"
                               "maxPasswordLength=128\n"
                               "minPasswordLength=8\n";

    const QString filePath = createTempIniFile(iniContent);
    ConfigManager configManager(filePath);
    const LoginConfig config = configManager.loadLoginConfig();

    QVERIFY2(!configManager.errorMessage().isEmpty(),
        "maxUserNameLength < minUserNameLength 应返回错误");
    QVERIFY2(configManager.errorMessage().contains("maxUserNameLength"),
        qPrintable("错误信息应包含 'maxUserNameLength'，实际: " + configManager.errorMessage()));
}

void ConfigManagerTest::test_loginConfig_noPollution_betweenLoads()
{
    const QString invalidIniContent = "[Login]\n"
                                      "maxUserNameLength=2\n"
                                      "minUserNameLength=5\n"
                                      "maxPasswordLength=128\n"
                                      "minPasswordLength=8\n";

    const QString invalidFilePath = createTempIniFile(invalidIniContent);
    LoginConfigLoader loader;
    QString errorMessage;
    loader.load(invalidFilePath, errorMessage);
    QVERIFY2(!errorMessage.isEmpty(), "第一次加载应该失败");

    const QString validIniContent = "[Login]\n"
                                    "maxUserNameLength=50\n"
                                    "minUserNameLength=2\n"
                                    "maxPasswordLength=128\n"
                                    "minPasswordLength=8\n";

    const QString validFilePath = createTempIniFile(validIniContent);
    QString errorMessage2;
    const LoginConfig config = loader.load(validFilePath, errorMessage2);

    QVERIFY2(errorMessage2.isEmpty(),
        qPrintable("第二次加载应该成功，错误信息: " + errorMessage2));
    QCOMPARE(config.maxUserNameLength, 50);
    QCOMPARE(config.minUserNameLength, 2);
    QCOMPARE(config.maxPasswordLength, 128);
    QCOMPARE(config.minPasswordLength, 8);
}

QTEST_MAIN(ConfigManagerTest)
#include "test_config_manager.moc"