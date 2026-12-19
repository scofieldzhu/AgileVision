cmake_minimum_required(VERSION 3.21)

project(AgileVisionInstallConsumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(AgileVision CONFIG REQUIRED)

add_executable(agv_install_consumer main.cpp)
target_link_libraries(agv_install_consumer PRIVATE AgileVision::agile_vision.core)
