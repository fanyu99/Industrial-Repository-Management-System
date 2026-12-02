qt_add_executable(test_inbound test_inbound.cpp)
target_link_libraries(test_inbound PRIVATE
    Qt6::Test
    Qt6::Core
    WmsInboundServices
)
target_include_directories(test_inbound PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/application/services
    ${CMAKE_SOURCE_DIR}/src/application/dto
    ${CMAKE_SOURCE_DIR}/src/application/errors
    ${CMAKE_SOURCE_DIR}/src/domain/auth
    ${CMAKE_SOURCE_DIR}/src/domain/inbound
)
add_test(NAME test_inbound COMMAND test_inbound)

qt_add_executable(test_mysql_inbound_repository test_mysql_inbound_repository.cpp)
target_link_libraries(test_mysql_inbound_repository PRIVATE
    Qt6::Test
    Qt6::Core
    Qt6::Sql
    WmsInboundRepository
    WmsDatabase
    WmsInboundServices
    WmsConfigManager
)
target_include_directories(test_mysql_inbound_repository PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/application/services
    ${CMAKE_SOURCE_DIR}/src/application/dto
    ${CMAKE_SOURCE_DIR}/src/application/errors
    ${CMAKE_SOURCE_DIR}/src/domain/auth
    ${CMAKE_SOURCE_DIR}/src/domain/inbound
    ${CMAKE_SOURCE_DIR}/src/infrastructure/repositories
    ${CMAKE_SOURCE_DIR}/src/infrastructure/database
    ${CMAKE_SOURCE_DIR}/src/infrastructure/config
    ${CMAKE_SOURCE_DIR}/src/infrastructure/security
)
add_test(NAME test_mysql_inbound_repository COMMAND test_mysql_inbound_repository)