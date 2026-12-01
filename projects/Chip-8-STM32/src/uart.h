#ifndef UART_H
#define UART_H

#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include "stm32f411xe.h"
#include "stm32f4xx.h"

typedef struct uart_t *uart_handle_t;

typedef struct {
    USART_TypeDef *instance; // Pass USART directly
    GPIO_TypeDef *gpio_port; // GPIOA, B, C or D
    uint32_t baud_rate;
    uint8_t tx_pin;
    uint8_t rx_pin;
    uint8_t af_num; // Alternative function number
} uart_config_t;

void uart_init(const uart_config_t *config);
void uart_putc(char c);
void uart_puts(const char *s);
int _write(int fd, char *buf, int len);

#endif