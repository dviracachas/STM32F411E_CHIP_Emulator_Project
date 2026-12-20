#include "gpio.h"

static void set_mode(GPIO_TypeDef *port, uint8_t pin, uint32_t mode)
{
    // Clear port GPIOX register and then set the pin modes in the mode register
    // MODER: 32-bit register that holds the mode of all 16 pins of a port
    port->MODER &= ~(3U << (pin * 2));   // Set pin bits to 00
    port->MODER |= (mode << (pin * 2U)); // Set pin bits to mode
}

void enable_gpio_clock(GPIO_TypeDef *port)
{
    // GPIOX: Port where the UART pin is located
    // RCC: Peripheral that manages the chip's clock and resets
    // AHB1ENR: Register that enables the clocks of peripherals at AHB1
    // RCC_AHB1ENR_GPIOXEN: Macro that enables GPIOX
    if (port == GPIOA)
        RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    else if (port == GPIOB)
        RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    else if (port == GPIOC)
        RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    else if (port == GPIOD)
        RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;
    else if (port == GPIOE)
        RCC->AHB1ENR |= RCC_AHB1ENR_GPIOEEN;
}

void config_af_pin(GPIO_TypeDef *port, uint8_t pin, uint8_t af)
{
    // AFR: 32-bit register that holds alternate functions for pins. AFR[0] has pins 0-7
    set_mode(port, pin, 2U); // Set pin bits to 10 (Alt. Function)
    uint8_t reg = pin / 8U;
    port->AFR[reg] &= ~(0xFU << (pin * 4)); // Clear the 4-bit field
    port->AFR[reg] |= (af << (pin * 4));    // Ex. Write 7 = AF7 = USART2
}

void set_speed(GPIO_TypeDef *port, uint8_t pin, uint32_t mode)
{
    // OSPEEDR: 32-bit register that holds the velocity mode of all 16 pins of a port
    port->OSPEEDR |= (mode << (pin * 2));
}

void gpio_config_input(GPIO_TypeDef *port, uint8_t pin)
{
    port->MODER &= ~(3U << (pin * 2)); // Set BTN bits to 00 (Input)
}

void gpio_config_output(GPIO_TypeDef *port, uint8_t pin)
{
    set_mode(port, pin, 1U);
}

// Functions to asign the pins using the defined pin tables
void gpio_input_pullup(GPIO_TypeDef *p, uint8_t pin)
{
    p->MODER &= ~(3U << (pin * 2U)); // Set pin as input
    p->PUPDR &= ~(3U << (pin * 2U)); // Clear Pull-up and Pull-Down register
    p->PUPDR |= (1U << (pin * 2U));  // Set as Pull-up
}

void gpio_output_od(GPIO_TypeDef *p, uint8_t pin)
{
    p->BSRR = 1U << pin;             // Set pin high
    p->OTYPER |= 1U << pin;          // Set as open-drain pin
    p->MODER &= ~(3U << (pin * 2U)); // Clear mode
    p->MODER |= (1U << (pin * 2U));  // Set as output
}