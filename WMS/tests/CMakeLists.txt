enable_testing()

# ---- Core / Application ----
qt_add_executable(test_auth test_auth/test_auth.cpp)
target_link_libraries(test_auth PRIVATE
    WmsApplication
    WmsCore
    Qt6::Test
    Qt6::Core
)
add_test(NAME test_auth COMMAND test_auth)

qt_add_executable(test_security test_security/test_security.cpp)
target_link_libraries(test_security PRIVATE
    WmsApplication
    WmsCore
    Qt6::Test
    Qt6::Core
    Qt6::Network
)
add_test(NAME test_security COMMAND test_security)

qt_add_executable(test_product test_product/test_product.cpp)
target_link_libraries(test_product PRIVATE
    WmsApplication
    WmsCore
    Qt6::Test
    Qt6::Core
)
add_test(NAME test_product COMMAND test_product)

# ---- Infrastructure ----
qt_add_executable(test_database_transaction test_database/test_database_transaction.cpp)
target_link_libraries(test_database_transaction PRIVATE
    WmsInfrastructure
    Qt6::Test
    Qt6::Core
)
add_test(NAME test_database_transaction COMMAND test_database_transaction)

qt_add_executable(test_configmanager test_config/test_config_manager.cpp)
target_link_libraries(test_configmanager PRIVATE
    WmsApplication
    WmsCore
    Qt6::Test
    Qt6::Core
)
add_test(NAME test_configmanager COMMAND test_configmanager)

qt_add_executable(test_masterdata test_masterdata/test_masterdata.cpp)
target_link_libraries(test_masterdata PRIVATE
    WmsInfrastructure
    WmsApplication
    WmsCore
    Qt6::Test
    Qt6::Core
    Qt6::Sql
)
add_test(NAME test_masterdata COMMAND test_masterdata)

# ---- Inbound / Outbound ----
qt_add_executable(test_inbound test_inbound/test_inbound.cpp)
target_link_libraries(test_inbound PRIVATE
    WmsApplication
    WmsCore
    Qt6::Test
    Qt6::Core
)
add_test(NAME test_inbound COMMAND test_inbound)

qt_add_executable(test_mysql_inbound_repository test_inbound/test_mysql_inbound_repository.cpp)
target_link_libraries(test_mysql_inbound_repository PRIVATE
    WmsInfrastructure
    WmsApplication
    WmsCore
    Qt6::Test
    Qt6::Core
    Qt6::Sql
)
add_test(NAME test_mysql_inbound_repository COMMAND test_mysql_inbound_repository)

qt_add_executable(test_outbound test_outbound/test_outbound.cpp)
target_link_libraries(test_outbound PRIVATE
    WmsApplication
    WmsCore
    Qt6::Test
    Qt6::Core
)
add_test(NAME test_outbound COMMAND test_outbound)

qt_add_executable(test_mysql_outbound_repository test_outbound/test_mysql_outbound_repository.cpp)
target_link_libraries(test_mysql_outbound_repository PRIVATE
    WmsInfrastructure
    WmsApplication
    WmsCore
    Qt6::Test
    Qt6::Core
    Qt6::Sql
)
add_test(NAME test_mysql_outbound_repository COMMAND test_mysql_outbound_repository)

# ---- Presentation ----
set(WMS_PRESENTATION_TEST_LIBS
    WmsPresentation
    WmsInfrastructure
    WmsApplication
    WmsCore
    Qt6::Test
    Qt6::Core
    Qt6::Widgets
)

qt_add_executable(test_presentation_models test_presentation/test_presentation_models.cpp)
target_link_libraries(test_presentation_models PRIVATE ${WMS_PRESENTATION_TEST_LIBS})
add_test(NAME test_presentation_models COMMAND test_presentation_models)

qt_add_executable(test_presentation_dialogs test_presentation/test_presentation_dialogs.cpp)
target_link_libraries(test_presentation_dialogs PRIVATE ${WMS_PRESENTATION_TEST_LIBS})
add_test(NAME test_presentation_dialogs COMMAND test_presentation_dialogs)

qt_add_executable(test_presentation_pages test_presentation/test_presentation_pages.cpp)
target_link_libraries(test_presentation_pages PRIVATE ${WMS_PRESENTATION_TEST_LIBS})
add_test(NAME test_presentation_pages COMMAND test_presentation_pages)

set(WMS_MYSQL_PAGE_TEST_LIBS
    ${WMS_PRESENTATION_TEST_LIBS}
    Qt6::Sql
)

qt_add_executable(mysql_test_productpage test_presentation/MySQL_test_productpage.cpp)
target_link_libraries(mysql_test_productpage PRIVATE ${WMS_MYSQL_PAGE_TEST_LIBS})
add_test(NAME mysql_test_productpage COMMAND mysql_test_productpage)

qt_add_executable(mysql_test_inboundpage test_presentation/MySQL_test_inboundpage.cpp)
target_link_libraries(mysql_test_inboundpage PRIVATE ${WMS_MYSQL_PAGE_TEST_LIBS})
add_test(NAME mysql_test_inboundpage COMMAND mysql_test_inboundpage)

qt_add_executable(mysql_test_outboundpage test_presentation/MySQL_test_outboundpage.cpp)
target_link_libraries(mysql_test_outboundpage PRIVATE ${WMS_MYSQL_PAGE_TEST_LIBS})
add_test(NAME mysql_test_outboundpage COMMAND mysql_test_outboundpage)

qt_add_executable(mysql_test_loginpage test_presentation/MySQL_test_loginpage.cpp)
target_link_libraries(mysql_test_loginpage PRIVATE ${WMS_MYSQL_PAGE_TEST_LIBS})
add_test(NAME mysql_test_loginpage COMMAND mysql_test_loginpage)
