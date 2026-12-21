cmake_minimum_required(VERSION 3.20)
project(Compiler321411 VERSION 0.9.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(compiler_core
    src/lexer.cpp
    src/parser.cpp
    src/semantic.cpp
    src/poliz.cpp
    src/bytecode.cpp
    src/interpreter.cpp
)

target_include_directories(compiler_core PUBLIC include)

if(MSVC)
    target_compile_options(compiler_core PUBLIC /W4 /utf-8)
else()
    target_compile_options(compiler_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

add_executable(compiler app/main.cpp)
target_link_libraries(compiler PRIVATE compiler_core)

set_target_properties(compiler PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

add_custom_command(TARGET compiler POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${CMAKE_SOURCE_DIR}/gui/bin"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:compiler>"
        "${CMAKE_SOURCE_DIR}/gui/bin/$<TARGET_FILE_NAME:compiler>"
)

enable_testing()

add_executable(bytecode_tests tests/bytecode_tests.cpp)
target_link_libraries(bytecode_tests PRIVATE compiler_core)
add_test(NAME bytecode_tests COMMAND bytecode_tests)

foreach(test lexer parser semantic poliz interpreter)
    add_executable(${test}_tests tests/${test}_tests.cpp)
    target_link_libraries(${test}_tests PRIVATE compiler_core)
    add_test(NAME ${test}_tests COMMAND ${test}_tests)
endforeach()

add_executable(trace_tests tests/trace_tests.cpp)
target_link_libraries(trace_tests PRIVATE compiler_core)
add_test(NAME trace_tests COMMAND trace_tests)


# GoogleTest integration

option(
    COMPILER_ENABLE_GTEST
    "Build additional GoogleTest tests"
    ON
)

if(COMPILER_ENABLE_GTEST)
    include(FetchContent)

    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.17.0
        GIT_SHALLOW TRUE
    )

    FetchContent_MakeAvailable(googletest)

    add_executable(
        compiler_gtests
        tests/compiler_gtests.cpp
    )

    target_link_libraries(
        compiler_gtests
        PRIVATE
        compiler_core
        GTest::gtest_main
    )

    include(GoogleTest)

    gtest_discover_tests(
        compiler_gtests
        DISCOVERY_TIMEOUT 60
    )
endif()
