qt_add_executable(
    test_product
    test_product.cpp
)
target_link_libraries(test_product PUBLIC
    WmsCore
    WmsDomain
    WmsProductServices
    WmsAuthServices
    Qt6::Test Qt6::Core Qt6::Sql
)
add_test(NAME test_product COMMAND test_product)