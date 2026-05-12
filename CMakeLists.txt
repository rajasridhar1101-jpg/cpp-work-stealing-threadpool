cmake_minimum_required(VERSION 3.16)
project(WorkStealingThreadPool VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Library
add_library(threadpool
    src/threadpool.cpp
    src/worker.cpp
    src/task_queue.cpp
)

target_include_directories(threadpool PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Example
add_executable(example examples/main.cpp)
target_link_libraries(example PRIVATE threadpool)

# Benchmark
add_executable(benchmark benchmarks/benchmark.cpp)
target_link_libraries(benchmark PRIVATE threadpool)

# Platform-specific threading
if(WIN32)
    target_link_libraries(threadpool PUBLIC synchronization)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(threadpool PUBLIC Threads::Threads)
endif()
