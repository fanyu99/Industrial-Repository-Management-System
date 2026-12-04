#include "ServiceFactory.h"
#include "AuditLogService.h"
#include "AuthServices.h"
#include "InboundService.h"
#include "InventoryService.h"
#include "MasterDataService.h"
#include "OutboundService.h"
#include "ProductService.h"

ServiceFactory::ServiceFactory(SessionManager &session,
                               DatabaseExecutor &executor)
    : m_session(session), m_repositoryFactory(executor) {}

IService *ServiceFactory::createService(ServiceType type) {
  switch (type) {
  case ServiceType::Auth:
    return new AuthService(m_repositoryFactory.createAuthRepository(),
                           m_session);
  case ServiceType::Audit:
    return new AuditLogService(m_repositoryFactory.createAuditLogRepository(),
                               m_session);
  case ServiceType::Inbound:
    return new InboundService(m_repositoryFactory.createInboundRepository(),
                              m_session);
  case ServiceType::Outbound:
    return new OutboundService(m_repositoryFactory.createOutboundRepository(),
                               m_session);
  case ServiceType::Product:
    return new ProductService(m_repositoryFactory.createProductRepository(),
                              m_session);
  case ServiceType::MasterData:
    return new MasterDataService(
        m_repositoryFactory.createMasterDataRepository(), m_session);
  case ServiceType::Inventory:
    return new InventoryService(m_repositoryFactory.createInventoryRepository(),
                                m_session);
  default:
    m_log.error(QStringLiteral("createService 失败: 未知的 ServiceType(%1)")
                    .arg(static_cast<int>(type)));
    return nullptr;
  }
}
