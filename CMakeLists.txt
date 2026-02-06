# CMake minimum version
cmake_minimum_required(VERSION 3.10)

# Project name
project(cpp_projects)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
SET(PROJECT_ROOT ${CMAKE_SOURCE_DIR})

SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -rdynamic -fPIC -Wall -Wno-attributes -Wno-unused-function")

IF (CMAKE_BUILD_TYPE STREQUAL "Release")
    SET(EXECUTABLE_OUTPUT_PATH ${PROJECT_ROOT}/out/${PROJECT_NAME}/)
    SET(LIBRARY_OUTPUT_PATH ${PROJECT_ROOT}/out/${PROJECT_NAME}/)
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2")
    MESSAGE("-- BuildType:          Release")
ELSE ()
    ADD_DEFINITIONS(-DDEBUG)
    SET(EXECUTABLE_OUTPUT_PATH ${PROJECT_ROOT}/out/debug/${PROJECT_NAME}/)
    SET(LIBRARY_OUTPUT_PATH ${PROJECT_ROOT}/out/debug/${PROJECT_NAME}/)
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O0 -g -ggdb")
    MESSAGE("-- BuildType:          Debug")
ENDIF ()

add_subdirectory(memory_pool/v1)
add_subdirectory(memory_pool/v3)

add_subdirectory(coroutine-lib)
add_subdirectory(test)