cmake_minimum_required(VERSION 3.16)

project(ricc_interpreter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug or Release" FORCE)
endif()

option(ENABLE_SANITIZERS "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(ENABLE_SANITIZERS)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# ---------------------------------------------------------------------------
# ricc: my own standard-library implementations (header-only), used in place
# of std::unique_ptr etc. Pinned to a commit so the compiler doesn't change
# underneath me.
#
# To build against a local checkout instead of GitHub (no push needed):
#   cmake -S . -B build -DFETCHCONTENT_SOURCE_DIR_RICC=$HOME/various_implementations
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(ricc
    GIT_REPOSITORY https://github.com/riccardoori11/Various-Implementations.git
    GIT_TAG        cdf9283ad4ac3910eabf3a5235b3c258409b8b5a # master after PR #15 (unordered_map rehashing, ricc::unordered_set)
)
FetchContent_MakeAvailable(ricc)

# The lexer, parser and evaluator, shared by the program and the tests.
add_library(interpreter STATIC src/object.cpp)
target_include_directories(interpreter PUBLIC src)
target_link_libraries(interpreter PUBLIC ricc::implementation)
target_compile_options(interpreter PRIVATE -Wall -Wextra -Wpedantic)

add_executable(ricc src/main.cpp)
target_link_libraries(ricc PRIVATE interpreter)
target_compile_options(ricc PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
    foreach(test
            evaluator_tests evaluator_operator_tests evaluator_lifetime_tests
            parser_statement_tests parser_ast_tests language_feature_tests)
        add_executable(${test} tests/${test}.cpp)
        target_link_libraries(${test} PRIVATE interpreter)
        target_compile_options(${test} PRIVATE -Wall -Wextra -Wpedantic)
        add_test(NAME ${test} COMMAND ${test})
    endforeach()
    target_compile_options(parser_ast_tests PRIVATE -UNDEBUG)

    # Every example must print exactly what tests/examples/<name>.txt says.
    foreach(example fizzbuzz mandelbrot newton primes scopes)
        add_test(NAME example_${example} COMMAND ${CMAKE_COMMAND}
            "-DRICC=$<TARGET_FILE:ricc>" "-DPROGRAM=${PROJECT_SOURCE_DIR}/examples/${example}.ricc"
            "-DEXPECTED=${PROJECT_SOURCE_DIR}/tests/examples/${example}.txt"
            -P ${PROJECT_SOURCE_DIR}/tests/example_test.cmake)
        set_tests_properties(example_${example} PROPERTIES TIMEOUT 60)
    endforeach()

    include(tests/error_regressions.cmake)
endif()
