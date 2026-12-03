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
  static ServiceManager *initialize(SessionManager *session);
  ServiceManager(const ServiceManager &) = delete;
  ServiceManager &operator=(const ServiceManager &) = delete;
  ~ServiceManager() = default;
  // 获取Service（借用指针）
  IService* getService ( ServiceType type )const ; 


private:
  ServiceManager() = default;
  // 添加Service
  void appendService(ServiceType type);
  inline static ServiceManagerPtr m_instance{nullptr};
  std::vector<ServicePtr> m_services; // 按照枚举排列
  SessionManager *m_session{nullptr}; // 会话	，借用指针
  MySqlRepositoryFactory m_factory;
};
