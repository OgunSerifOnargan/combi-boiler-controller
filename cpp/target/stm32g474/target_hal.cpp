#include "target_hal.hpp"

#include "stm32g474_regs.hpp"

#include <initializer_list>

namespace boiler {

namespace {

using namespace stm32;

constexpr uint32_t kHclk = 16000000u;   // HSI16

void setMode(Gpio& g, unsigned pin, uint32_t mode) {
    g.MODER = (g.MODER & ~(3u << (2 * pin))) | (mode << (2 * pin));
}
void setAf(Gpio& g, unsigned pin, uint32_t af) {
    reg& r = g.AFR[pin / 8];
    const unsigned s = 4 * (pin % 8);
    r = (r & ~(0xFu << s)) | (af << s);
}

// ADC1 channel number per AdcChannel (order of the enum)
constexpr uint32_t kAdcCh[] = {1, 2, 3, 4, 15, 12, 14};
static_assert(sizeof(kAdcCh) / sizeof(kAdcCh[0]) == static_cast<unsigned>(AdcChannel::Count), "ADC map");

struct PinRef { Gpio& (*port)(); unsigned pin; };
const PinRef kIn[]  = {{GPIOC, 0}, {GPIOC, 1}, {GPIOC, 2}, {GPIOC, 3}};   // Flame, Reset, StbOpen, FlowSwitch
const PinRef kOut[] = {{GPIOB, 4}, {GPIOB, 5}, {GPIOB, 6}, {GPIOB, 7}};   // GasValve, Ignitor, Pump, ValveDhw

void delayCycles(uint32_t n) { for (volatile uint32_t i = 0; i < n; ++i) {} }

}  // namespace

// cppcheck-suppress functionStatic ; part of the HAL object's life cycle (called once before the first tick)
void TargetHal::init() {
    // clocks: GPIOA, B, C and ADC12 on AHB2; TIM2, TIM3, TIM4 on APB1
    RCC().AHB2ENR |= (1u << 0) | (1u << 1) | (1u << 2) | (1u << 13);
    RCC().APB1ENR1 |= (1u << 0) | (1u << 1) | (1u << 2);

    // outputs first: low, then push-pull output mode (safe state)
    for (const auto& p : kOut) { p.port().BSRR = 1u << (p.pin + 16); setMode(p.port(), p.pin, 1); }
    for (const auto& p : kIn) setMode(p.port(), p.pin, 0);

    // analog pins (analog is also the reset state of the G4, set anyway)
    for (unsigned pin : {0u, 1u, 2u, 3u}) setMode(GPIOA(), pin, 3);
    for (unsigned pin : {0u, 1u, 11u}) setMode(GPIOB(), pin, 3);

    // ADC1: synchronous clock HCLK/1, leave deep power-down, regulator on, calibrate, enable
    ADC12_COMMON().CCR = (ADC12_COMMON().CCR & ~(3u << 16)) | (1u << 16);
    ADC1().CR &= ~(1u << 29);                      // DEEPPWD = 0
    ADC1().CR |= (1u << 28);                       // ADVREGEN = 1
    delayCycles(kHclk / 50000u);                   // > 20 us regulator start-up
    ADC1().CR |= (1u << 31);                       // ADCAL
    while (ADC1().CR & (1u << 31)) {}
    ADC1().SMPR1 = 0x3FFFFFFFu;                    // longest sample time (640.5 cycles): high impedance NTC dividers
    ADC1().SMPR2 = 0x07FFFFFFu;
    ADC1().ISR = 1u;                               // clear ADRDY
    ADC1().CR |= 1u;                               // ADEN
    while (!(ADC1().ISR & 1u)) {}

    // fan PWM: PA6 AF2 TIM3_CH1, 25 kHz, PWM mode 1, duty 0
    setAf(GPIOA(), 6, 2); setMode(GPIOA(), 6, 2);
    TIM3().PSC = 0;
    TIM3().ARR = kHclk / 25000u - 1u;
    TIM3().CCR1 = 0;
    setAf(GPIOA(), 7, 2); setMode(GPIOA(), 7, 2);   // PA7 TIM3_CH2: pump speed, same 25 kHz timer
    TIM3().CCR2 = 0;
    TIM3().CCMR1 = (6u << 4) | (1u << 3) | (6u << 12) | (1u << 11);
    TIM3().CCER = 1u | (1u << 4);
    TIM3().CR1 = (1u << 7) | 1u;
    TIM3().EGR = 1u;

    // pulse counters: external clock mode 2 counts the edges on ETR
    setAf(GPIOA(), 5, 2); setMode(GPIOA(), 5, 2);   // TIM2_ETR, fan tach
    setAf(GPIOB(), 3, 2); setMode(GPIOB(), 3, 2);   // TIM4_ETR, DHW flow turbine
    for (Tim* t : {&TIM2(), &TIM4()}) {
        t->ARR = 0xFFFFFFFFu;                       // TIM4 is 16 bit: only the low half is used
        t->SMCR = (1u << 14);                        // ECE
        t->CR1 = 1u;
    }

    // SysTick 1 ms
    SYSTICK().LOAD = kHclk / 1000u - 1u;
    SYSTICK().VAL = 0;
    SYSTICK().CTRL = 7u;                             // processor clock, interrupt, enable

    // independent watchdog (LSI 32 kHz): prescaler /32 -> 1 kHz, reload 500 -> about 0.5 s
    IWDG().KR = 0xCCCCu;                             // start
    IWDG().KR = 0x5555u;                             // unlock PR and RLR
    IWDG().PR = 3u;
    IWDG().RLR = 500u;
    while (IWDG().SR != 0u) {}
    IWDG().KR = 0xAAAAu;
}

uint16_t TargetHal::readAdc(AdcChannel ch) {
    ADC1().SQR1 = kAdcCh[static_cast<unsigned>(ch)] << 6;   // one conversion, SQ1 = channel
    ADC1().CR |= (1u << 2);                                  // ADSTART
    while (!(ADC1().ISR & (1u << 2))) {}                     // EOC
    return static_cast<uint16_t>(ADC1().DR & 0xFFFu);        // reading DR clears EOC
}

bool TargetHal::readPin(DigitalIn in) {
    const PinRef& p = kIn[static_cast<unsigned>(in)];
    return (p.port().IDR >> p.pin) & 1u;
}

void TargetHal::writePin(DigitalOut out, bool on) {
    const PinRef& p = kOut[static_cast<unsigned>(out)];
    p.port().BSRR = on ? (1u << p.pin) : (1u << (p.pin + 16));
}

void TargetHal::setPwm(PwmChannel ch, uint16_t permille) {
    if (permille > 1000) permille = 1000;
    const uint32_t ccr = (TIM3().ARR + 1u) * permille / 1000u;
    if (ch == PwmChannel::Fan) TIM3().CCR1 = ccr; else TIM3().CCR2 = ccr;
}

uint32_t TargetHal::readPulseCount(PulseIn in) {
    if (in == PulseIn::FanTach) return TIM2().CNT;
    const uint16_t now = static_cast<uint16_t>(TIM4().CNT);
    flowCount_ += static_cast<uint16_t>(now - flowLast_);   // 16 bit difference handles the wrap
    flowLast_ = now;
    return flowCount_;
}

void TargetHal::kickWatchdog() { IWDG().KR = 0xAAAAu; }

}  // namespace boiler
