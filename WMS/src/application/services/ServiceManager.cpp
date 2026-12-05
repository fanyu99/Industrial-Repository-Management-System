#include "ServiceManager.h"
#include "Router.h"

ServiceManager::ServiceManager ( SessionManager& session, Router& router )
	: m_factory ( session, router ) {
	for (int i = 0; i < ServiceCount; ++i) {
		appendService ( static_cast<ServiceType> ( i ) );
	}
}

void ServiceManager::appendService ( ServiceType type )
{
	IService* service = m_factory.createService ( type );
	if (service == nullptr) {
		m_log.error ( QStringLiteral ( "appendService 失败: ServiceFactory 返回空指针, type=%1" )
		                  .arg ( static_cast<int> ( type ) ) );
	}
	m_services.emplace_back ( service );
}

IService* ServiceManager::getService ( ServiceType type ) const
{
	int index = getTypeIndex ( type );
	if (index >= 0 && index < m_services.size ()) {
		return m_services[index].get ();
	}
	return nullptr;
}

