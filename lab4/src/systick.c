// Manage the system timer
#include "systick.h"
#include "sysclk.h"
#include "stm32l5xx.h"

#define SYSTICKS 48000   // 1 ms with 48 MHz clock

static volatile Time_t sysTime = 0;

// Start SysTick
void StartSysTick(void) {
    // Configure 48 MHz System Clock
    ConfigureSystemClock();

    sysTime = 0;

    // Set reload register value
    SysTick->LOAD = (uint32_t)(SYSTICKS - 1);

    // Set interrupt priority (SysTick_IRQn index = 15 on Cortex-M)
    SCB->SHPR[12 + SysTick_IRQn] = (7u << 5);

    SysTick->VAL = 0; // Reset counter

    // Enable SysTick: processor clock, interrupt, enable
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                    SysTick_CTRL_TICKINT_Msk   |
                    SysTick_CTRL_ENABLE_Msk;
}

// SysTick Interrupt Handler (fires every 1 ms)
void SysTick_Handler(void) {
    sysTime++;
}

// Wait for next SysTick tick
void WaitForSysTick(void) {
    Time_t wasTime = sysTime;

    while (sysTime == wasTime)
        __asm volatile ("wfi");   // Sleep until interrupt
}

// Delay t milliseconds
void msDelay(int t) {
    for (int i = 0; i < t; i++) {
        WaitForSysTick();
    }
}

// Obtain the current system time
Time_t TimeNow(void) {
    return sysTime;
}

// Calculate elapsed time since a previous timestamp (handles rollover)
Time_t TimePassed(Time_t since) {
    Time_t now = sysTime;

    if (now >= since)
        return now - since;
    else
        return now + 1 + TIME_MAX - since;
}
