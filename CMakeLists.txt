cmake_minimum_required(VERSION 3.16)
project(market_data_parser LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 編譯優化
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")

# 依賴
find_package(spdlog REQUIRED)
find_package(fmt REQUIRED)
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
)
FetchContent_MakeAvailable(googletest)

# 頭文件目錄
include_directories(${PROJECT_SOURCE_DIR}/include)


# 源文件
set(SOURCES
    src/main.cpp
    src/network/udp_multicast_receiver.cpp
    src/parser/message_parser.cpp
    src/processing/order_book.cpp
    src/processing/metric_calculator.cpp
)

# 可執行文件
add_executable(${PROJECT_NAME} ${SOURCES})

# 鏈接庫
target_link_libraries(${PROJECT_NAME} PRIVATE
    spdlog::spdlog
    fmt::fmt
    pthread
)

# =================================
# TESTING
# =================================
enable_testing()

set(LIB_SOURCES
    src/network/udp_multicast_receiver.cpp
    src/parser/message_parser.cpp
    src/processing/order_book.cpp
    src/processing/metric_calculator.cpp
)

add_executable(run_tests
  tests/test_order_book.cpp
  tests/test_lockfree_queue.cpp
  tests/test_metric_calculator.cpp
  ${LIB_SOURCES}
)

target_link_libraries(run_tests
  GTest::gtest
  GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(run_tests)
