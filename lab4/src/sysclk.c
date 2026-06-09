// System Clock (SYSCLK) configuration

#include <stdbool.h>
#include "sysclk.h"

static bool done = false;

void ConfigureSystemClock(void) {
    if (done)
        return; // SYSCLK already configured

    // Multi-speed oscillator (MSI)
    RCC->CR |= RCC_CR_MSION | RCC_CR_MSIRDY | RCC_CR_MSIRGSEL;

    // Set MSI frequency range (0x6 → 4 MHz base for PLL input)
    RCC->CR = (RCC->CR & ~RCC_CR_MSIRANGE_Msk) |
              (0x6 << RCC_CR_MSIRANGE_Pos);

    // Disable PLL before reconfig
    RCC->CR &= ~RCC_CR_PLLON;

    // PLL: input MSI (4 MHz), N=24 → 96 MHz VCO, R output = 48 MHz
    RCC->PLLCFGR = (24 << RCC_PLLCFGR_PLLN_Pos) |
                   (0b01 << RCC_PLLCFGR_PLLSRC_Pos);

    // Enable PLL & R output
    RCC->CR       |= RCC_CR_PLLON;
    RCC->PLLCFGR  |= RCC_PLLCFGR_PLLREN;

    // Flash wait states for 48 MHz
    FLASH->ACR |= (0x2 << FLASH_ACR_LATENCY_Pos);

    // Select PLLR as System Clock
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW_Msk) |
                (0x3 << RCC_CFGR_SW_Pos);

    done = true;
}
