qt_add_library(
    WmsMainWindow STATIC 
    Mainwindow.cpp
    Mainwindow.h
    Mainwindow.ui
)
set(CMAKE_AUTOUIC ON)

add_subdirectory(models)
add_subdirectory(pages)
add_subdirectory(dialogs)
target_link_libraries(WmsMainWindow PUBLIC
WmsModels
WmsPages
WmsDialogs
)
target_include_directories(
    WmsMainWindow
    PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR}
)
