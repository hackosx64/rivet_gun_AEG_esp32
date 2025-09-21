#include "stm32g4xx.h"

uint32_t SystemCoreClock = 170000000U;

void SystemInit(void)
{
    SCB->VTOR = FLASH_BASE;
    SCB->CPACR |= ((3UL << 10U*2U) | (3UL << 11U*2U));
}

void SystemCoreClockUpdate(void)
{
    SystemCoreClock = 170000000U;
}
