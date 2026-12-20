#include "timebase.h"
#include "stm32f4xx.h"

static volatile uint32_t ms_ticks;
static volatile uint32_t tick60;
static void (*tick_hook)(void);

void timebase_init(void)
{
    // timer60_init
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    (void)RCC->APB1ENR;

    TIM3->PSC = 99;    // Prescaler gives 1MHz
    TIM3->ARR = 16666; // Auto-reload at 59.9988 Hz
    TIM3->EGR = TIM_EGR_UG;
    TIM3->SR = 0;
    TIM3->DIER |= TIM_DIER_UIE;
    NVIC_EnableIRQ(TIM3_IRQn);

    TIM3->CR1 |= TIM_CR1_CEN; // Enable counter

    SysTick_Config(SystemCoreClock / 1000U);
}

void timebase_set_hook(void (*f)(void))
{
    tick_hook = f;
}

void delay_ms(uint32_t ms)
{
    uint32_t t = ms_ticks;
    while ((uint32_t)(ms_ticks - t) < ms) {
    }
}

void SysTick_Handler(void)
{
    ms_ticks++;
    if (tick_hook)
        tick_hook();
}

void TIM3_IRQHandler(void)
{
    if (TIM3->SR & TIM_SR_UIF) {
        TIM3->SR = ~TIM_SR_UIF; // Clear flag
        tick60++;
    }
}

uint32_t millis(void)
{
    return ms_ticks;
}
uint32_t ticks60(void)
{
    return tick60;
}