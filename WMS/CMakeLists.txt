# WMS顶层 WMS
cmake_minimum_required(VERSION 3.16)
project(WMS
    VERSION 0.1.0
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON )
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Sql Widgets Test )
find_package(Qt6 OPTIONAL_COMPONENTS Graphs)
qt_standard_project_setup()

add_subdirectory(src)

# 启用CTest测试(必须在顶层进行调用)
option(WMS_ENABLE_TEST "是否开始测试")
set(WMS_ENABLE_TEST ON)
if(WMS_ENABLE_TEST)
  message(STATUS "开启测试")
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    message(STATUS "成功找到测试目录：${CMAKE_CURRENT_SOURCE_DIR}/tests")
    add_subdirectory(tests)
  else()
    message(STATUS "未能找到测试目录！")
    return()
  endif()
  enable_testing()
 else()
    message(STATUS "禁用测试")
endif()

