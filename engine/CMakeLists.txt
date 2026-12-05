cmake_minimum_required(VERSION 3.20)
project(PitIQ C)

# Pure ISO C17. No C++ is enabled for this project.
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(PITIQ_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

set(PITIQ_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wconversion
    -Wstrict-prototypes -Wmissing-prototypes -Werror)

file(GLOB PITIQ_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*/*.c)

add_library(pitiq_core STATIC ${PITIQ_SOURCES})
target_include_directories(pitiq_core PUBLIC include generated)
target_compile_options(pitiq_core PRIVATE ${PITIQ_WARNINGS})

if(PITIQ_SANITIZE)
    set(PITIQ_SAN_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    target_compile_options(pitiq_core PUBLIC ${PITIQ_SAN_FLAGS} -g -O1)
    target_link_options(pitiq_core PUBLIC ${PITIQ_SAN_FLAGS})
endif()

# Native command-line demonstration
file(GLOB PITIQ_CLI_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cli/*.c)
if(PITIQ_CLI_SOURCES)
    add_executable(pitiq ${PITIQ_CLI_SOURCES})
    target_link_libraries(pitiq PRIVATE pitiq_core)
    target_compile_options(pitiq PRIVATE ${PITIQ_WARNINGS})
endif()

# Benchmark harness
file(GLOB PITIQ_BENCH_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/bench/*.c)

# Unity is third-party: compiled on its own without -Werror.
add_library(unity STATIC tests/vendor/unity/unity.c)
target_include_directories(unity PUBLIC tests/vendor/unity)
if(PITIQ_SANITIZE)
    target_compile_options(unity PRIVATE -fsanitize=address,undefined -g)
endif()

enable_testing()
file(GLOB PITIQ_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_*.c)
list(FILTER PITIQ_TESTS EXCLUDE REGEX "test_support")
foreach(test_source ${PITIQ_TESTS})
    get_filename_component(test_name ${test_source} NAME_WE)
    add_executable(${test_name} ${test_source} tests/test_support.c)
    target_link_libraries(${test_name} PRIVATE pitiq_core unity m)
    target_include_directories(${test_name} PRIVATE tests)
    target_compile_options(${test_name} PRIVATE ${PITIQ_WARNINGS} -Wno-missing-prototypes)
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()

# CLI-1..3 (golden session, invalid input, plain gcc build)
if(PITIQ_CLI_SOURCES)
    add_test(NAME cli_tests COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli/run_cli_tests.sh
             $<TARGET_FILE:pitiq> ${CMAKE_CURRENT_SOURCE_DIR})
endif()
