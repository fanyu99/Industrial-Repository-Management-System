#pragma once
#include "AppError.h"
#include "DatabaseExecutor.h"
#include "DatabaseTypes.h"
#include <QHash>
#include <QObject>

class Router : public QObject {
  Q_OBJECT
public:
  Router(const DatabaseConfig &config, QObject *parent = nullptr);
  ~Router() override = default;
  // Repository包装好任务和回调，提交
  void submit(const DatabaseTask &task, QObject *owner,
              DatabaseResultHandler callback);
  // 将数据错误转换为AppError并返回给Repository
  AppError mapDatabaseErrorToAppError(const DatabaseError &eror);

signals:
  void ready();                                 // 数据库就绪(转发自executor)
  void startupFailed(const DatabaseError &error); // 数据库启动失败(转发自executor)

public slots:
  // 任务完成，取出回调进行执行
  void onTaskFinished(const DatabaseResult &result);

private:
  DatabaseExecutor executor_;
  QHash<QUuid, PendingRequest> pendingCallbacks_;
};
