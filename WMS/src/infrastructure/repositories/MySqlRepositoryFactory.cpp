#include "MySqlRepositoryFactory.h"
#include "MySqlAuditLogRepository.h"
#include "MySqlAuthRepository.h"
#include "MySqlInboundRepository.h"
#include "MySqlInventoryRepository.h"
#include "MySqlMasterDataRepository.h"
#include "MySqlOutboundRepository.h"
#include "MySqlProductRepository.h"

MySqlRepositoryFactory::MySqlRepositoryFactory ( DatabaseExecutor& dbExecutor )
	: m_dbExecutor ( dbExecutor ) {
}


IAuthRepository* MySqlRepositoryFactory::createAuthRepository () {
	return new MySqlAuthRepository ( m_dbExecutor );
}

IInventoryRepository* MySqlRepositoryFactory::createInventoryRepository () {
	return new MySqlInventoryRepository ( m_dbExecutor );
}

IInboundRepository* MySqlRepositoryFactory::createInboundRepository () {
	return new MySqlInboundRepository ( m_dbExecutor );
}

IOutboundRepository* MySqlRepositoryFactory::createOutboundRepository () {
	return new MySqlOutboundRepository ( m_dbExecutor );
}

IProductRepository* MySqlRepositoryFactory::createProductRepository () {
	return new MySqlProductRepository ( m_dbExecutor );
}

IMasterDataRepository* MySqlRepositoryFactory::createMasterDataRepository () {
	return new MySqlMasterDataRepository ( m_dbExecutor );
}

IAuditLogRepository* MySqlRepositoryFactory::createAuditLogRepository () {
	return new MySqlAuditLogRepository ( m_dbExecutor );
}



