#include "uart.h"

// Definitions for UART
#define PCLK1_HZ 50000000U

static struct {
    USART_TypeDef *regs;
} uart;

// Private helper functions
static void enable_gpio_clock(GPIO_TypeDef *port)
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
}

static void enable_usart_clock(USART_TypeDef *instance)
{
    // APBXENR: Register that enables the clocks of peripherals at APBX
    // RCC_APB1ENR_USART2EN: Macro that enables USART2
    if (instance == USART1)
        RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    else if (instance == USART2)
        RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
}

static void config_af_pin(GPIO_TypeDef *port, uint8_t pin, uint8_t af)
{
    // Clear port GPIOX register and then set the pin modes in the mode register
    // MODER: 32-bit register that holds the mode of all 16 pins of a port
    // AFR: 32-bit register that holds alternate functions for pins. AFR[0] has pins 0-7
    port->MODER &= ~(3U << (pin * 2));    // Set pin bits to 00
    port->MODER |= (2U << (pin * 2));     // Set pin bits to 10
    port->AFR[0] &= ~(0xFU << (pin * 4)); // Clear the 4-bit field
    port->AFR[0] |= (af << (pin * 4));    // Write 7 = AF7 = USART2
}

// Public functions
void uart_init(const uart_config_t *config)
{
    // Enable the necessary clocks
    enable_gpio_clock(config->gpio_port);
    enable_usart_clock(config->instance);

    // Configure AF7 for USART2
    config_af_pin(config->gpio_port, config->tx_pin, config->af_num);
    config_af_pin(config->gpio_port, config->rx_pin, config->af_num);

    // Set baudrate and enable USART
    config->instance->BRR = PCLK1_HZ / config->baud_rate;
    config->instance->CR1 |= USART_CR1_UE | USART_CR1_TE; // Enable USART and Tx

    setvbuf(stdout, NULL, _IONBF, 0); // No buffering

    // Save hardware pointer
    uart.regs = config->instance;
}

// Send byte using UART
void uart_putc(char c)
{
    while (!(uart.regs->SR & USART_SR_TXE)) {
    }
    uart.regs->DR = (uint8_t)c;
}

// Send string using UART
void uart_puts(const char *s)
{
    while (*s)
        uart_putc(*s++);
}

// Implement write to print in UART using printf
int _write(int fd, char *buf, int len)
{
    for (int i = 0; i < len; i++) {
        if (buf[i] == '\n')
            uart_putc('\r');
        uart_putc(buf[i]);
    }
    return len;
}