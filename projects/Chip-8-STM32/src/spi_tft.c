#include "spi_tft.h"
#include "gpio.h"
#include "timebase.h"

// Example pins for ILI9341 display (used in comments)
// RST PA3
// CS PA4
// SCK PA5
// DC PA6
// MOSI PA7

static spi_tft_config_t cfg;
static volatile bool dma_done;

// Assuming all pins are from the same port
static inline void tft_rst_high(void)
{
    gpio_set(cfg.gpio_port, cfg.rst_pin);
}
static inline void tft_rst_low(void)
{
    gpio_clear(cfg.gpio_port, cfg.rst_pin);
}
static inline void tft_dc_high(void)
{
    gpio_set(cfg.gpio_port, cfg.dc_pin);
}
static inline void tft_dc_low(void)
{
    gpio_clear(cfg.gpio_port, cfg.dc_pin);
}
static inline void tft_cs_high(void)
{
    gpio_set(cfg.gpio_port, cfg.cs_pin);
}
static inline void tft_cs_low(void)
{
    gpio_clear(cfg.gpio_port, cfg.cs_pin);
}

void dma2_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA2EN;
    (void)RCC->AHB1ENR;

    DMA2_Stream3->CR = 0;
    while (DMA2_Stream3->CR & DMA_SxCR_EN) {
    }

    DMA2_Stream3->CR |= (3U << DMA_SxCR_CHSEL_Pos); // Assign Channel 3
    DMA2_Stream3->CR |= DMA_SxCR_DIR_0;             // Direction Memory-to-peripheral
    DMA2_Stream3->CR |= DMA_SxCR_MINC;              // Increment memory address
    DMA2_Stream3->CR |= DMA_SxCR_TCIE;              // Interrupt on transfer complete

    SPI1->CR2 |= SPI_CR2_TXDMAEN; // SPI asks the DMA for data
    NVIC_EnableIRQ(DMA2_Stream3_IRQn);
}

void DMA2_Stream3_IRQHandler(void)
{
    if (DMA2->LISR & DMA_LISR_TCIF3) {
        DMA2->LIFCR = DMA_LIFCR_CTCIF3;
        dma_done = true;
    }
    if (DMA2->LISR & DMA_LISR_TEIF3) { // Transfer error
        DMA2->LIFCR = DMA_LIFCR_CTEIF3;
    }
}

void tft_stream_begin(void)
{
    tft_dc_high();
    tft_cs_low();
}

void tft_stream_dma(const uint8_t *buf, uint16_t len)
{
    dma_done = false;
    DMA2_Stream3->CR &= ~DMA_SxCR_EN;
    while (DMA2_Stream3->CR & DMA_SxCR_EN) {
    }

    DMA2->LIFCR = DMA_LIFCR_CTCIF3 | DMA_LIFCR_CHTIF3 | DMA_LIFCR_CTEIF3 | DMA_LIFCR_CDMEIF3 |
                  DMA_LIFCR_CFEIF3; // Clear stale flags

    DMA2_Stream3->PAR = (uint32_t)&SPI1->DR;
    DMA2_Stream3->M0AR = (uint32_t)buf;
    DMA2_Stream3->NDTR = len;
    DMA2_Stream3->CR |= DMA_SxCR_EN;
}

bool tft_stream_done(void)
{
    return dma_done;
}

void tft_stream_end(void)
{
    while (!(SPI1->SR & SPI_SR_TXE)) {
    }
    while (SPI1->SR & SPI_SR_BSY) {
    }
    tft_cs_high();
}

void spi_write(uint8_t b)
{
    while (!(SPI1->SR & SPI_SR_TXE)) {
    }
    SPI1->DR = b;
}

void disp_cmd(uint8_t c)
{
    tft_dc_low();
    tft_cs_low();
    spi_write(c);
    tft_stream_end();
}

void disp_data(uint8_t d)
{
    tft_stream_begin();
    spi_write(d);
    tft_stream_end();
}

void disp_rst(void)
{
    tft_rst_high();
    delay_ms(5);
    tft_rst_low();
    delay_ms(20);
    tft_rst_high();
    delay_ms(120);
}

typedef struct {
    uint8_t cmd;
    uint8_t len; // Number of data bytes
    uint8_t data[16];
    uint16_t delay_ms;
} disp_sequence;

static const disp_sequence init_seq[] = {
    {0x01, 0, {0}, 120},  // Software reset
    {0x3A, 1, {0x55}, 0}, // Pixel format (16 bits per pixel)
    {0x36, 1, {0x28}, 0}, // Memory Access Control
    {0x11, 0, {0}, 120},  // Sleep Out
    {0x29, 0, {0}, 0},    // Dispay on
    {0x00, 0, {0}, 0}     // End of sequence
};

