#include "touch.h"

#include "board.h"
#include "lcd.h"
#include "stm32f4xx_hal.h"

#include <string.h>

#define TOUCH_SCL_PORT GPIOB
#define TOUCH_SCL_PIN  GPIO_PIN_0
#define TOUCH_SDA_PORT GPIOF
#define TOUCH_SDA_PIN  GPIO_PIN_11
#define TOUCH_INT_PORT GPIOB
#define TOUCH_INT_PIN  GPIO_PIN_1
#define TOUCH_RST_PORT GPIOC
#define TOUCH_RST_PIN  GPIO_PIN_13

#define GT_STATUS_REG 0x814EU
#define GT_POINT1_REG 0x8150U
#define GT_PRODUCT_REG 0x8140U

static touch_info_t touch;
static bool raw_landscape;
static bool did_choose_orientation;
static bool down;
static uint16_t down_x;
static uint16_t down_y;
static uint16_t last_x;
static uint16_t last_y;

static void i2c_delay(void)
{
    board_delay_us(2);
}

static void scl_release(void)
{
    HAL_GPIO_WritePin(TOUCH_SCL_PORT, TOUCH_SCL_PIN, GPIO_PIN_SET);
}

static void scl_low(void)
{
    HAL_GPIO_WritePin(TOUCH_SCL_PORT, TOUCH_SCL_PIN, GPIO_PIN_RESET);
}

static void sda_release(void)
{
    HAL_GPIO_WritePin(TOUCH_SDA_PORT, TOUCH_SDA_PIN, GPIO_PIN_SET);
}

static void sda_low(void)
{
    HAL_GPIO_WritePin(TOUCH_SDA_PORT, TOUCH_SDA_PIN, GPIO_PIN_RESET);
}

static void sda_input_mode(void)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = TOUCH_SDA_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(TOUCH_SDA_PORT, &gpio);
}

static void sda_output_mode(void)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = TOUCH_SDA_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(TOUCH_SDA_PORT, &gpio);
    sda_release();
}

static void i2c_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    gpio.Pin = TOUCH_SCL_PIN;
    HAL_GPIO_Init(TOUCH_SCL_PORT, &gpio);
    scl_release();
    sda_output_mode();
}

static void i2c_start(void)
{
    sda_release();
    scl_release();
    i2c_delay();
    sda_low();
    i2c_delay();
    scl_low();
    i2c_delay();
}

static void i2c_stop(void)
{
    sda_low();
    i2c_delay();
    scl_release();
    i2c_delay();
    sda_release();
    i2c_delay();
}

static bool i2c_write_byte(uint8_t value)
{
    for (uint8_t mask = 0x80U; mask != 0U; mask >>= 1) {
        if ((value & mask) != 0U) {
            sda_release();
        } else {
            sda_low();
        }
        i2c_delay();
        scl_release();
        i2c_delay();
        scl_low();
        i2c_delay();
    }
    sda_input_mode();
    sda_release();
    i2c_delay();
    scl_release();
    i2c_delay();
    const bool acknowledged =
        HAL_GPIO_ReadPin(TOUCH_SDA_PORT, TOUCH_SDA_PIN) == GPIO_PIN_RESET;
    scl_low();
    sda_output_mode();
    i2c_delay();
    return acknowledged;
}

static uint8_t i2c_read_byte(bool acknowledge)
{
    uint8_t value = 0U;
    sda_input_mode();
    sda_release();
    for (uint8_t i = 0U; i < 8U; ++i) {
        value <<= 1;
        scl_release();
        i2c_delay();
        if (HAL_GPIO_ReadPin(TOUCH_SDA_PORT, TOUCH_SDA_PIN) == GPIO_PIN_SET) {
            value |= 1U;
        }
        scl_low();
        i2c_delay();
    }
    sda_output_mode();
    if (acknowledge) {
        sda_low();
    } else {
        sda_release();
    }
    i2c_delay();
    scl_release();
    i2c_delay();
    scl_low();
    sda_release();
    i2c_delay();
    return value;
}

static bool gt_read(uint8_t address, uint16_t reg, uint8_t *data, size_t length)
{
    i2c_start();
    if (!i2c_write_byte((uint8_t)(address << 1)) ||
        !i2c_write_byte((uint8_t)(reg >> 8)) ||
        !i2c_write_byte((uint8_t)reg)) {
        i2c_stop();
        return false;
    }
    i2c_start();
    if (!i2c_write_byte((uint8_t)((address << 1) | 1U))) {
        i2c_stop();
        return false;
    }
    for (size_t i = 0U; i < length; ++i) {
        data[i] = i2c_read_byte(i + 1U < length);
    }
    i2c_stop();
    return true;
}

