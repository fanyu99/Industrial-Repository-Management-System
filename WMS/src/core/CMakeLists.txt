# WMS 核心：纯数据类型 + 仓库抽象接口
qt_add_library(WmsCore INTERFACE
    types/AppError.h
    types/AuditLogDto.h
    types/DatabaseTypes.h
    types/AuthCredentialRecord.h
    types/AuthenticatedUser.h
    types/InboundDto.h
    types/InboundOrder.h
    types/InventoryDto.h
    types/LoginConfig.h
    types/LoginDto.h
    types/MasterDataDto.h
    types/OutboundDto.h
    types/OutboundOrder.h
    types/PageDto.h
    types/PasswordHashTypes.h
    types/Permission.h
    types/ProductDto.h
    types/Role.h
    types/product.h

    irepositories/FakeAuthRepository.h
    irepositories/FakeInboundRepository.h
    irepositories/FakeOutboundRepository.h
    irepositories/FakeProductRepository.h
    irepositories/IAuditLogRepository.h
    irepositories/IAuthRepository.h
    irepositories/IInboundRepository.h
    irepositories/IInventoryRepository.h
    irepositories/IMasterDataRepository.h
    irepositories/IOutboundRepository.h
    irepositories/IProductRepository.h
    irepositories/IRepositoryFactory.h
)

target_include_directories(WmsCore INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/types
    ${CMAKE_CURRENT_SOURCE_DIR}/irepositories
)

target_link_libraries(WmsCore INTERFACE
    Qt6::Core
)
