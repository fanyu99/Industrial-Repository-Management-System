#pragma once
#include "IRepositoryFactory.h"
#include "Router.h"
// 工厂
// 创建的对象指针所有权交给对应的Service，Service内部管理其生命周期
class MySqlRepositoryFactory : public IRepositoryFactory {
public:
	MySqlRepositoryFactory ( Router& router );
	~MySqlRepositoryFactory () = default;
	IAuthRepository* createAuthRepository () override;
	IInventoryRepository* createInventoryRepository () override;
	IInboundRepository* createInboundRepository () override;
	IOutboundRepository* createOutboundRepository () override;
	IProductRepository* createProductRepository () override;
	IMasterDataRepository* createMasterDataRepository () override;
	IAuditLogRepository* createAuditLogRepository () override;

private:
	Router& m_router; // 结果路由中间层
};