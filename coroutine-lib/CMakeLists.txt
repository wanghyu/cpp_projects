# CMake minimum version
cmake_minimum_required(VERSION 3.10)

# Project name
project(coroutine-lib)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Include directories
include_directories(include)

# Source files
#file(GLOB SRC_FILES "src/*.cpp")
#file(GLOB TEST_FILES "tests/*.cpp")

add_subdirectory(tests)
add_subdirectory(2fiber)
add_subdirectory(3scheduler)