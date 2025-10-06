cmake_minimum_required(VERSION 3.10)
project(OrderBookReplay LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags
set(COMMON_CXX_FLAGS -O2 -g -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    list(APPEND COMMON_CXX_FLAGS -fno-strict-aliasing)
endif()

# Sanitizer flags for Debug builds
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(SANITIZER_FLAGS -fsanitize=address,undefined)
endif()

# Library: book
add_library(book OBJECT src/book.cpp)
target_include_directories(book PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(book PUBLIC cxx_std_17)
target_compile_options(book PRIVATE ${COMMON_CXX_FLAGS})

# Executable: replay
add_executable(replay src/replay_main.cpp $<TARGET_OBJECTS:book>)
target_include_directories(replay PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(replay PRIVATE ${COMMON_CXX_FLAGS} ${SANITIZER_FLAGS})

# Executable: genfeed
add_executable(genfeed tools/generate_feed.cpp)
target_include_directories(genfeed PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(genfeed PRIVATE ${COMMON_CXX_FLAGS} ${SANITIZER_FLAGS})

# Optional: Google Test
find_package(GTest QUIET)
if(GTest_FOUND)
    message(STATUS "Found GoogleTest, building book_tests target.")
    add_executable(book_tests tests/test_book.cpp $<TARGET_OBJECTS:book>)
    target_link_libraries(book_tests PRIVATE GTest::gtest_main)
    target_include_directories(book_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_options(book_tests PRIVATE ${COMMON_CXX_FLAGS} ${SANITIZER_FLAGS})
    add_test(NAME gtest_run COMMAND book_tests)
else()
    message(STATUS "GoogleTest not found. Building a basic test runner.")
    # Executable: tests
    add_executable(book_tests tests/test_book.cpp $<TARGET_OBJECTS:book>)
    target_include_directories(book_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_options(book_tests PRIVATE ${COMMON_CXX_FLAGS} ${SANITIZER_FLAGS})
endif()

# Optional: Google Benchmark
find_package(benchmark QUIET)
if(benchmark_FOUND)
    message(STATUS "Found Google Benchmark, building bench_book target.")
    add_executable(bench_book bench/bench_book.cpp $<TARGET_OBJECTS:book>)
    target_link_libraries(bench_book PRIVATE benchmark::benchmark)
    target_include_directories(bench_book PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_options(bench_book PRIVATE ${COMMON_CXX_FLAGS})
else()
    message(STATUS "Google Benchmark not found. Skipping bench_book target.")
endif()

# Installation
install(TARGETS replay genfeed DESTINATION bin)
install(FILES include/book.hpp DESTINATION include)

# Formatting and linting targets
find_program(CLANG_FORMAT clang-format)
if(CLANG_FORMAT)
    add_custom_target(format COMMAND ${CLANG_FORMAT} -i -style=file
        ${CMAKE_SOURCE_DIR}/src/*.cpp
        ${CMAKE_SOURCE_DIR}/include/book.hpp
        ${CMAKE_SOURCE_DIR}/tools/*.cpp
        ${CMAKE_SOURCE_DIR}/tests/*.cpp
        ${CMAKE_SOURCE_DIR}/bench/*.cpp
    )
endif()

find_program(CLANG_TIDY clang-tidy)
if(CLANG_TIDY)
    add_custom_target(tidy COMMAND ${CLANG_TIDY} -p=${CMAKE_BINARY_DIR}
        ${CMAKE_SOURCE_DIR}/src/book.cpp
        ${CMAKE_SOURCE_DIR}/src/replay_main.cpp
        ${CMAKE_SOURCE_DIR}/tools/generate_feed.cpp
        ${CMAKE_SOURCE_DIR}/tests/test_book.cpp
    )
    set_target_properties(tidy PROPERTIES CXX_EXPORT_COMPILE_COMMANDS ON)
endif()
