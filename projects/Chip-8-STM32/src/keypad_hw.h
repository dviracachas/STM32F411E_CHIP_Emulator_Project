#ifndef KEYPAD_HW_H
#define KEYPAD_HW_H

#include <stdint.h>
#include <stdbool.h>
#include "stm32f411xe.h"
#include "stm32f4xx.h"

typedef struct {
    GPIO_TypeDef *port;
    uint8_t pin;
} kp_pin_t;

typedef struct {
    GPIO_TypeDef *gpio_port;
    kp_pin_t kp_rows[4];
    kp_pin_t kp_cols[4];
} keypad_config_t;

void kp_hw_init(const keypad_config_t *config);
void kp_hw_tick(void);
uint16_t kp_hw_mask(void);

#endif