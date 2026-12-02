qt_add_executable(test_outbound test_outbound.cpp)
target_link_libraries(test_outbound PRIVATE
    Qt6::Test
    Qt6::Core
    WmsOutboundServices
)
target_include_directories(test_outbound PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/application/services
    ${CMAKE_SOURCE_DIR}/src/application/dto
    ${CMAKE_SOURCE_DIR}/src/application/errors
    ${CMAKE_SOURCE_DIR}/src/domain/auth
    ${CMAKE_SOURCE_DIR}/src/domain/outbound
)
add_test(NAME test_outbound COMMAND test_outbound)

qt_add_executable(test_mysql_outbound_repository test_mysql_outbound_repository.cpp)
target_link_libraries(test_mysql_outbound_repository PRIVATE
    Qt6::Test
    Qt6::Core
    Qt6::Sql
    WmsOutboundRepository
    WmsDatabase
    WmsOutboundServices
    WmsConfigManager
)
target_include_directories(test_mysql_outbound_repository PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/application/services
    ${CMAKE_SOURCE_DIR}/src/application/dto
    ${CMAKE_SOURCE_DIR}/src/application/errors
    ${CMAKE_SOURCE_DIR}/src/domain/auth
    ${CMAKE_SOURCE_DIR}/src/domain/outbound
    ${CMAKE_SOURCE_DIR}/src/infrastructure/repositories
    ${CMAKE_SOURCE_DIR}/src/infrastructure/database
    ${CMAKE_SOURCE_DIR}/src/infrastructure/config
    ${CMAKE_SOURCE_DIR}/src/infrastructure/security
)
add_test(NAME test_mysql_outbound_repository COMMAND test_mysql_outbound_repository)