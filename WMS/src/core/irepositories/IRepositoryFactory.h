#pragma once
#include "IAuditLogRepository.h"
#include "IAuthRepository.h"
#include "IInboundRepository.h"
#include "IInventoryRepository.h"
#include "IOutboundRepository.h"
#include "IProductRepository.h"
#include "IMasterDataRepository.h"
#include <memory>
// Repository统一的抽象创建工厂接口
class IRepositoryFactory {
public:
	virtual ~IRepositoryFactory () = default;
	virtual IAuthRepository* createAuthRepository () = 0;
	virtual IInventoryRepository* createInventoryRepository () = 0;
	virtual  IInboundRepository* createInboundRepository () = 0;
	virtual IOutboundRepository* createOutboundRepository () = 0;
	virtual IProductRepository* createProductRepository () = 0;
	virtual IMasterDataRepository* createMasterDataRepository () = 0;
	virtual IAuditLogRepository* createAuditLogRepository () = 0;

protected:
	IRepositoryFactory () = default;
};
using IRepositoryFactoryPtr = std::unique_ptr<IRepositoryFactory>;