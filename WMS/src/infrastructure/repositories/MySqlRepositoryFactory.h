#pragma once
#include "IRepositoryFactory.h"
#include "DatabaseExecutor.h"
// 工厂
// 创建的对象指针所有权交给对应的Service，Service内部管理其生命周期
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