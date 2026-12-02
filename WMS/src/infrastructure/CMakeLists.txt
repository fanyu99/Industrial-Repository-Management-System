# 基础设施层：配置、数据库、仓库实现
qt_add_library(WmsInfrastructure STATIC
    config/ConfigManager.cpp
    config/ConfigManager.h
    config/DatabaseConfigLoader.cpp
    config/DatabaseConfigLoader.h
    config/IniHelper.cpp
    config/IniHelper.h
    config/LoginConfigLoader.cpp
    config/LoginConfigLoader.h

    database/DatabaseExecutor.cpp
    database/DatabaseExecutor.h
    database/DatabaseTypes.h
    database/DatabaseWorker.cpp
    database/DatabaseWorker.h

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
)

target_include_directories(WmsInfrastructure PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/config
    ${CMAKE_CURRENT_SOURCE_DIR}/database
    ${CMAKE_CURRENT_SOURCE_DIR}/repositories
)

target_link_libraries(WmsInfrastructure PUBLIC
    WmsCore
    Qt6::Core
    Qt6::Sql
)
