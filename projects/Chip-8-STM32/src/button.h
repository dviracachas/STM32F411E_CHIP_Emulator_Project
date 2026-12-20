#ifndef BUTTON_H
#define BUTTON_H

#include <stdint.h>
#include <stdbool.h>
#include "stm32f411xe.h"
#include "stm32f4xx.h"

typedef struct {
    GPIO_TypeDef *gpio_port;
    uint8_t pin;
} button_config_t;

void btn_init(const button_config_t *config);
typedef enum { BTN_NONE, BTN_SHORT, BTN_LONG } btn_event_t;
btn_event_t button_poll(void);

#endif