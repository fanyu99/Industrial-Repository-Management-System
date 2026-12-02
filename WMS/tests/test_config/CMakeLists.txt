qt_add_executable(test_configmanager
    test_config_manager.cpp
)
target_link_libraries(test_configmanager PRIVATE 
Qt6::Test Qt6::Core
WmsCore
)

add_test(NAME test_configmanager COMMAND test_configmanager)
