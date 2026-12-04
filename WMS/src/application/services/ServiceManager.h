#pragma once
#include "IService.h"
#include "Logger.h"
#include "ServiceFactory.h"
#include <QObject>
#include <memory>
#include <vector>

// 统一管理各个Service
class ServiceManager : public QObject {
  Q_OBJECT
public:
  ServiceManager(SessionManager &session, DatabaseExecutor &executor);
  ServiceManager(const ServiceManager &) = delete;
  ServiceManager &operator=(const ServiceManager &) = delete;
  ~ServiceManager() = default;
  // 获取Service（借用指针）
  IService* getService ( ServiceType type )const ;
  template <typename T>
  T* getService ( ServiceType type )const {
    return dynamic_cast<T*> ( getService ( type ) );
  }

private:
  // 添加Service
  void appendService(ServiceType type);
  ServiceFactory m_factory;           // 创建各个Service的工厂
  std::vector<ServicePtr> m_services; // 按照枚举排列
  LogContext m_log { Logger::instance(), QStringLiteral("ServiceManager") }; // 日志上下文
};
