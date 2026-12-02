# Firmware and hardware

The control software on a microcontroller: signal layer, scheduling, STM32G474 target, and options for a smaller and cheaper controller. Signals, pin map and failure analysis: [hardware_interface.md](hardware_interface.md).

[← back to the README](../README.md)

## Firmware for a microcontroller (STM32G474)

The control software runs unchanged on a Cortex-M4F. `cpp/target/stm32g474` holds the target-specific part only: a
register-level HAL (`target_hal.cpp`, no vendor library), the reset handler and vector table in C++ (`startup.cpp`),
the linker script and `main.cpp`, which runs `BoilerController::tick()` on every SysTick (1 ms). The signal layer
(`signal_layer.hpp`) converts NTC and pressure readings (with open/short and broken-wire detection), debounces the
inputs, measures the fan speed and the hot water flow from pulse counters and controls the premix fan speed.
CI builds the image with `arm-none-eabi-gcc` (`-Os -fno-exceptions -fno-rtti -Werror`): about 12.8 KB flash and
3.0 KB RAM. The pin map and the register values follow the reference manual but are not verified on a real board.
See [hardware_interface.md](hardware_interface.md).

```
cmake -S cpp/target/stm32g474 -B build-fw -DCMAKE_TOOLCHAIN_FILE=cpp/target/stm32g474/arm-none-eabi.cmake
cmake --build build-fw          # boiler_fw.elf, boiler_fw.bin
```

<a id="optimisation"></a>

## Further optimisation: smaller code, cheaper microcontroller (not implemented)

The firmware uses about 12.8 KB flash and 3.0 KB RAM on the STM32G474 (Cortex-M4F, 512 KB / 128 KB), so most of the chip is unused. In a product the controller board is a cost item, and the choice of the microcontroller is set mainly by the peripherals: 7 ADC channels, 2 counter/timer inputs (fan tach, flow turbine), 2 PWM outputs (fan, pump), 8 GPIO, one UART to the display board, a watchdog. Options, measured where stated, otherwise estimates:

**Code**

| Option | Effect | Effort / risk |
|---|---|---|
| `double` -> `float` through one type alias (`using real = float`) | the M4F FPU computes `float` in hardware (`double` is emulated in software today); smaller and faster on every core | the back-to-back test against the `double` Simulink model needs a tolerance; the deviation of the PI integrators and counters has to be measured |
| Fixed-point arithmetic (Q15/Q16) | fastest and smallest on cores without FPU | large; in industry usually generated with Simulink Fixed-Point Designer rather than written by hand |
| HAL by templates instead of virtual functions (static dispatch) | no vtables, no indirect calls | medium; the PC tests keep working with a template fake |
| LTO, `-Os` tuning, no libm (`lround` replaced) | typically 10 ... 30 % less flash | small |
| Worst-case execution time of the 1 ms / 10 ms / 100 ms tasks | measured numbers instead of the estimate below 1 % CPU | DWT cycle counter on the target; without a board only an estimate (e.g. QEMU) |

**Hardware** (estimates; only the STM32G474 build is real)

| Microcontroller family | Fit for this code | Notes |
|---|---|---|
| Cortex-M4F (STM32G474, today) | yes, unchanged | far larger than needed |
| Cortex-M0+ (e.g. STM32G0, 64 KB / 8 ... 36 KB) | yes; best with `float` | same peripherals, much cheaper; only a new `TargetHal` |
| PIC32 (32-bit MIPS, C++ with XC32) | yes, unchanged | only a new `TargetHal` |
| dsPIC33 (16-bit with DSP, C only) | yes after a port to C | the DSP suits fixed-point PI controllers; common in appliances and motor control |
| PIC18-Q (8-bit, up to 128 KB / 8 KB, C only) | yes after a port to C and `float` or fixed-point | RAM fits (about 3 KB today, about half with `float`); estimated 10 ... 20 % CPU load |
| PIC16 (8-bit, up to 4 KB RAM) | not in practice | would need a fixed-point rewrite |

The code is written for such a port: no heap, no exceptions, no RTTI, almost no templates (only `PulseRate`) and from the standard library only `clamp`, `lround` and `fill`, so a C port is mechanical (classes to structs and functions). A product would in addition need the start-up and periodic self-tests of the safety software (CPU, RAM, flash CRC, clock, often called "class B" tests); microcontroller vendors provide libraries for them. No compliance is claimed here.
