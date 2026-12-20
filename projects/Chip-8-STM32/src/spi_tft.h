#ifndef SPI_TFT_H
#define SPI_TFT_H

#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include "stm32f411xe.h"
#include "stm32f4xx.h"

#define TFT_W 320
#define TFT_H 240
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define COLOR_RED 0xF800
#define COLOR_GREEN 0x07E0
#define COLOR_BLUE 0x001F
#define COLOR_BLACK 0x0000
#define COLOR_WHITE 0xFFFF

typedef struct uart_t *uart_handle_t;

typedef struct {
    GPIO_TypeDef *gpio_port; // GPIOA, B, C or D
    uint8_t rst_pin;
    uint8_t cs_pin;
    uint8_t sck_pin;
    uint8_t dc_pin;
    uint8_t mosi_pin;
    uint8_t af_num; // Alternative function number
} spi_tft_config_t;

void spi_tft_init(const spi_tft_config_t *config);
void tft_stream_begin();
void tft_stream_dma(const uint8_t *buf, uint16_t len);
bool tft_stream_done(void);
void tft_stream_end(void);
void disp_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void disp_clear(uint16_t color);

#endif