cmake_minimum_required(VERSION 3.20)
project(ThreadScope VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(threadscope INTERFACE)
target_include_directories(threadscope INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
if(MSVC)
    target_compile_options(threadscope INTERFACE /W4 /WX)
else()
    target_compile_options(threadscope INTERFACE -Wall -Wextra -Wpedantic -Werror)
endif()

enable_testing()
add_executable(threadscope_tests tests/test_threadscope.cpp)
target_link_libraries(threadscope_tests PRIVATE threadscope)
if(MINGW)
    target_link_options(threadscope_tests PRIVATE -static-libgcc -static-libstdc++ -static -lpthread)
endif()
add_test(NAME threadscope_tests COMMAND threadscope_tests)
