#include "sdio_disk.h"

#include "board.h"
#include "stm32f4xx_hal.h"

#include <string.h>

static SD_HandleTypeDef hsd;

static void sdio_gpio_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_SDIO_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
               GPIO_PIN_11 | GPIO_PIN_12;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF12_SDIO;
    HAL_GPIO_Init(GPIOC, &gpio);

    gpio.Pin = GPIO_PIN_2;
    HAL_GPIO_Init(GPIOD, &gpio);
}

bool sdio_disk_init(void)
{
    memset(&hsd, 0, sizeof(hsd));
    sdio_gpio_init();

    hsd.Instance = SDIO;
    hsd.Init.ClockEdge = SDIO_CLOCK_EDGE_RISING;
    hsd.Init.ClockBypass = SDIO_CLOCK_BYPASS_DISABLE;
    hsd.Init.ClockPowerSave = SDIO_CLOCK_POWER_SAVE_DISABLE;
    hsd.Init.BusWide = SDIO_BUS_WIDE_1B;
    hsd.Init.HardwareFlowControl = SDIO_HARDWARE_FLOW_CONTROL_DISABLE;
    hsd.Init.ClockDiv = SDIO_INIT_CLK_DIV;

    if (HAL_SD_Init(&hsd) != HAL_OK) {
        board_log("SD: init failed (%lu)\r\n", (unsigned long)hsd.ErrorCode);
        return false;
    }
    hsd.Init.ClockDiv = 2U;
    if (HAL_SD_ConfigWideBusOperation(&hsd, SDIO_BUS_WIDE_4B) != HAL_OK) {
        board_log("SD: 4-bit failed, continue 1-bit\r\n");
        (void)HAL_SD_ConfigWideBusOperation(&hsd, SDIO_BUS_WIDE_1B);
    }

    HAL_SD_CardInfoTypeDef info;
    if (HAL_SD_GetCardInfo(&hsd, &info) != HAL_OK) {
        return false;
    }
    board_log(
        "SD: %lu blocks x %lu bytes, type %lu\r\n",
        (unsigned long)info.BlockNbr,
        (unsigned long)info.BlockSize,
        (unsigned long)info.CardType);
    return info.BlockNbr > 0U && info.BlockSize == 512U;
}

bool sdio_read_block(uint32_t block, uint8_t data[512])
{
    return HAL_SD_ReadBlocks(&hsd, data, block, 1U, 2500U) == HAL_OK;
}

uint32_t sdio_block_count(void)
{
    return hsd.SdCard.BlockNbr;
}

uint32_t sdio_block_size(void)
{
    return hsd.SdCard.BlockSize;
}
