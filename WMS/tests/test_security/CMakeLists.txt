qt_add_executable(test_security test_security.cpp)
target_link_libraries(test_security PRIVATE WmsSecurity WmsDomain Qt6::Test Qt6::Core Qt6::Network)
add_test(NAME test_security COMMAND test_security)