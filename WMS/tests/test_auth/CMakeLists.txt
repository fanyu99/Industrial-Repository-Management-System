qt_add_executable(test_auth test_auth.cpp)
target_link_libraries(test_auth PRIVATE
    Qt6::Test Qt6::Core
    WmsAuthServices
    WmsDomain
    WmsSecurity
)
add_test(NAME test_auth COMMAND test_auth)
