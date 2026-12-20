#ifndef GPIO_H
#define GPIO_H

#include <stdint.h>
#include "stm32f4xx.h"

void enable_gpio_clock(GPIO_TypeDef *port);
void config_af_pin(GPIO_TypeDef *port, uint8_t pin, uint8_t af);
void set_speed(GPIO_TypeDef *port, uint8_t pin, uint32_t mode);
void gpio_config_input(GPIO_TypeDef *port, uint8_t pin);
void gpio_config_output(GPIO_TypeDef *port, uint8_t pin);
void gpio_input_pullup(GPIO_TypeDef *p, uint8_t pin);
void gpio_output_od(GPIO_TypeDef *p, uint8_t pin);

static inline void gpio_set(GPIO_TypeDef *p, uint8_t n)
{
    p->BSRR = 1UL << n;
}
static inline void gpio_clear(GPIO_TypeDef *p, uint8_t n)
{
    p->BSRR = 1UL << (n + 16U);
}

#endif