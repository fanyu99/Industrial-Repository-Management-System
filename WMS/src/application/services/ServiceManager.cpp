#include "ServiceManager.h"
#include "AuditLogService.h"
#include "AuthServices.h"
#include "IService.h"
#include "InboundService.h"
#include "InventoryService.h"
#include "MasterDataService.h"
#include "OutboundService.h"
#include "ProductService.h"


void ServiceManager::appendService ( ServiceType type )
{
	// TODO:待更改为对应的构造函数创建
	switch (type) {
	case ServiceType::Auth:
	case ServiceType::Audit:
	case ServiceType::Inbound:
	case ServiceType::Outbound:
	case ServiceType::Product:
	case ServiceType::MasterData:
	case ServiceType::Inventory:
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