# 应用层：业务服务 + 会话/密码支持
qt_add_library(WmsApplication STATIC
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

    security/PasswordHasher.cpp
    security/PasswordHasher.h
    security/SessionManager.cpp
    security/SessionManager.h
)

target_include_directories(WmsApplication PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/services
    ${CMAKE_CURRENT_SOURCE_DIR}/security
)

target_link_libraries(WmsApplication PUBLIC
    WmsCore
    Qt6::Core
    Qt6::Network
)
