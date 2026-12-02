qt_add_executable(test_masterdata test_masterdata.cpp)
target_link_libraries(test_masterdata PRIVATE
    Qt6::Test
    Qt6::Core
    Qt6::Sql
    WmsMasterDataRepository
    WmsDatabase
    WmsMasterDataServices
    WmsConfigManager
)
target_include_directories(test_masterdata PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/application/services
    ${CMAKE_SOURCE_DIR}/src/application/dto
    ${CMAKE_SOURCE_DIR}/src/application/errors
    ${CMAKE_SOURCE_DIR}/src/domain/auth
    ${CMAKE_SOURCE_DIR}/src/infrastructure/repositories
    ${CMAKE_SOURCE_DIR}/src/infrastructure/database
    ${CMAKE_SOURCE_DIR}/src/infrastructure/config
    ${CMAKE_SOURCE_DIR}/src/infrastructure/security
)
add_test(NAME test_masterdata COMMAND test_masterdata)