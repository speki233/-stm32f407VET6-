#include "lcd.h"

#include "board.h"
#include "font.h"
#include "nt35510_init.h"
#include "stm32f4xx_hal.h"

#include <stddef.h>
#include <string.h>

#define LCD_BASE_ADDRESS 0x6C000000UL
#define LCD_REG_ADDRESS  (LCD_BASE_ADDRESS | 0x0000007EUL)
#define LCD_RAM_ADDRESS  (LCD_BASE_ADDRESS | 0x00000080UL)

static volatile uint16_t *const lcd_reg =
    (volatile uint16_t *)LCD_REG_ADDRESS;
static volatile uint16_t *const lcd_ram =
    (volatile uint16_t *)LCD_RAM_ADDRESS;
static lcd_info_t display;

static void lcd_write_index(uint16_t command)
{
    *lcd_reg = command;
}

static void lcd_write_data(uint16_t data)
{
    *lcd_ram = data;
}

static void lcd_write_reg(uint16_t command, uint16_t data)
{
    lcd_write_index(command);
    lcd_write_data(data);
}

static uint16_t lcd_read_data(void)
{
    const uint16_t data = *lcd_ram;
    board_delay_us(1);
    return data;
}

static void lcd_fsmc_gpio_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_FSMC_CLK_ENABLE();

    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF12_FSMC;

    gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
               GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_14 |
               GPIO_PIN_15;
    HAL_GPIO_Init(GPIOD, &gpio);

    gpio.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
               GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 |
               GPIO_PIN_15;
    HAL_GPIO_Init(GPIOE, &gpio);

    gpio.Pin = GPIO_PIN_12;
    HAL_GPIO_Init(GPIOF, &gpio);

    gpio.Pin = GPIO_PIN_12;
    HAL_GPIO_Init(GPIOG, &gpio);

    gpio.Pin = GPIO_PIN_15;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &gpio);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_RESET);
}

static void lcd_fsmc_init(void)
{
    FSMC_Bank1->BTCR[6] = 0U;
    FSMC_Bank1->BTCR[7] = 0U;
    FSMC_Bank1E->BWTR[6] = 0U;

    FSMC_Bank1->BTCR[6] =
        (1UL << 4) |   /* 16-bit memory */
        (1UL << 12) |  /* write enable */
        (1UL << 14);   /* separate read/write timing */

    FSMC_Bank1->BTCR[7] =
        (15UL << 0) |
        (60UL << 8);

    FSMC_Bank1E->BWTR[6] =
        (3UL << 0) |
        (3UL << 8);

    FSMC_Bank1->BTCR[6] |= 1UL;
}

static uint16_t lcd_read_id(void)
{
    lcd_write_index(0xDA00);
    (void)lcd_read_data();
    lcd_write_index(0xDB00);
    const uint16_t high = lcd_read_data();
    lcd_write_index(0xDC00);
    const uint16_t low = lcd_read_data();
    return (uint16_t)((high << 8) | low);
}

static void lcd_set_window(
    uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    lcd_write_index(0x2A00U);
    lcd_write_data(x0 >> 8);
    lcd_write_index(0x2A01U);
    lcd_write_data(x0 & 0xFFU);
    lcd_write_index(0x2A02U);
    lcd_write_data(x1 >> 8);
    lcd_write_index(0x2A03U);
    lcd_write_data(x1 & 0xFFU);

    lcd_write_index(0x2B00U);
    lcd_write_data(y0 >> 8);
    lcd_write_index(0x2B01U);
    lcd_write_data(y0 & 0xFFU);
    lcd_write_index(0x2B02U);
    lcd_write_data(y1 >> 8);
    lcd_write_index(0x2B03U);
    lcd_write_data(y1 & 0xFFU);
}

static void lcd_begin_pixels(
    uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
    lcd_set_window(x, y, (uint16_t)(x + width - 1U),
                   (uint16_t)(y + height - 1U));
    lcd_write_index(0x2C00U);
}

