# Firmware for the STM32G474 (Cortex-M4F). Build with the ARM GNU toolchain:
#   cmake -S cpp/target/stm32g474 -B build-fw -DCMAKE_TOOLCHAIN_FILE=cpp/target/stm32g474/arm-none-eabi.cmake
#   cmake --build build-fw
# The application sources are the same files as in the PC build (cpp/src), without changes.
cmake_minimum_required(VERSION 3.16)
project(boiler_fw CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(MCU_FLAGS -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)

add_executable(boiler_fw.elf
    main.cpp startup.cpp target_hal.cpp
    ${ROOT}/src/burner_sequence.cpp ${ROOT}/src/mode_manager.cpp ${ROOT}/src/app.cpp
    ${ROOT}/src/signal_layer.cpp ${ROOT}/src/boiler_controller.cpp)
target_include_directories(boiler_fw.elf PRIVATE ${ROOT}/include ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(boiler_fw.elf PRIVATE ${MCU_FLAGS} -Os -ffunction-sections -fdata-sections
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit
    -Wall -Wextra -Wpedantic -Werror)
target_link_options(boiler_fw.elf PRIVATE ${MCU_FLAGS}
    -T${CMAKE_CURRENT_SOURCE_DIR}/stm32g474.ld -nostartfiles -Wl,--gc-sections
    --specs=nano.specs --specs=nosys.specs -Wl,-Map=boiler_fw.map -Wl,--print-memory-usage)
target_link_libraries(boiler_fw.elf PRIVATE m)

add_custom_command(TARGET boiler_fw.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary boiler_fw.elf boiler_fw.bin
    COMMAND ${CMAKE_SIZE} boiler_fw.elf)
