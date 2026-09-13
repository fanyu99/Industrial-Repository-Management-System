# OptionLoadTracker 公共刷新状态类型
qt_add_library(WmsOptionLoadTracker INTERFACE
    OptionLoadTracker.h
)

# ProductEditDialog
qt_add_library(WmsProductEditDialog STATIC
    ProductEditDialog.cpp ProductEditDialog.h
    ProductEditDialog.ui
)

# InboundEditDialog
qt_add_library(WmsInboundEditDialog STATIC
    InboundEditDialog.cpp InboundEditDialog.h
    InboundEditDialog.ui
    AuditLogDetailDialog.h AuditLogDetailDialog.cpp
)

# InboundOrderDetailDialog
qt_add_library(WmsInboundOrderDetailDialog STATIC
    InboundOrderDetailDialog.cpp InboundOrderDetailDialog.h
    InboundOrderDetailDialog.ui
)

# OutboundEditDialog
qt_add_library(WmsOutboundEditDialog STATIC
    OutboundEditDialog.cpp OutboundEditDialog.h
    OutboundEditDialog.ui
)

# OutboundOrderDetailDialog
qt_add_library(WmsOutboundOrderDetailDialog STATIC
    OutboundOrderDetailDialog.cpp OutboundOrderDetailDialog.h
    OutboundOrderDetailDialog.ui
)

# InventoryMovementDetailDialog
qt_add_library(WmsInventoryMovementDetailDialog STATIC
    InventoryMovementDetailDialog.cpp InventoryMovementDetailDialog.h
    InventoryMovementDetailDialog.ui
)
# AuditLogDetailDialog
qt_add_library(WmsAuditLogDetailDialog STATIC AuditLogDetailDialog.cpp AuditLogDetailDialog.h
AuditLogDetailDialog.ui

)
# 总库
qt_add_library(WmsDialogs INTERFACE)

target_link_libraries(WmsProductEditDialog PUBLIC
    Qt6::Widgets
    WmsDto WmsDomain
)

target_link_libraries(WmsInboundEditDialog PUBLIC
    Qt6::Widgets WmsDto
    WmsDomain
    WmsOptionLoadTracker
)
target_link_libraries(
    WmsInboundOrderDetailDialog PUBLIC
    WmsDomain
    WmsDto
    Qt6::Widgets
)

target_link_libraries(WmsOutboundEditDialog PUBLIC
    Qt6::Widgets WmsDto
    WmsDomain
    WmsOptionLoadTracker
)
target_link_libraries(
    WmsOutboundOrderDetailDialog PUBLIC
    WmsDomain
    WmsDto
    Qt6::Widgets
)

target_link_libraries(
    WmsInventoryMovementDetailDialog PUBLIC
    WmsDto
    Qt6::Widgets
)
target_link_libraries(
    WmsAuditLogDetailDialog
    PUBLIC 
WmsDto
    Qt6::Widgets
)
target_link_libraries(WmsDialogs
    INTERFACE
    WmsProductEditDialog
    WmsInboundEditDialog
    WmsInboundOrderDetailDialog
    WmsOutboundEditDialog
    WmsOutboundOrderDetailDialog
    WmsInventoryMovementDetailDialog
    WmsAuditLogDetailDialog
    WmsOptionLoadTracker
)
target_include_directories(WmsOptionLoadTracker INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(WmsProductEditDialog PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(WmsInboundOrderDetailDialog PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(WmsInboundEditDialog PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(WmsOutboundEditDialog PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(WmsOutboundOrderDetailDialog PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(WmsInventoryMovementDetailDialog PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(WmsAuditLogDetailDialog PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