static bool lcd_nt35510_init(void)
{
    board_delay_us(20000);
    lcd_write_reg(0x0000U, 0x0001U);
    board_delay_us(50000);
    const uint16_t id = lcd_read_id();
    display.id = id;
    board_log("LCD NT35510 ID: %04X\r\n", id);

    for (size_t i = 0U; i < nt35510_init_count; ++i) {
        lcd_write_reg(nt35510_init_table[i].command,
                      nt35510_init_table[i].data);
    }
    lcd_write_index(0x1100U);
    board_delay_us(120);
    lcd_write_index(0x2900U);

    /* Landscape, left-to-right, top-to-bottom. */
    lcd_write_reg(0x3600U, 0x00A0U);
    lcd_write_reg(0x3A00U, 0x0055U);
    display.width = LCD_WIDTH;
    display.height = LCD_HEIGHT;
    display.ready = true;
    return true;
}

bool lcd_init(void)
{
    memset(&display, 0, sizeof(display));
    lcd_fsmc_gpio_init();
    lcd_fsmc_init();
    board_delay_us(50000);
    if (!lcd_nt35510_init()) {
        return false;
    }
    lcd_fill(COLOR_PAPER);
    lcd_backlight(true);
    return true;
}

const lcd_info_t *lcd_info(void)
{
    return &display;
}

void lcd_backlight(bool enabled)
{
    HAL_GPIO_WritePin(
        GPIOB, GPIO_PIN_15, enabled ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void lcd_fill(uint16_t color)
{
    lcd_begin_pixels(0U, 0U, LCD_WIDTH, LCD_HEIGHT);
    for (uint32_t i = 0U; i < (LCD_WIDTH * LCD_HEIGHT); ++i) {
        lcd_write_data(color);
    }
}

void lcd_fill_rect(
    uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color)
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT || width == 0U || height == 0U) {
        return;
    }
    if ((uint32_t)x + width > LCD_WIDTH) {
        width = (uint16_t)(LCD_WIDTH - x);
    }
    if ((uint32_t)y + height > LCD_HEIGHT) {
        height = (uint16_t)(LCD_HEIGHT - y);
    }
    lcd_begin_pixels(x, y, width, height);
    const uint32_t count = (uint32_t)width * height;
    for (uint32_t i = 0U; i < count; ++i) {
        lcd_write_data(color);
    }
}

void lcd_hline(uint16_t x, uint16_t y, uint16_t width, uint16_t color)
{
    lcd_fill_rect(x, y, width, 1U, color);
}

void lcd_vline(uint16_t x, uint16_t y, uint16_t height, uint16_t color)
{
    lcd_fill_rect(x, y, 1U, height, color);
}

uint16_t lcd_glyph_width(uint16_t glyph, uint8_t font_px)
{
    const uint16_t units = font_advance_half_units(glyph);
    return (uint16_t)(((uint32_t)units * font_px) / 2U);
}

void lcd_draw_glyph(
    uint16_t x, uint16_t y, uint16_t glyph, uint8_t font_px,
    uint16_t foreground, uint16_t background)
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT) {
        return;
    }
    const uint8_t *bitmap = font_bitmap(glyph);
    const bool ascii = glyph < 95U;
    const uint16_t source_w = ascii ? 12U : 24U;
    const uint16_t target_w =
        (uint16_t)(((uint32_t)source_w * font_px) / 24U);
    const uint16_t target_h = font_px;

    if (target_w == 0U || (uint32_t)x + target_w > LCD_WIDTH ||
        (uint32_t)y + target_h > LCD_HEIGHT) {
        return;
    }
    if (bitmap == NULL) {
        lcd_fill_rect(x, y, target_w, target_h, background);
        lcd_fill_rect(
            (uint16_t)(x + target_w / 4U),
            (uint16_t)(y + target_h / 4U),
            (uint16_t)(target_w / 2U),
            (uint16_t)(target_h / 2U), foreground);
        return;
    }

    lcd_begin_pixels(x, y, target_w, target_h);
    for (uint16_t py = 0U; py < target_h; ++py) {
        const uint16_t sy = (uint16_t)((uint32_t)py * 24U / target_h);
        for (uint16_t px = 0U; px < target_w; ++px) {
            const uint16_t sx =
                (uint16_t)((uint32_t)px * source_w / target_w);
            const uint8_t bit =
                (uint8_t)(0x80U >> (sx & 7U));
            const uint8_t value = bitmap[sy * 3U + sx / 8U];
            lcd_write_data((value & bit) ? foreground : background);
        }
    }
}
