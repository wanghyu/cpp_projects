# CMake minimum version
cmake_minimum_required(VERSION 3.10)

# Project name
project(2fiber)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

add_executable(2fiber test.cpp fiber.cpp)