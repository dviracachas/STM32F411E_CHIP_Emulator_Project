#include "button.h"
#include "gpio.h"

static const button_config_t *cfg;

void btn_init(const button_config_t *config)
{
    cfg = config;
    enable_gpio_clock(cfg->gpio_port); // Clock on for GPIOA
    gpio_config_input(cfg->gpio_port, cfg->pin);
}

btn_event_t button_poll(void) // Call once per ms
{
    static uint16_t held;
    static bool long_sent;
    bool down = cfg->gpio_port->IDR & (1U << cfg->pin);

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