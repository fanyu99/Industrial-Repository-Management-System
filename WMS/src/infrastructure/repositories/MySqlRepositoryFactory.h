#pragma once
#include "IRepositoryFactory.h"
#include "DatabaseExecutor.h"
// 工厂
class MySqlRepositoryFactory : public IRepositoryFactory {
public:
	MySqlRepositoryFactory ( DatabaseExecutor& dbExecutor );
	~MySqlRepositoryFactory () = default;
	IAuthRepository* createAuthRepository () override;
	IInventoryRepository* createInventoryRepository () override;
	IInboundRepository* createInboundRepository () override;
	IOutboundRepository* createOutboundRepository () override;
	IProductRepository* createProductRepository () override;
	IMasterDataRepository* createMasterDataRepository () override;
	IAuditLogRepository* createAuditLogRepository () override;

private:
	DatabaseExecutor& m_dbExecutor; // 任务执行器
};