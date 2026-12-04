#include "Logger.h"
#include <QDateTime>
#include <QMessageLogContext>
#include <QtGlobal>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace {
constexpr char QtDefaultCategory[] = "default";
constexpr char DefaultContext[] = "Logger";
constexpr char QtContext[] = "Qt";
} // namespace

LogContext::LogContext(Logger &logger, QString context)
    : m_logger(logger), m_context(std::move(context)) {}

void LogContext::debug(QStringView message) const {
  m_logger.debug(QStringView(m_context), message);
}
void LogContext::info(QStringView message) const {
  m_logger.info(QStringView(m_context), message);
}
void LogContext::warning(QStringView message) const {
  m_logger.warning(QStringView(m_context), message);
}
void LogContext::error(QStringView message) const {
  m_logger.error(QStringView(m_context), message);
}
void LogContext::fatal(QStringView message) const {
  m_logger.fatal(QStringView(m_context), message);
}

Logger::Logger(QObject *parent) : QObject(parent) { registerLogger(); }

Logger::~Logger() {
  // 析构时销毁句柄
  qInstallMessageHandler(nullptr);
}

Logger &Logger::instance() {
  static Logger m_instance;
  return m_instance;
}

QString Logger::defaultContext() { return QString::fromLatin1(DefaultContext); }

void Logger::registerLogger() {
  qInstallMessageHandler([](QtMsgType type, const QMessageLogContext &context,
                            const QString &msg) {
    const QString tag = (context.category != nullptr &&
                         qstrcmp(context.category, QtDefaultCategory) != 0)
                            ? QString::fromUtf8(context.category)
                            : QString::fromLatin1(QtContext);
    switch (type) {
    case QtDebugMsg:
      Logger::instance().debug(tag, msg);
      break;
    case QtInfoMsg:
      Logger::instance().info(tag, msg);
      break;
    case QtWarningMsg:
      Logger::instance().warning(tag, msg);
      break;
    case QtCriticalMsg:
      Logger::instance().error(tag, msg);
      break;
    case QtFatalMsg:
      Logger::instance().fatal(tag, msg);
      break;
    }
  });
}

void Logger::setLogLevel(LogLevel level) {
  m_logLevel.store(level, std::memory_order_release);
}

void Logger::log(LogLevel level, const QString &context,
                 const QString &message) {
  if (level != LogLevel::Fatal &&
      level < m_logLevel.load(std::memory_order_acquire)) {
    return;
  }
  std::lock_guard<std::mutex> lock(m_mutex);
  const QString logMessage =
      QStringLiteral("[%1][%2] %3")
          .arg(QDateTime::currentDateTime().toString(
                   QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz")),
               context, message);
  const QByteArray utf8 = logMessage.toUtf8();
  std::fwrite(utf8.constData(), 1, static_cast<size_t>(utf8.size()), stderr);
  std::fputc('\n', stderr);
  std::fflush(stderr);

  if (level == LogLevel::Fatal) {
    std::abort();
  }
}

void Logger::debug(QStringView message) {
  log(LogLevel::Debug, defaultContext(), message.toString());
}
void Logger::info(QStringView message) {
  log(LogLevel::Info, defaultContext(), message.toString());
}
void Logger::warning(QStringView message) {
  log(LogLevel::Warning, defaultContext(), message.toString());
}
void Logger::error(QStringView message) {
  log(LogLevel::Error, defaultContext(), message.toString());
}
void Logger::fatal(QStringView message) {
  log(LogLevel::Fatal, defaultContext(), message.toString());
}

void Logger::debug(QStringView context, QStringView message) {
  log(LogLevel::Debug, context.toString(), message.toString());
}
void Logger::info(QStringView context, QStringView message) {
  log(LogLevel::Info, context.toString(), message.toString());
}
void Logger::warning(QStringView context, QStringView message) {
  log(LogLevel::Warning, context.toString(), message.toString());
}
void Logger::error(QStringView context, QStringView message) {
  log(LogLevel::Error, context.toString(), message.toString());
}
void Logger::fatal(QStringView context, QStringView message) {
  log(LogLevel::Fatal, context.toString(), message.toString());
}
