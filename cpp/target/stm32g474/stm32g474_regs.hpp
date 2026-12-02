// stm32g474_regs.hpp
// Minimal register map of the STM32G474 (Cortex-M4F) for the peripherals the firmware uses.
// Addresses and bit positions from the reference manual RM0440 and the Cortex-M4 programming manual (PM0214).
// Only what TargetHal needs is defined; no vendor headers, so the file is self-contained.
// Not verified on hardware (no board): check every value against RM0440 before flashing a real board.
#pragma once
#include <cstdint>

namespace stm32 {

using reg = volatile uint32_t;

// ---- RCC (0x4002 1000) ----
struct Rcc {
    reg CR, ICSCR, CFGR, PLLCFGR, rsv0, rsv1, CIER, CIFR, CICR, rsv2;
    reg AHB1RSTR, AHB2RSTR, AHB3RSTR, rsv3, APB1RSTR1, APB1RSTR2, APB2RSTR, rsv4;
    reg AHB1ENR;   // 0x48
    reg AHB2ENR;   // 0x4C: GPIOAEN bit 0, GPIOBEN bit 1, GPIOCEN bit 2, ADC12EN bit 13
    reg AHB3ENR;   // 0x50
    reg rsv5;      // 0x54
    reg APB1ENR1;  // 0x58: TIM2EN bit 0, TIM3EN bit 1, TIM4EN bit 2
};
inline Rcc& RCC() { return *reinterpret_cast<Rcc*>(0x40021000u); }

// ---- GPIO (A 0x4800 0000, B 0x4800 0400, C 0x4800 0800) ----
struct Gpio {
    reg MODER;    // 0x00: 2 bits per pin, 00 input, 01 output, 10 alternate, 11 analog
    reg OTYPER;   // 0x04
    reg OSPEEDR;  // 0x08
    reg PUPDR;    // 0x0C: 01 pull-up, 10 pull-down
    reg IDR;      // 0x10
    reg ODR;      // 0x14
    reg BSRR;     // 0x18: set bit n, reset bit n + 16
    reg LCKR;     // 0x1C
    reg AFR[2];   // 0x20, 0x24: 4 bits per pin
};
inline Gpio& GPIOA() { return *reinterpret_cast<Gpio*>(0x48000000u); }
inline Gpio& GPIOB() { return *reinterpret_cast<Gpio*>(0x48000400u); }
inline Gpio& GPIOC() { return *reinterpret_cast<Gpio*>(0x48000800u); }

// ---- ADC1 (0x5000 0000) and ADC1/2 common registers (0x5000 0300) ----
struct Adc {
    reg ISR;      // 0x00: ADRDY bit 0, EOC bit 2
    reg IER;      // 0x04
    reg CR;       // 0x08: ADEN 0, ADSTART 2, ADVREGEN 28, DEEPPWD 29, ADCAL 31
    reg CFGR;     // 0x0C
    reg CFGR2;    // 0x10
    reg SMPR1;    // 0x14: sample time channels 0 ... 9, 3 bits each
    reg SMPR2;    // 0x18: channels 10 ... 18
    reg rsv0;     // 0x1C
    reg TR1, TR2, TR3, rsv1;   // 0x20 ... 0x2C
    reg SQR1;     // 0x30: L bits 0-3, SQ1 bits 6-10
    reg SQR2, SQR3, SQR4;      // 0x34 ... 0x3C
    reg DR;       // 0x40
};
struct AdcCommon {
    reg CSR, rsv0;
    reg CCR;      // 0x08: CKMODE bits 16-17 (01 = HCLK / 1)
};
inline Adc& ADC1() { return *reinterpret_cast<Adc*>(0x50000000u); }
inline AdcCommon& ADC12_COMMON() { return *reinterpret_cast<AdcCommon*>(0x50000300u); }

// ---- General purpose timers TIM2 (32 bit, 0x4000 0000), TIM3 (0x4000 0400), TIM4 (0x4000 0800) ----
struct Tim {
    reg CR1;      // 0x00: CEN bit 0, ARPE bit 7
    reg CR2;      // 0x04
    reg SMCR;     // 0x08: ECE bit 14 (external clock mode 2: count ETR edges)
    reg DIER, SR, EGR;   // 0x0C, 0x10, 0x14: EGR UG bit 0
    reg CCMR1;    // 0x18: OC1M bits 4-6 (110 = PWM mode 1), OC1PE bit 3
    reg CCMR2;    // 0x1C
    reg CCER;     // 0x20: CC1E bit 0
    reg CNT;      // 0x24
    reg PSC;      // 0x28
    reg ARR;      // 0x2C
    reg RCR;      // 0x30
    reg CCR1;     // 0x34
    reg CCR2;     // 0x38
};
inline Tim& TIM2() { return *reinterpret_cast<Tim*>(0x40000000u); }
inline Tim& TIM3() { return *reinterpret_cast<Tim*>(0x40000400u); }
inline Tim& TIM4() { return *reinterpret_cast<Tim*>(0x40000800u); }

// ---- Independent watchdog IWDG (0x4000 3000) ----
struct Iwdg { reg KR, PR, RLR, SR, WINR; };
inline Iwdg& IWDG() { return *reinterpret_cast<Iwdg*>(0x40003000u); }

// ---- Cortex-M4 core: SysTick (0xE000 E010), CPACR (0xE000 ED88) ----
struct SysTick { reg CTRL, LOAD, VAL, CALIB; };
inline SysTick& SYSTICK() { return *reinterpret_cast<SysTick*>(0xE000E010u); }
inline reg& CPACR() { return *reinterpret_cast<reg*>(0xE000ED88u); }

}  // namespace stm32
