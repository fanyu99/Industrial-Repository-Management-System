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


void ServiceManager::appendService ( ServiceType type )
{
	switch (type) {
	case ServiceType::Auth:
		m_services.emplace_back ( m_factory.createAuthRepository () );
		break;
	case ServiceType::Audit:
		m_services.emplace_back ( m_factory.createAuditLogRepository () );
		break;
	case ServiceType::Inbound:
		m_services.emplace_back ( m_factory.createInboundRepository () );
		break;
	case ServiceType::Outbound:
		m_services.emplace_back ( m_factory.createOutboundRepository () );
		break;
	case ServiceType::Product:
		m_services.emplace_back ( m_factory.createProductRepository () );
		break;
	case ServiceType::MasterData:
		m_services.emplace_back ( m_factory.createMasterDataRepository () );
		break;	
	case ServiceType::Inventory:
		m_services.emplace_back ( m_factory.createInventoryRepository () );
		break;
	default:
		break;
	}
}

ServiceManager* ServiceManager::instance ()
{
	return m_instance.get ();
}
ServiceManager* ServiceManager::initialize ( SessionManager* session )
{
	if (m_instance == nullptr) {
		m_instance.reset ( new ServiceManager () );
		m_instance->m_session = session;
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