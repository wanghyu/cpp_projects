PROJECT(unit_test)

SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11 -pthread")


INCLUDE_DIRECTORIES(
                    ${CMAKE_SOURCE_DIR}/deps/curl/7.75/include
        ${CMAKE_SOURCE_DIR}/internal/httpClient
                    )

SET(EXECUTABLE_OUTPUT_PATH ${CMAKE_SOURCE_DIR}/out/debug/${PROJECT_NAME}/)

find_library(SSL NAMES ssl PATHS ${CMAKE_SOURCE_DIR}/deps/openssl/1.1.1w/lib NO_DEFAULT_PATH)
find_library(CRYPTO NAMES crypto PATHS ${CMAKE_SOURCE_DIR}/deps/openssl/1.1.1w/lib NO_DEFAULT_PATH)
find_library(CURL NAMES curl PATHS ${CMAKE_SOURCE_DIR}/deps/curl/7.75/lib NO_DEFAULT_PATH)

AUX_SOURCE_DIRECTORY(${CMAKE_SOURCE_DIR}/internal/parameter SRC_TRADINGDAY_UTIL)
AUX_SOURCE_DIRECTORY(${CMAKE_SOURCE_DIR}/internal/nacosManager SRC_NACOS)
AUX_SOURCE_DIRECTORY(${CMAKE_SOURCE_DIR}/internal/httpClient SRC_HTTPCLIENT)

add_executable(test_curl test_libcurl.cpp)
target_link_libraries(test_curl ${CURL} ${SSL})

add_executable(test_http_client test_http_client.cpp ${SRC_HTTPCLIENT})
target_link_libraries(test_http_client ${CURL} ${SSL})

add_executable(test_async_pool test_async_pool.cpp)