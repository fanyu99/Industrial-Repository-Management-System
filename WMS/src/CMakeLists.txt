# WMS 应用入口
add_subdirectory(core)
add_subdirectory(infrastructure)
add_subdirectory(application)
add_subdirectory(presentation)

qt_add_executable(WmsApp
    main.cpp
)

target_link_libraries(WmsApp PRIVATE
    WmsPresentation
    WmsApplication
    WmsInfrastructure
)
