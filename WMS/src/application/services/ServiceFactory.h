#pragma once
#include "IService.h"
#include "Logger.h"
#include "MySqlRepositoryFactory.h"
#include "SessionManager.h"

// 创建各个Service的工厂
// 返回的对象指针所有权交给ServiceManager，由其统一管理生命周期
class ServiceFactory {
public:
  ServiceFactory(SessionManager &session, DatabaseExecutor &executor);
  ServiceFactory(const ServiceFactory &) = delete;
  ServiceFactory &operator=(const ServiceFactory &) = delete;
  ~ServiceFactory() = default;
  // 创建对应的Service，返回裸指针
  IService *createService(ServiceType type);

private:
  SessionManager &m_session;                // 会话
  MySqlRepositoryFactory m_repositoryFactory; // 创建各个repository的工厂
  LogContext m_log { Logger::instance(), QStringLiteral("ServiceFactory") }; // 日志上下文
};
