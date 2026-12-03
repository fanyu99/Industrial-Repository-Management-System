#pragma once
#include "IService.h"
#include "SessionManager.h"
#include "MySqlRepositoryFactory.h"
#include <QObject>
#include <memory>
#include <vector>

// 统一管理各个Service
class ServiceManager : public QObject {
  Q_OBJECT
public:
  using ServiceManagerPtr = std::unique_ptr<ServiceManager>;
  static ServiceManager *instance();
  static ServiceManager *initialize(SessionManager &session, DatabaseExecutor &executor);
  ServiceManager(const ServiceManager &) = delete;
  ServiceManager &operator=(const ServiceManager &) = delete;
  ~ServiceManager() = default;
  // 获取Service（借用指针）
  IService* getService ( ServiceType type )const ; 


private:
  ServiceManager(SessionManager &session, DatabaseExecutor &executor);
  // 添加Service
  void appendService(ServiceType type);
  inline static ServiceManagerPtr m_instance{nullptr};
  SessionManager &m_session; // 会话
  MySqlRepositoryFactory m_factory;
  std::vector<ServicePtr> m_services; // 按照枚举排列
};
