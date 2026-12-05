#include "MySqlRepositoryFactory.h"
#include "MySqlAuditLogRepository.h"
#include "MySqlAuthRepository.h"
#include "MySqlInboundRepository.h"
#include "MySqlInventoryRepository.h"
#include "MySqlMasterDataRepository.h"
#include "MySqlOutboundRepository.h"
#include "MySqlProductRepository.h"

MySqlRepositoryFactory::MySqlRepositoryFactory ( Router& router )
	: m_router ( router ) {
}


IAuthRepository* MySqlRepositoryFactory::createAuthRepository () {
	return new MySqlAuthRepository ( m_router );
}

IInventoryRepository* MySqlRepositoryFactory::createInventoryRepository () {
	return new MySqlInventoryRepository ( m_router );
}

IInboundRepository* MySqlRepositoryFactory::createInboundRepository () {
	return new MySqlInboundRepository ( m_router );
}

IOutboundRepository* MySqlRepositoryFactory::createOutboundRepository () {
	return new MySqlOutboundRepository ( m_router );
}

IProductRepository* MySqlRepositoryFactory::createProductRepository () {
	return new MySqlProductRepository ( m_router );
}

IMasterDataRepository* MySqlRepositoryFactory::createMasterDataRepository () {
	return new MySqlMasterDataRepository ( m_router );
}

IAuditLogRepository* MySqlRepositoryFactory::createAuditLogRepository () {
	return new MySqlAuditLogRepository ( m_router );
}



