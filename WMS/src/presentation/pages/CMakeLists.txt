# PageNavigator
qt_add_library(WmsPageNavigator STATIC
    PageNavigator.cpp PageNavigator.h
    PageNavigator.ui
)

# LoginPage
qt_add_library(WmsLoginPage STATIC
    LoginPage.cpp LoginPage.h
    LoginPage.ui
)

# ProductPage
qt_add_library(WmsProductPage STATIC
    ProductPage.cpp ProductPage.h ProductPage.ui
)

# InboundPage
qt_add_library(WmsInboundPage STATIC
    InboundPage.cpp InboundPage.h InboundPage.ui
)

# OutboundPage
qt_add_library(WmsOutboundPage STATIC
    OutboundPage.cpp OutboundPage.h OutboundPage.ui
)

# InventoryPage
qt_add_library(WmsInventoryPage STATIC
    InventoryPage.cpp InventoryPage.h InventoryPage.ui
)
# AuditLogPage
qt_add_library(WmsAuditLogPage
STATIC
AuditLogPage.cpp
AuditLogPage.h
AuditLogPage.ui
)
# 总库
qt_add_library(WmsPages INTERFACE)

target_link_libraries(WmsPageNavigator PUBLIC Qt6::Widgets Qt6::Core)

target_link_libraries(WmsLoginPage PUBLIC
    Qt6::Widgets Qt6::Core
    WmsAuthServices
)
target_link_libraries(WmsProductPage PUBLIC
    Qt6::Widgets Qt6::Core
    WmsPageNavigator
    WmsProductServices
    WmsProductTableModel
    WmsProductEditDialog
    WmsDomain
    WmsMasterDataServices
)
target_link_libraries(WmsInboundPage PUBLIC
    Qt6::Widgets Qt6::Core
    WmsPageNavigator
    WmsProductServices
    WmsInboundServices
    WmsInboundTableModel
    WmsInboundEditDialog
    WmsInboundOrderDetailDialog
    WmsDomain
    WmsMasterDataServices
)
target_link_libraries(WmsOutboundPage PUBLIC
    Qt6::Widgets Qt6::Core
    WmsPageNavigator
    WmsProductServices
    WmsOutboundServices
    WmsOutboundTableModel
    WmsOutboundEditDialog
    WmsOutboundOrderDetailDialog
    WmsDomain
    WmsMasterDataServices
)
target_link_libraries(WmsInventoryPage PUBLIC
    Qt6::Widgets Qt6::Core
    WmsPageNavigator
    WmsInventoryServices
    WmsInventoryTableModel
    WmsInventoryMovementDetailDialog
    WmsMasterDataServices
)
target_link_libraries(WmsAuditLogPage PUBLIC Qt6::Core Qt6::Widgets
WmsPageNavigator
WmsAuditLogServices
WmsAuditLogTableModel
WmsAuditLogDetailDialog
WmsMasterDataServices
)

target_link_libraries(WmsPages
    INTERFACE
    WmsPageNavigator
    WmsLoginPage
    WmsProductPage
    WmsInboundPage
    WmsOutboundPage
    WmsInventoryPage
    WmsAuditLogPage
)
target_include_directories(WmsPageNavigator PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(WmsLoginPage PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src/infrastructure/config)
target_include_directories(WmsProductPage PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(WmsInboundPage PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(WmsOutboundPage PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(WmsInventoryPage PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(WmsAuditLogPage PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
