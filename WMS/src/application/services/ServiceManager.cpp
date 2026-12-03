#include "ServiceManager.h"
#include "AuditLogService.h"
#include "AuthServices.h"
#include "IService.h"
#include "InboundService.h"
#include "InventoryService.h"
#include "MasterDataService.h"
#include "OutboundService.h"
#include "ProductService.h"
#include "DatabaseExecutor.h"


ServiceManager::ServiceManager ( SessionManager& session, DatabaseExecutor& executor )
	: m_session ( session )
	, m_factory ( executor ) {
}

void ServiceManager::appendService ( ServiceType type )
{
	switch (type) {
	case ServiceType::Auth:
		m_services.emplace_back (
			std::make_unique<AuthService> (
				std::unique_ptr<IAuthRepository> ( m_factory.createAuthRepository () ), m_session ) );
		break;
	case ServiceType::Audit:
		m_services.emplace_back (
			std::make_unique<AuditLogService> (
				std::unique_ptr<IAuditLogRepository> ( m_factory.createAuditLogRepository () ), m_session ) );
		break;
	case ServiceType::Inbound:
		m_services.emplace_back (
			std::make_unique<InboundService> (
				std::unique_ptr<IInboundRepository> ( m_factory.createInboundRepository () ), m_session ) );
		break;
	case ServiceType::Outbound:
		m_services.emplace_back (
			std::make_unique<OutboundService> (
				std::unique_ptr<IOutboundRepository> ( m_factory.createOutboundRepository () ), m_session ) );
		break;
	case ServiceType::Product:
		m_services.emplace_back (
			std::make_unique<ProductService> (
				std::unique_ptr<IProductRepository> ( m_factory.createProductRepository () ), m_session ) );
		break;
	case ServiceType::MasterData:
		m_services.emplace_back (
			std::make_unique<MasterDataService> (
				std::unique_ptr<IMasterDataRepository> ( m_factory.createMasterDataRepository () ), m_session ) );
		break;
	case ServiceType::Inventory:
		m_services.emplace_back (
			std::make_unique<InventoryService> (
				std::unique_ptr<IInventoryRepository> ( m_factory.createInventoryRepository () ), m_session ) );
		break;
	default:
		break;
	}
}

ServiceManager* ServiceManager::instance ()
{
	return m_instance.get ();
}
ServiceManager* ServiceManager::initialize ( SessionManager& session, DatabaseExecutor& executor )
{
	if (m_instance == nullptr) {
		m_instance.reset ( new ServiceManager ( session, executor ) );
		for (int i = 0; i < ServiceCount; ++i) {
			m_instance->appendService ( static_cast<ServiceType> ( i ) );
		}
	}
	return m_instance.get ();
}

IService* ServiceManager::getService ( ServiceType type ) const
{
	int index = getTypeIndex ( type );
	if (index >= 0 && index < m_services.size ()) {
		return m_services[index].get ();
	}
	return nullptr;
}