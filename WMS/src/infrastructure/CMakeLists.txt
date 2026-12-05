# 基础设施层：数据库、仓库实现、日志
qt_add_library(WmsInfrastructure STATIC
    database/DatabaseExecutor.cpp
    database/DatabaseExecutor.h
    database/DatabaseWorker.cpp
    database/DatabaseWorker.h
    database/Router.h
    database/Router.cpp

    repositories/MySqlAuditLogRepository.cpp
    repositories/MySqlAuditLogRepository.h
    repositories/MySqlAuthRepository.cpp
    repositories/MySqlAuthRepository.h
    repositories/MySqlInboundRepository.cpp
    repositories/MySqlInboundRepository.h
    repositories/MySqlInventoryRepository.cpp
    repositories/MySqlInventoryRepository.h
    repositories/MySqlMasterDataRepository.cpp
    repositories/MySqlMasterDataRepository.h
    repositories/MySqlOutboundRepository.cpp
    repositories/MySqlOutboundRepository.h
    repositories/MySqlProductRepository.cpp
    repositories/MySqlProductRepository.h

    repositories/MySqlRepositoryFactory.h
    repositories/MySqlRepositoryFactory.cpp

    Logger/Logger.h
    Logger/Logger.cpp
)

target_include_directories(WmsInfrastructure PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/database
    ${CMAKE_CURRENT_SOURCE_DIR}/repositories
    ${CMAKE_CURRENT_SOURCE_DIR}/Logger
)

target_link_libraries(WmsInfrastructure PUBLIC
    WmsCore
    Qt6::Core
    Qt6::Sql
)
