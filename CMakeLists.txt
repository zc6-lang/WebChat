cmake_minimum_required(VERSION 3.16)
project(WebChat VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ---- Build type ----
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra -Wno-unused-parameter -Wno-unused-variable)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-g -O0)
else()
    add_compile_options(-O2)
endif()

# ---- Paths ----
set(MUDUO_ROOT "/home/luobin/muduo" CACHE PATH "Path to muduo source root")
set(DEPS_ROOT "${CMAKE_SOURCE_DIR}/deps")

# ---- Include dirs ----
include_directories(
    ${CMAKE_SOURCE_DIR}/src
    ${MUDUO_ROOT}
    ${MUDUO_ROOT}/muduo
    ${DEPS_ROOT}/usr/include
    ${DEPS_ROOT}/usr/include/x86_64-linux-gnu
    ${DEPS_ROOT}/usr/include/mysql
    ${DEPS_ROOT}/usr/include/hiredis
    ${DEPS_ROOT}/jwt-cpp/include
)

# ---- Link dirs ----
link_directories(
    /usr/lib/x86_64-linux-gnu     # system OpenSSL dynamic libs FIRST
    ${MUDUO_ROOT}/build/lib
    ${DEPS_ROOT}/usr/lib/x86_64-linux-gnu
)

# ---- Find threads ----
find_package(Threads REQUIRED)

# ---- Sources ----
file(GLOB_RECURSE WEBCHAT_SOURCES CONFIGURE_DEPENDS
    "src/*.cpp"
)

# muduo HTTP 模块（默认不编译进 libmuduo_net.a，单独加入）
set(MUDUO_HTTP_SRCS
    ${MUDUO_ROOT}/muduo/net/http/HttpServer.cc
    ${MUDUO_ROOT}/muduo/net/http/HttpContext.cc
    ${MUDUO_ROOT}/muduo/net/http/HttpResponse.cc
)

# ---- Executable ----
add_executable(webchat_server ${WEBCHAT_SOURCES} ${MUDUO_HTTP_SRCS})

target_link_libraries(webchat_server PRIVATE
    muduo_net
    muduo_base
    muduo_protobuf_codec
    muduo_protorpc
    muduo_protorpc_wire
    mysqlclient
    hiredis
    hiredis_ssl
    ssl
    crypto
    Threads::Threads
    z
    zstd
    dl
)

target_compile_definitions(webchat_server PRIVATE
    WEBCHAT_VERSION="${PROJECT_VERSION}"
    WEBCHAT_ROOT="${CMAKE_SOURCE_DIR}"
)
