// main.cpp
// Firmware entry (firmware_main, called by Reset_Handler in startup.cpp) of the STM32G474 target. The same BoilerController as in the PC tests, on the real HAL.
//
//   SysTick (1 ms) sets a flag; the main loop runs one controller tick per flag.
//   If the loop hangs (or a tick takes too long for a while), the watchdog is no longer kicked and resets
//   the device; after the reset all outputs are low (gas valve closed) until the controller runs again.
#include "boiler_controller.hpp"
#include "target_hal.hpp"

namespace {
boiler::TargetHal g_hal;
volatile bool g_tick = false;
}

extern "C" void SysTick_Handler() {
    g_hal.onSysTick();
    g_tick = true;
}

extern "C" void firmware_main() {
    g_hal.init();
    static boiler::BoilerController controller(g_hal);   // default parameters = init_params.m values
    for (;;) {
        if (g_tick) {
            g_tick = false;
            controller.tick();
        }
        __asm volatile("wfi");   // sleep until the next interrupt
    }
}
