#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "stm32f411xe.h"
#include "stm32f4xx.h"
#include "gpio.h"
#include "uart.h"
#include "clock.h"
#include "timebase.h"
#include "spi_tft.h"
#include "../../Chip-8/core/chip8.h"
#include "../../Chip-8/core/keypad.h"
#include "roms.h"

#define BTN_PIN 0 // PA0

#define SCALE 5
#define OFFSET_Y ((TFT_H - CHIP8_DISP_H * SCALE) / 2)
#define FG RGB565(0x33, 0xFF, 0x66)
#define BG COLOR_BLACK
#define STRIP_BYTES (CHIP8_DISP_W * SCALE * 2 * SCALE)

static Chip8 chip;

// Tables to define Keypad pins
typedef struct {
    GPIO_TypeDef *port;
    uint8_t pin;
} kp_pin_t;
static const kp_pin_t kp_rows[4] = {{GPIOE, 13}, {GPIOE, 11}, {GPIOE, 9}, {GPIOE, 7}};
static const kp_pin_t kp_cols[4] = {{GPIOE, 14}, {GPIOE, 12}, {GPIOE, 10}, {GPIOE, 8}};

static Keypad kp;
static uint8_t kp_row;
static uint16_t kp_acc;
static volatile uint16_t kp_mask;

void kp_hw_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOEEN; // Clock on for GPIOE
    (void)RCC->AHB1ENR;

    for (int i = 0; i < 4; i++) {
        gpio_output_od(kp_rows[i].port, kp_rows[i].pin);
        gpio_input_pullup(kp_cols[i].port, kp_cols[i].pin);
    }
    keypad_init(&kp);
    kp_row = 0;
    kp_rows[0].port->BSRR = 1U << (kp_rows[0].pin + 16U); // Row 0 LOW
}

void kp_hw_tick(void)
{
    uint16_t cols = 0;
    for (int c = 0; c < 4; c++) {
        if (!(kp_cols[c].port->IDR & (1U << kp_cols[c].pin))) {
            cols |= (uint16_t)(1U << c);
        }
    }
    kp_acc |= (uint16_t)(cols << (kp_row * 4U));

    kp_rows[kp_row].port->BSRR = 1U << kp_rows[kp_row].pin; // Release
    kp_row = (uint8_t)((kp_row + 1U) & 3U);
    kp_rows[kp_row].port->BSRR = 1U << (kp_rows[kp_row].pin + 16U); // Next row LOW

    if (kp_row == 0) {
        if (keypad_update(&kp, kp_acc)) {
            kp_mask = keypad_to_chip8(keypad_pressed(&kp));
        }
        kp_acc = 0;
    }
}

uint16_t kp_hw_mask(void)
{
    return kp_mask;
}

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

static void btn_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN; // Clock on for GPIOA
    (void)RCC->AHB1ENR;                  // Short settle delay

    GPIOA->MODER &= ~(3U << (BTN_PIN * 2)); // Set BTN bits to 00 (Input)
}

typedef enum { BTN_NONE, BTN_SHORT, BTN_LONG } btn_event_t;

static btn_event_t button_poll(void) // Call once per ms
{
    static uint16_t held;
    static bool long_sent;
    bool down = GPIOA->IDR & 1U;

    if (down) {
        if (held < 0xFFFF)
            held++;
        if (held == 500 && !long_sent) {
            long_sent = true;
            return BTN_LONG;
        }
    } else {
        btn_event_t e = (held >= 30 && held < 500) ? BTN_SHORT : BTN_NONE;
        held = 0;
        long_sent = false;
        return e;
    }
    return BTN_NONE;
}

static size_t rom_index;

static void start_rom(size_t index)
{
    const rom_entry_t *e = rom_get(index);
    if (e == NULL) {
        return;
    }

    chip8_init(&chip);
    if (chip8_load_rom(&chip, e->data, e->len) != CHIP8_OK) {
        uart_puts("ROM load failed\r\n");
        return;
    }
    uart_puts("Running: ");
    uart_puts(e->name);
    uart_puts("\r\n");

    render_start(&chip);
}

// Main loop
int main(void)
{
    clock_init_100mhz();

    timebase_init();
    timebase_set_hook(kp_hw_tick);
    kp_hw_init();
    btn_init();

    const uart_config_t debug_uart = {
        .instance = USART2,
        .gpio_port = GPIOA,
        .baud_rate = 115200U,
        .tx_pin = 2,
        .rx_pin = 3,
        .af_num = 7,
    };
    uart_init(&debug_uart);
    uart_puts("\x1b[2J");

    const spi_tft_config_t debug_tft = {
        .gpio_port = GPIOA,
        .rst_pin = 3,
        .cs_pin = 4,
        .sck_pin = 5,
        .dc_pin = 6,
        .mosi_pin = 7,
        .af_num = 5,
    };
    spi_tft_init(&debug_tft);

    start_rom(0);

    static uint32_t last_tick60;
    uint32_t last_ms = millis();
    uint32_t cpu_acc = 0;

    uint32_t start = millis();
    bool reported = false;

    while (1) {
        while (last_tick60 != ticks60()) {
            last_tick60++;
            chip8_tick_timers(&chip);
        }
        while (millis() != last_ms) { // One millisecond has passed
            last_ms++;
            cpu_acc += 700;
            while (cpu_acc >= 1000) {
                Chip8Status s = chip8_step(&chip);
                if (s != CHIP8_OK) {
                    fprintf(stderr, "stopped at pc=0x%03X, status %d\n", chip.pc, s);
                    while (1) {
                    } // Crash until reset
                }
                cpu_acc -= 1000;
            }
            if (!reported && chip.display[0]) {
                reported = true;
                printf("Time elapsed: %lu ms\n", (unsigned long)(millis() - start));
            }
            switch (button_poll()) {
            case BTN_SHORT:
                rom_index = (rom_index + 1) % rom_count();
                uart_puts(rom_get(rom_index)->name);
                uart_puts("\r\n");
                break;
            case BTN_LONG:
                start_rom(rom_index);
                break;
            default:
                break;
            }
        }
        // print_display(&chip);
        static uint32_t last_render;
        render_poll();
        if (!render_busy() && chip.display_dirty && (uint32_t)(millis() - last_render) >= 16) {
            if (render_start(&chip)) {
                printf("Time to render: %lu ms\n", (unsigned long)(millis() - last_render));
                last_render = millis();
            }
        }

        static uint16_t applied;
        uint16_t m = kp_hw_mask();
        if (m != applied) {
            for (uint8_t k = 0; k < 16; k++) {
                chip8_set_key(&chip, k, (m >> k) & 1U);
            }
            applied = m;
            printf("Pressed: 0x%x\n", m);
        }
    }
}