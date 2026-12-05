#pragma once
#include <QObject>
#include <QString>
#include <QStringView>
#include <atomic>
#include <mutex>
// 日志级别
enum class LogLevel { Debug, Info, Warning, Error, Fatal };

// 全局日志类
class Logger : public QObject {
  Q_OBJECT
public:
  static Logger &instance();
  Logger &operator=(const Logger &) = delete;
  Logger(const Logger &, QObject *parent = nullptr) = delete;
  ~Logger();
  // 日志输出
  void debug(QStringView message);
  void info(QStringView message);
  void warning(QStringView message);
  void error(QStringView message);
  void fatal(QStringView message);
  // 日志输出(带上下文)
  void debug(QStringView context, QStringView message);
  void info(QStringView context, QStringView message);
  void warning(QStringView context, QStringView message);
  void error(QStringView context, QStringView message);
  void fatal(QStringView context, QStringView message);
  // 设置日志级别
  void setLogLevel(LogLevel level);

private:
  explicit Logger(QObject *parent = nullptr);
  // 注册到QT日志中
  void registerLogger();
  // 输出日志
  void log(LogLevel level, const QString &context, const QString &message);
  static QString defaultContext();

  mutable std::mutex m_mutex; // 互斥锁保护日志输出
  std::atomic<LogLevel> m_logLevel = LogLevel::Debug; // 日志级别
};
// 日志上下文，方便日志输出
class LogContext {
public:
  LogContext(Logger &logger, QString context);
  LogContext(const LogContext &) = default;
  LogContext &operator=(const LogContext &) = delete;

  void debug(QStringView message) const;
  void info(QStringView message) const;
  void warning(QStringView message) const;
  void error(QStringView message) const;
  void fatal(QStringView message) const;

  [[nodiscard]] const QString &context() const noexcept { return m_context; }

private:
  Logger &m_logger;
  QString m_context;
};
