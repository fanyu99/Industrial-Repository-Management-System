#include "Router.h"

Router::Router(const DatabaseConfig &config, QObject *parent)
    : QObject(parent), executor_(config) {
  // 连接信号槽
  connect(&executor_, &DatabaseExecutor::taskFinished, this,
          &Router::onTaskFinished);
  // 转发数据库就绪/启动失败信号
  connect(&executor_, &DatabaseExecutor::ready, this, &Router::ready);
  connect(&executor_, &DatabaseExecutor::startupFailed, this,
          &Router::startupFailed);
}

void Router::submit(const DatabaseTask &task, QObject *owner,
                    SignalEmitter emitter) {
  if (!owner || !emitter)
    return;
  // 先insert之后再进行提交任务，否则不会调用回调函数处理已经失效的任务
  DatabaseTask prepare = task;
  if (prepare.requestId.isNull())
    prepare.requestId = QUuid::createUuid();
  const QUuid requestId = prepare.requestId;
  pendingCallbacks_.insert(requestId,
                           PendingRequest{owner, std::move(emitter)});
  executor_.submitTask(std::move(prepare));
}

void Router::onTaskFinished(const DatabaseResult &result) {
  auto ite = pendingCallbacks_.find(result.requestId);
  if (ite == pendingCallbacks_.end()) {
    return;
  }
  auto pending = std::move(ite.value());
  pendingCallbacks_.erase(ite);
  if (pending.owner.isNull())
    return;
  if (pending.emitter)
    pending.emitter(result);
}

AppError Router::mapDatabaseErrorToAppError(const DatabaseError &error) {
  // 根据数据库错误码映射为应用错误
  switch (error.code) {
  case DatabaseErrorCode::QueueFull:
    return AppError::repositoryFailure(
        QStringLiteral("数据库任务队列已满,请稍后重试"));
  case DatabaseErrorCode::TransactionFailed:
    return AppError::repositoryFailure(
        QStringLiteral("数据库事务执行失败: %1").arg(error.message));
  case DatabaseErrorCode::ResultTooLarge:
    return AppError::repositoryFailure(
        QStringLiteral("数据库查询结果过大: %1").arg(error.message));
  case DatabaseErrorCode::PrepareFailed:
    return AppError::repositoryFailure(
        QStringLiteral("数据库语句准备失败: %1").arg(error.message));
  case DatabaseErrorCode::ExecuteFailed:
    return AppError::repositoryFailure(
        QStringLiteral("数据库语句执行失败: %1").arg(error.message));
  case DatabaseErrorCode::ShuttingDown:
    return AppError::repositoryFailure(
        QStringLiteral("数据库工作线程正在关闭: %1").arg(error.message));
  case DatabaseErrorCode::ConnectionFailed:
    return AppError::repositoryFailure(
        QStringLiteral("数据库连接失败: %1").arg(error.message));
  case DatabaseErrorCode::InvalidTask:
    return AppError::repositoryFailure(
        QStringLiteral("数据库任务无效: %1").arg(error.message));
  case DatabaseErrorCode::Cancelled:
    return AppError::repositoryFailure(
        QStringLiteral("数据库任务已取消: %1").arg(error.message));
  case DatabaseErrorCode::None:
    return AppError::none();
  default:
    return AppError::repositoryFailure(
        QStringLiteral("数据库执行失败: %1").arg(error.message));
  }
}
