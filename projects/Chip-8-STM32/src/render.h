#ifndef RENDER_H
#define RENDER_H

#include "spi_tft.h"
#include "../../Chip-8/core/chip8.h"

#define SCALE 5
#define OFFSET_Y ((TFT_H - CHIP8_DISP_H * SCALE) / 2)
#define FG RGB565(0x33, 0xFF, 0x66)
#define BG COLOR_BLACK
#define STRIP_BYTES (CHIP8_DISP_W * SCALE * 2 * SCALE)

bool render_start(Chip8 *c);
bool render_busy(void);
void render_poll(void);

#endif