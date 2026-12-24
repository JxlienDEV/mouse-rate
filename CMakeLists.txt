cmake_minimum_required(VERSION 3.15)
project(mouse-rate LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Puts the C++ runtime into the exe, so it runs without installing anything.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Show many warnings and stop the build when there is one.
add_compile_options(/W4 /WX)

enable_testing()
add_executable(test-stats tests/test_stats.cpp src/stats.cpp)
add_test(NAME stats COMMAND test-stats)

add_executable(mouse-rate src/main.cpp src/stats.cpp)
