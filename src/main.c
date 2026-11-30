#include "board.h"
#include "fat32.h"
#include "font.h"
#include "keys.h"
#include "lcd.h"
#include "sdio_disk.h"
#include "settings.h"
#include "stm32f4xx_hal.h"
#include "text.h"
#include "touch.h"
#include "ui.h"
#include "usb_storage.h"

#include <string.h>

static void boot_text(
    uint16_t x, uint16_t y, const char *text, uint8_t font_px,
    uint16_t foreground, uint16_t background)
{
    const uint8_t *cursor = (const uint8_t *)text;
    const uint8_t *end = cursor + strlen(text);
    while (cursor < end) {
        uint32_t codepoint = 0U;
        const size_t used = text_utf8_decode(
            cursor, (size_t)(end - cursor), &codepoint);
        const uint16_t glyph = font_glyph_unicode(codepoint);
        lcd_draw_glyph(
            x, y, glyph, font_px, foreground, background);
        x = (uint16_t)(x + (glyph < 95U ? font_px / 2U : font_px));
        cursor += used;
    }
}

static void draw_boot(void)
{
    lcd_fill(COLOR_PAPER);
    lcd_fill_rect(0U, 0U, LCD_WIDTH, 10U, COLOR_ACCENT);
    boot_text(
        52U, 150U, "\345\216\237\345\255\220\351\230\205\350\257\273\345\231\250", 32U, COLOR_INK, COLOR_PAPER);
    boot_text(
        54U, 196U, "TF / U\347\233\230 \346\226\207\346\234\254\351\230\205\350\257\273\345\233\272\344\273\266", 24U,
        COLOR_MUTED, COLOR_PAPER);
    boot_text(
        54U, 360U, "\346\255\243\345\234\250\345\210\235\345\247\213\345\214\226\347\241\254\344\273\266", 24U, COLOR_ACCENT, COLOR_PAPER);
}

int main(void)
{
    board_init();
    settings_load();
    keys_init();

    if (!font_init()) {
        Error_Handler();
    }
    if (!lcd_init()) {
        Error_Handler();
    }
    draw_boot();
    touch_init();

    const bool disk_ready = sdio_disk_init();
    fat32_fs_t tf_fs;
    fat32_fs_t usb_fs;
    const bool tf_ready =
        disk_ready && fat32_mount(&tf_fs, sdio_read_block);
    if (!tf_ready) {
        board_log("TF card mount failed\r\n");
    }

    usb_storage_init();
    ui_run(&tf_fs, tf_ready, &usb_fs);
    while (true) {
        __WFI();
    }
}

void Error_Handler(void)
{
    __disable_irq();
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOF_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_9 | GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOF, &gpio);
    while (true) {
        HAL_GPIO_TogglePin(GPIOF, GPIO_PIN_9 | GPIO_PIN_10);
        for (volatile uint32_t i = 0U; i < 800000U; ++i) {
            __NOP();
        }
    }
}
