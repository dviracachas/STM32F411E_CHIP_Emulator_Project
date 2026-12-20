#include "render.h"
#include "uart.h"
#include <string.h>

// Print display using UART
void print_display(const Chip8 *c)
{
    uart_puts("\x1b[2J");
    uart_puts("\x1b[H");
    for (unsigned y = 0; y < CHIP8_DISP_H; y++) {
        for (unsigned x = 0; x < CHIP8_DISP_W; x++) {
            if (c->display[x + y * CHIP8_DISP_W]) {
                uart_putc('#');
            } else {
                uart_putc('.');
            }
        }
        uart_putc('\r');
        uart_putc('\n');
    }
}

static struct {
    bool busy;
    bool pending;  // Built strip is waiting for the DMA
    uint8_t cur;   // Buffer currently (or last) sent
    uint8_t built; // Number of CHIP-8 rows built so far
} rs;

// Initialize DMA2 for use with SPI1
static uint8_t strips[2][STRIP_BYTES];
static uint8_t snap[CHIP8_DISP_W * CHIP8_DISP_H];

/*
static uint16_t line[CHIP8_DISP_W * SCALE];
void render(const Chip8 *c) // Blocking render, unused at the moment
{
    disp_set_window(0, OFFSET_Y, TFT_W - 1, OFFSET_Y + CHIP8_DISP_H * SCALE - 1);

    for (unsigned y = 0; y < CHIP8_DISP_H; y++) {
        for (unsigned x = 0; x < CHIP8_DISP_W; x++) {
            uint16_t col = c->display[x + y * CHIP8_DISP_W] ? FG : BG;
            for (unsigned k = 0; k < SCALE; k++) {
                line[x * SCALE + k] = col;
            }
        }
        for (unsigned r = 0; r < SCALE; r++) {
            for (unsigned i = 0; i < CHIP8_DISP_W * SCALE; i++) {
                spi_write(line[i] >> 8);
                spi_write(line[i] & 0xFF);
            }
        }
    }
    tft_stream_end();
} */

static void strip_build(uint8_t *dst, unsigned y)
{
    const uint8_t fg_hi = FG >> 8, fg_lo = FG & 0xFF;
    const uint8_t bg_hi = BG >> 8, bg_lo = BG & 0xFF;
    uint8_t *p = dst;

    for (unsigned x = 0; x < CHIP8_DISP_W; x++) {
        uint8_t hi = snap[x + y * CHIP8_DISP_W] ? fg_hi : bg_hi;
        uint8_t lo = snap[x + y * CHIP8_DISP_W] ? fg_lo : bg_lo;
        for (unsigned k = 0; k < SCALE; k++) {
            *p++ = hi;
            *p++ = lo;
        }
    }
    for (unsigned r = 1; r < SCALE; r++) {
        memcpy(dst + r * CHIP8_DISP_W * SCALE * 2, dst, CHIP8_DISP_W * SCALE * 2);
    }
}

bool render_busy(void)
{
    return rs.busy;
}

bool render_start(Chip8 *c)
{
    if (rs.busy || !c->display_dirty)
        return false;

    c->display_dirty = false; // Clear before copying
    memcpy(snap, c->display, sizeof snap);

    disp_set_window(0, OFFSET_Y, TFT_W - 1, OFFSET_Y + CHIP8_DISP_H * SCALE - 1);
    // Polled SPI is no longer used until the frame ends

    rs.busy = true;
    rs.cur = 0;
    strip_build(strips[0], 0);
    tft_stream_dma(strips[0], STRIP_BYTES); // Row 0 is sending
    strip_build(strips[1], 1);              // Row 1 is built meanwhile
    rs.built = 2;
    rs.pending = true;
    return true;
}

void render_poll(void)
{
    if (!rs.busy || !tft_stream_done())
        return;

    if (rs.pending) {
        rs.cur ^= 1;
        tft_stream_dma(strips[rs.cur], STRIP_BYTES);
        rs.pending = false;
        if (rs.built < CHIP8_DISP_H) {
            strip_build(strips[rs.cur ^ 1], rs.built++);
            rs.pending = true;
        }
    } else { // The last strip is sent
        tft_stream_end();
        rs.busy = false;
    }
}