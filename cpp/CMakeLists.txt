cmake_minimum_required(VERSION 3.16)
project(combi_boiler_controller CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(boiler src/burner_sequence.cpp src/mode_manager.cpp src/app.cpp src/signal_layer.cpp src/boiler_controller.cpp)
target_include_directories(boiler PUBLIC include)
target_compile_options(boiler PRIVATE -Wall -Wextra -Wpedantic -Werror)

include(FetchContent)
FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
    GIT_SHALLOW    TRUE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()
add_executable(boiler_tests tests/test_burner_sequence.cpp tests/test_back_to_back.cpp tests/test_app_back_to_back.cpp tests/test_hal.cpp tests/test_signal_layer.cpp tests/test_robustness.cpp)
target_link_libraries(boiler_tests PRIVATE boiler GTest::gtest_main)
target_include_directories(boiler_tests PRIVATE sim)   # fake hardware (SimHal), tests only
target_compile_options(boiler_tests PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(boiler_tests PRIVATE REFDATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/refdata")

include(GoogleTest)
gtest_discover_tests(boiler_tests)