static void disp_execute_seq(const disp_sequence *seq)
{
    for (const disp_sequence *step = seq; step->cmd != 0x00; step++) {
        disp_cmd(step->cmd);
        for (uint8_t byte = 0; byte < step->len; byte++) {
            disp_data(step->data[byte]);
        }
        delay_ms(step->delay_ms);
    }
}

static void disp_init()
{
    disp_execute_seq(init_seq);
};

void disp_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    // Clip rectangle to screen
    if (x >= TFT_W || x >= TFT_W) {
        return;
    }
    uint16_t x1 = x + w;
    if (x1 >= TFT_W) {
        x1 = TFT_W;
    }
    uint16_t y1 = y + h;
    if (y1 >= TFT_H) {
        y1 = TFT_H;
    }
    // Fill window
    disp_set_window(x, y, x1, y1);
    for (uint32_t n = 0; n < (uint32_t)w * h; n++) {
        spi_write(color >> 8);
        spi_write(color & 0xFF);
    }
    tft_stream_end();
};

static void disp_selftest()
{
    disp_clear(COLOR_BLACK);
    delay_ms(200);
    disp_clear(COLOR_RED);
    delay_ms(200);
    disp_clear(COLOR_BLUE);
    delay_ms(200);
    disp_clear(COLOR_GREEN);
    delay_ms(200);
    disp_clear(COLOR_WHITE);
    delay_ms(200);
    disp_fill_rect(50, 50, 50, 50, COLOR_RED);
    disp_fill_rect(200, 50, 50, 50, COLOR_BLUE);
    disp_fill_rect(50, 150, 50, 50, COLOR_GREEN);
    disp_fill_rect(200, 150, 50, 50, COLOR_BLACK);
};

void spi_tft_init(const spi_tft_config_t *config)
{
    cfg = *config;

    // Initialize SPI1 peripheral

    // Enable the necessary clocks for SPI
    // APB2ENR: Register that enables the clocks of peripherals at APB2ENR
    // RCC_APB2ENR_SPI1EN: Macro that enables SPI1
    // GPIOA: Port where other pins are located
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;   // Clock on for SPI1
    enable_gpio_clock(config->gpio_port); // Clock on for GPIOA

    // Set up pins SCK and MOSI
    config_af_pin(config->gpio_port, config->sck_pin,
                  config->af_num); // Write 5 = AF5 for PA5 = SPI1
    config_af_pin(config->gpio_port, config->mosi_pin,
                  config->af_num); // Write 5 = AF5 for PA7 = SPI1

    set_speed(config->gpio_port, config->sck_pin, 3U);  // Set PA5 bits to 11 (High speed)
    set_speed(config->gpio_port, config->mosi_pin, 3U); // Set PA7 bits to 11 (High speed)

    // Set up CS pin
    gpio_config_output(config->gpio_port, config->cs_pin); // Set PA4 bits to 01 (Output)
    tft_cs_high();                                         // Set PA4 to 1 (CS: Inactive)

    // Set up DC pin
    gpio_config_output(config->gpio_port, config->dc_pin); // Set PA6 bits to 01 (Output)

    // Set up RESET pin
    gpio_config_output(config->gpio_port, config->rst_pin); // Set PA3 bits to 01 (Output)

    // Set up SPI1 Control 1
    SPI1->CR1 = 0;                              // Clean register
    SPI1->CR1 |= SPI_CR1_MSTR;                  // Set as master
    SPI1->CR1 |= SPI_CR1_SSM;                   // Software slave management
    SPI1->CR1 |= SPI_CR1_SSI;                   // Internal slave select (Master mode)
    SPI1->CR1 &= ~(7U << SPI_CR1_DFF_Pos);      // Set baud rate bits to 000 (Fclk/2)
    SPI1->CR1 &= ~(1U << SPI_CR1_DFF_Pos);      // Set Data frame bit to 0 (8 bits)
    SPI1->CR1 &= ~(1U << SPI_CR1_LSBFIRST_Pos); // Set LSB bit to 0 (Most significant bit first)

    SPI1->CR1 |= SPI_CR1_SPE; // SPI Enable

    // Initialize DMA2
    dma2_init();

    // Initialize screen
    disp_rst();
    disp_init();
    disp_clear(COLOR_BLACK);
    // disp_selftest();
}

void disp_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    disp_cmd(0x2A);
    disp_data(x0 >> 8);
    disp_data(x0 & 0xFF);
    disp_data(x1 >> 8);
    disp_data(x1 & 0xFF);
    disp_cmd(0x2B);
    disp_data(y0 >> 8);
    disp_data(y0 & 0xFF);
    disp_data(y1 >> 8);
    disp_data(y1 & 0xFF);
    disp_cmd(0x2C);
    tft_stream_begin();
};

void disp_clear(uint16_t color)
{
    disp_fill_rect(0, 0, TFT_W, TFT_H, color);
};

void disp_draw_pixel(uint16_t x, uint16_t y, uint16_t color)
{
    disp_fill_rect(x, y, 1, 1, color);
};