add_executable(test_presentation_models
    test_presentation_models.cpp
)
add_executable(test_presentation_dialogs test_presentation_dialogs.cpp)
add_executable(test_presentation_pages test_presentation_pages.cpp)
add_executable(mysql_test_productpage MySQL_test_productpage.cpp)
add_executable(mysql_test_inboundpage MySQL_test_inboundpage.cpp)
add_executable(mysql_test_outboundpage MySQL_test_outboundpage.cpp)
add_executable(mysql_test_loginpage MySQL_test_loginpage.cpp)

target_link_libraries(test_presentation_models PRIVATE
    Qt6::Test Qt6::Core
    WmsModels
    WmsInboundRepository
    WmsInboundServices
    WmsOutboundRepository
    WmsOutboundServices
    WmsDatabase
    WmsConfigManager
)
target_link_libraries(test_presentation_dialogs PRIVATE
    Qt6::Test Qt6::Core Qt6::Widgets
    WmsDialogs WmsModels
    WmsMasterDataRepository
    WmsMasterDataServices
    WmsOutboundServices
    WmsDatabase
    WmsConfigManager
)
target_link_libraries(test_presentation_pages PRIVATE
    WmsPages WmsDialogs WmsModels
    WmsMasterDataRepository WmsMasterDataServices
    WmsOutboundRepository WmsOutboundServices
    WmsInboundRepository WmsInboundServices
    WmsProductRepository WmsProductServices
    WmsDatabase WmsConfigManager
    Qt6::Test Qt6::Core Qt6::Widgets
)
target_link_libraries(
    mysql_test_productpage PRIVATE
    Qt6::Test Qt6::Core Qt6::Sql Qt6::Widgets
    WmsModels WmsPages WmsProductRepository WmsMasterDataRepository
    WmsMasterDataServices WmsDatabase WmsConfigManager
)
target_link_libraries(
    mysql_test_inboundpage PRIVATE
    Qt6::Test Qt6::Core Qt6::Sql Qt6::Widgets
    WmsPages WmsInboundRepository WmsProductRepository WmsMasterDataRepository
    WmsMasterDataServices WmsDatabase WmsConfigManager
)
target_link_libraries(
    mysql_test_outboundpage PRIVATE
    Qt6::Test Qt6::Core Qt6::Sql Qt6::Widgets
    WmsPages WmsOutboundRepository WmsProductRepository WmsProductServices
    WmsMasterDataRepository WmsMasterDataServices WmsDatabase WmsConfigManager
)
target_link_libraries(
    mysql_test_loginpage PRIVATE
    Qt6::Test Qt6::Core Qt6::Sql Qt6::Widgets
    WmsLoginPage WmsAuthRepository WmsAuthServices WmsSecurity
    WmsDatabase WmsConfigManager
)

add_test(NAME test_presentation_models COMMAND test_presentation_models)
add_test(NAME test_presentation_dialogs COMMAND test_presentation_dialogs)
add_test(NAME test_presentation_pages COMMAND test_presentation_pages)
add_test(NAME mysql_test_productpage COMMAND mysql_test_productpage)
add_test(NAME mysql_test_inboundpage COMMAND mysql_test_inboundpage)
add_test(NAME mysql_test_outboundpage COMMAND mysql_test_outboundpage)
add_test(NAME mysql_test_loginpage COMMAND mysql_test_loginpage)