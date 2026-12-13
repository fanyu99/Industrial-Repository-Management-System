# 表现层：主窗口、页面、模型、对话框
qt_add_library(WmsPresentation STATIC
    Mainwindow.cpp
    Mainwindow.h
    Mainwindow.ui

    dialogs/AuditLogDetailDialog.cpp
    dialogs/AuditLogDetailDialog.h
    dialogs/AuditLogDetailDialog.ui
    dialogs/InboundEditDialog.cpp
    dialogs/InboundEditDialog.h
    dialogs/InboundEditDialog.ui
    dialogs/InboundOrderDetailDialog.cpp
    dialogs/InboundOrderDetailDialog.h
    dialogs/InboundOrderDetailDialog.ui
    dialogs/InventoryMovementDetailDialog.cpp
    dialogs/InventoryMovementDetailDialog.h
    dialogs/InventoryMovementDetailDialog.ui
    dialogs/OptionLoadTracker.h
    dialogs/OutboundEditDialog.cpp
    dialogs/OutboundEditDialog.h
    dialogs/OutboundEditDialog.ui
    dialogs/OutboundOrderDetailDialog.cpp
    dialogs/OutboundOrderDetailDialog.h
    dialogs/OutboundOrderDetailDialog.ui
    dialogs/ProductEditDialog.cpp
    dialogs/ProductEditDialog.h
    dialogs/ProductEditDialog.ui

    models/AuditLogTableModel.cpp
    models/AuditLogTableModel.h
    models/InboundTableModel.cpp
    models/InboundTableModel.h
    models/InventoryTableModel.cpp
    models/InventoryTableModel.h
    models/OutboundTableModel.cpp
    models/OutboundTableModel.h
    models/PagedWindowCache.h
    models/ProductTableModel.cpp
    models/ProductTableModel.h

    pages/AuditLogPage.cpp
    pages/AuditLogPage.h
    pages/AuditLogPage.ui
    pages/InboundPage.cpp
    pages/InboundPage.h
    pages/InboundPage.ui
    pages/InventoryPage.cpp
    pages/InventoryPage.h
    pages/InventoryPage.ui
    pages/LoginPage.cpp
    pages/LoginPage.h
    pages/LoginPage.ui
    pages/OutboundPage.cpp
    pages/OutboundPage.h
    pages/OutboundPage.ui
    pages/PageNavigator.cpp
    pages/PageNavigator.h
    pages/PageNavigator.ui
    pages/ProductPage.cpp
    pages/ProductPage.h
    pages/ProductPage.ui
)

target_include_directories(WmsPresentation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/dialogs
    ${CMAKE_CURRENT_SOURCE_DIR}/models
    ${CMAKE_CURRENT_SOURCE_DIR}/pages
)

target_link_libraries(WmsPresentation PUBLIC
    WmsApplication
    WmsCore
    Qt6::Widgets
    Qt6::Core
)
