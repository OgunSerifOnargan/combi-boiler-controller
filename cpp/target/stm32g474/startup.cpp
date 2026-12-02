// startup.cpp
// Reset handler and vector table of the Cortex-M4F (STM32G474), written in C++ instead of assembly.
// Only the 16 core exceptions are in the table: the firmware enables no peripheral interrupt.
#include <cstddef>
#include <cstdint>

extern "C" {
// firmware entry (main.cpp); not called main: ISO C++ forbids calling main, and -nostartfiles needs no main
void firmware_main();

// symbols of the linker script
extern uint32_t _estack;
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss;

void __libc_init_array();
// __libc_init_array calls _init; with -nostartfiles there is no crti.o, so it is empty here
void _init() {}
void _fini() {}
void SysTick_Handler();

void Default_Handler() noexcept {
    for (;;) {}   // unexpected exception: stop here, the watchdog resets the device (outputs go low)
}

[[noreturn]] void Reset_Handler() {
    // copy initialised data from flash to RAM, zero the .bss section
    // _sdata/_edata and _sbss/_ebss are bounds of the same RAM section from the linker script
    const uint32_t* src = &_sidata;
    // cppcheck-suppress comparePointers
    for (uint32_t* dst = &_sdata; dst < &_edata;) *dst++ = *src++;
    // cppcheck-suppress comparePointers
    for (uint32_t* dst = &_sbss; dst < &_ebss;) *dst++ = 0;
    // enable the FPU (CP10 and CP11 full access) before any floating point instruction
    *reinterpret_cast<volatile uint32_t*>(0xE000ED88u) |= (0xFu << 20);
    __asm volatile("dsb\n isb");
    __libc_init_array();   // constructors of static objects
    firmware_main();
    for (;;) {}
}

void NMI_Handler() noexcept __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler() noexcept __attribute__((weak, alias("Default_Handler")));
void MemManage_Handler() noexcept __attribute__((weak, alias("Default_Handler")));
void BusFault_Handler() noexcept __attribute__((weak, alias("Default_Handler")));
void UsageFault_Handler() noexcept __attribute__((weak, alias("Default_Handler")));
void SVC_Handler() noexcept __attribute__((weak, alias("Default_Handler")));
void DebugMon_Handler() noexcept __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler() noexcept __attribute__((weak, alias("Default_Handler")));

using Vector = void (*)();
struct VectorTable {
    uint32_t* stack;        // initial stack pointer
    Vector handlers[15];    // reset ... SysTick
};
__attribute__((section(".isr_vector"), used)) const VectorTable g_vectors = {
    &_estack,
    {Reset_Handler, NMI_Handler, HardFault_Handler, MemManage_Handler, BusFault_Handler, UsageFault_Handler,
     nullptr, nullptr, nullptr, nullptr,
     SVC_Handler, DebugMon_Handler, nullptr, PendSV_Handler, SysTick_Handler},
};
}  // extern "C"

// the firmware never frees memory; the deleting destructor of the virtual Hal interface needs these symbols
void operator delete(void*) noexcept {}
void operator delete(void*, std::size_t) noexcept {}
