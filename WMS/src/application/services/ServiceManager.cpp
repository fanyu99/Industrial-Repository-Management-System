#include "ServiceManager.h"
#include "DatabaseExecutor.h"

ServiceManager::ServiceManager ( SessionManager& session, DatabaseExecutor& executor )
	: m_factory ( session, executor ) {
	for (int i = 0; i < ServiceCount; ++i) {
		appendService ( static_cast<ServiceType> ( i ) );
	}
}

void ServiceManager::appendService ( ServiceType type )
{
	m_services.emplace_back ( m_factory.createService ( type ) );
}

IService* ServiceManager::getService ( ServiceType type ) const
{
	int index = getTypeIndex ( type );
	if (index >= 0 && index < m_services.size ()) {
		return m_services[index].get ();
	}
	return nullptr;
}

