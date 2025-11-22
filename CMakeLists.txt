cmake_minimum_required(VERSION 3.16)
project(market_data_parser LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 編譯優化
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")

# 依賴
find_package(spdlog REQUIRED)
find_package(fmt REQUIRED)

# 頭文件目錄
include_directories(${PROJECT_SOURCE_DIR}/include)


# 源文件
set(SOURCES
    src/main.cpp
    src/network/udp_multicast_receiver.cpp
)

# 可執行文件
add_executable(${PROJECT_NAME} ${SOURCES})

# 鏈接庫
target_link_libraries(${PROJECT_NAME} PRIVATE
    spdlog::spdlog
    fmt::fmt
    pthread
)
