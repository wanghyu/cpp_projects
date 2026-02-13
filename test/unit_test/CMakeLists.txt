PROJECT(unit_test)

SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11 -pthread")


INCLUDE_DIRECTORIES(
        ${CMAKE_SOURCE_DIR}/deps/curl/7.75/include
        ${CMAKE_SOURCE_DIR}/deps/hiredis/1.3.0/include
        ${CMAKE_SOURCE_DIR}/deps/redisplusplus/1.3.15/include
        ${CMAKE_SOURCE_DIR}/internal/httpClient
        ${CMAKE_SOURCE_DIR}/internal/redisEngine
)

SET(EXECUTABLE_OUTPUT_PATH ${CMAKE_SOURCE_DIR}/out/debug/${PROJECT_NAME}/)

find_library(SSL NAMES ssl PATHS ${CMAKE_SOURCE_DIR}/deps/openssl/1.1.1w/lib NO_DEFAULT_PATH)
find_library(CRYPTO NAMES crypto PATHS ${CMAKE_SOURCE_DIR}/deps/openssl/1.1.1w/lib NO_DEFAULT_PATH)
find_library(CURL NAMES curl PATHS ${CMAKE_SOURCE_DIR}/deps/curl/7.75/lib NO_DEFAULT_PATH)
find_library(LIBHIREDIS NAMES libhiredis.a PATHS ${CMAKE_SOURCE_DIR}/deps/hiredis/1.3.0/lib NO_DEFAULT_PATH)
find_library(LIBHIREDISPP NAMES libredis++.a PATHS ${CMAKE_SOURCE_DIR}/deps/redisplusplus/1.3.15/lib NO_DEFAULT_PATH)

AUX_SOURCE_DIRECTORY(${CMAKE_SOURCE_DIR}/internal/parameter SRC_TRADINGDAY_UTIL)
AUX_SOURCE_DIRECTORY(${CMAKE_SOURCE_DIR}/internal/nacosManager SRC_NACOS)
AUX_SOURCE_DIRECTORY(${CMAKE_SOURCE_DIR}/internal/httpClient SRC_HTTPCLIENT)
AUX_SOURCE_DIRECTORY(${CMAKE_SOURCE_DIR}/internal/redisEngine SRC_REDIS)

add_executable(test_curl test_libcurl.cpp)
target_link_libraries(test_curl ${CURL} ${SSL})

add_executable(test_http_client test_http_client.cpp ${SRC_HTTPCLIENT})
target_link_libraries(test_http_client ${CURL} ${SSL})

add_executable(test_async_pool test_async_pool.cpp)

add_executable(test_redis test_redis.cpp ${SRC_REDIS} )
target_link_libraries(test_redis ${LIBHIREDISPP} ${LIBHIREDIS} pthread dl z)