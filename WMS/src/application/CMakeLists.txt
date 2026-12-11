# 应用层：业务服务 + 会话/密码支持
qt_add_library(WmsApplication STATIC
    # config
    config/ConfigManager.cpp
    config/ConfigManager.h
    config/DatabaseConfigLoader.cpp
    config/DatabaseConfigLoader.h
    config/IniHelper.cpp
    config/IniHelper.h
    config/LoginConfigLoader.cpp
    config/LoginConfigLoader.h
    # services
    services/IService.h
    services/ServiceManager.h
    services/ServiceManager.cpp
    services/ServiceFactory.h
    services/ServiceFactory.cpp
    services/AuditLogService.cpp
    services/AuditLogService.h
    services/AuthServices.cpp
    services/AuthServices.h
    services/InboundService.cpp
    services/InboundService.h
    services/InventoryService.cpp
    services/InventoryService.h
    services/MasterDataService.cpp
    services/MasterDataService.h
    services/OutboundService.cpp
    services/OutboundService.h
    services/ProductService.cpp
    services/ProductService.h
    # security
    security/PasswordHasher.cpp
    security/PasswordHasher.h
    security/SessionManager.cpp
    security/SessionManager.h
)

target_include_directories(WmsApplication PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/config
    ${CMAKE_CURRENT_SOURCE_DIR}/services
    ${CMAKE_CURRENT_SOURCE_DIR}/security
)

target_link_libraries(WmsApplication PUBLIC
    WmsInfrastructure
    WmsCore
    Qt6::Core
    Qt6::Network
    Qt6::Widgets
)
