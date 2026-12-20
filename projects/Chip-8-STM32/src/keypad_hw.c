#include "keypad_hw.h"
#include "gpio.h"
#include "../../Chip-8/core/keypad.h"

static const keypad_config_t *cfg;
static Keypad kp;
static uint8_t kp_row;
static uint16_t kp_acc;
static volatile uint16_t kp_mask;

void kp_hw_init(const keypad_config_t *config)
{
    cfg = config;
    enable_gpio_clock(cfg->gpio_port); // Clock on for GPIOE

    for (int i = 0; i < 4; i++) {
        gpio_output_od(cfg->kp_rows[i].port, cfg->kp_rows[i].pin);
        gpio_input_pullup(cfg->kp_cols[i].port, cfg->kp_cols[i].pin);
    }
    keypad_init(&kp);
    kp_row = 0;
    cfg->kp_rows[0].port->BSRR = 1U << (cfg->kp_rows[0].pin + 16U); // Row 0 LOW
}

void kp_hw_tick(void)
{
    uint16_t cols = 0;
    for (int c = 0; c < 4; c++) {
        if (!(cfg->kp_cols[c].port->IDR & (1U << cfg->kp_cols[c].pin))) {
            cols |= (uint16_t)(1U << c);
        }
    }
    kp_acc |= (uint16_t)(cols << (kp_row * 4U));

    cfg->kp_rows[kp_row].port->BSRR = 1U << cfg->kp_rows[kp_row].pin; // Release
    kp_row = (uint8_t)((kp_row + 1U) & 3U);
    cfg->kp_rows[kp_row].port->BSRR = 1U << (cfg->kp_rows[kp_row].pin + 16U); // Next row LOW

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