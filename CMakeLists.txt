cmake_minimum_required(VERSION 4.2)
project(tree)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenCV REQUIRED COMPONENTS core imgcodecs)
add_executable(tree main.cpp)
target_include_directories(tree PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(tree PRIVATE ${OpenCV_LIBS})
