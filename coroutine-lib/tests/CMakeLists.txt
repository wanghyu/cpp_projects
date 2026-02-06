# CMake minimum version
cmake_minimum_required(VERSION 3.10)

# Project name
project(coroutine-test)

# Set C++ standard
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED True)



# Source files
#file(GLOB SRC_FILES "src/*.cpp")
#file(GLOB TEST_FILES "tests/*.cpp")

add_executable(ucontext-test ucontext-test.cpp)
add_executable(ucontext-test2 ucontext-test2.cpp)
add_executable(ucontext-test3 ucontext-testt3.cpp)