static bool gt_write_byte(uint8_t address, uint16_t reg, uint8_t value)
{
    i2c_start();
    const bool ok =
        i2c_write_byte((uint8_t)(address << 1)) &&
        i2c_write_byte((uint8_t)(reg >> 8)) &&
        i2c_write_byte((uint8_t)reg) &&
        i2c_write_byte(value);
    i2c_stop();
    return ok;
}

static void gt_reset(bool int_high)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    gpio.Pin = TOUCH_RST_PIN;
    HAL_GPIO_Init(TOUCH_RST_PORT, &gpio);
    gpio.Pin = TOUCH_INT_PIN;
    HAL_GPIO_Init(TOUCH_INT_PORT, &gpio);

    HAL_GPIO_WritePin(
        TOUCH_INT_PORT, TOUCH_INT_PIN, int_high ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(TOUCH_RST_PORT, TOUCH_RST_PIN, GPIO_PIN_RESET);
    HAL_Delay(12);
    HAL_GPIO_WritePin(TOUCH_RST_PORT, TOUCH_RST_PIN, GPIO_PIN_SET);
    HAL_Delay(12);
    HAL_GPIO_WritePin(
        TOUCH_INT_PORT, TOUCH_INT_PIN, int_high ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_Delay(80);

    gpio.Pin = TOUCH_INT_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(TOUCH_INT_PORT, &gpio);
}

static bool probe_chip(uint8_t address, bool int_high)
{
    uint8_t product[5] = {0};
    gt_reset(int_high);
    if (!gt_read(address, GT_PRODUCT_REG, product, 4U)) {
        return false;
    }
    if (product[0] == 0U || product[0] == 0xFFU) {
        return false;
    }
    memcpy(touch.chip, product, 4U);
    touch.chip[4] = '\0';
    for (size_t i = 0U; i < 4U; ++i) {
        if (touch.chip[i] < 0x20 || touch.chip[i] > 0x7E) {
            touch.chip[i] = '?';
        }
    }
    touch.address = address;
    touch.ready = true;
    return true;
}

void touch_init(void)
{
    memset(&touch, 0, sizeof(touch));
    did_choose_orientation = false;
    down = false;
    i2c_init();

    if (!probe_chip(0x14U, false) && !probe_chip(0x5DU, true) &&
        !probe_chip(0x14U, true)) {
        board_log("Touch: not found\r\n");
        return;
    }
    board_log("Touch: %s at 0x%02X\r\n", touch.chip, touch.address);
}

const touch_info_t *touch_info(void)
{
    return &touch;
}

static bool map_point(const uint8_t *point, uint16_t *x, uint16_t *y)
{
    const uint16_t raw_x =
        (uint16_t)point[0] | ((uint16_t)point[1] << 8);
    const uint16_t raw_y =
        (uint16_t)point[2] | ((uint16_t)point[3] << 8);

    if (!did_choose_orientation) {
        raw_landscape = raw_x > 520U && raw_y < 520U;
        did_choose_orientation = raw_x >= 520U || raw_y >= 520U;
    }
    if (raw_landscape) {
        *x = raw_x;
        *y = raw_y;
    } else {
        if (raw_y >= LCD_WIDTH || raw_x >= LCD_HEIGHT) {
            return false;
        }
        *x = (uint16_t)(LCD_WIDTH - 1U - raw_y);
        *y = raw_x;
    }
    return *x < LCD_WIDTH && *y < LCD_HEIGHT;
}

bool touch_poll_tap(uint16_t *x, uint16_t *y)
{
    if (!touch.ready) {
        return false;
    }
    static uint32_t last_poll;
    const uint32_t now = HAL_GetTick();
    if (now - last_poll < 15U) {
        return false;
    }
    last_poll = now;
    uint8_t status = 0U;
    if (!gt_read(touch.address, GT_STATUS_REG, &status, 1U)) {
        return false;
    }

    const uint8_t count = status & 0x0FU;
    uint16_t sx = last_x;
    uint16_t sy = last_y;
    if ((status & 0x80U) != 0U) {
        if (count > 0U && count < 6U) {
            uint8_t point[6] = {0};
            (void)gt_read(touch.address, GT_POINT1_REG, point, sizeof(point));
            if (map_point(point, &sx, &sy)) {
                last_x = sx;
                last_y = sy;
                if (!down) {
                    down = true;
                    down_x = sx;
                    down_y = sy;
                }
            }
        }
        (void)gt_write_byte(touch.address, GT_STATUS_REG, 0U);
    } else if (down) {
        down = false;
        const int dx = (int)last_x - (int)down_x;
        const int dy = (int)last_y - (int)down_y;
        if (dx * dx + dy * dy < 30 * 30) {
            *x = last_x;
            *y = last_y;
            return true;
        }
    }
    return false;
}
