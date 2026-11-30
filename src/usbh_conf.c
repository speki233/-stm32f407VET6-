#include "usbh_core.h"

#include "stm32f4xx_hal.h"

HCD_HandleTypeDef hhcd;

void HAL_HCD_MspInit(HCD_HandleTypeDef *hcd)
{
    GPIO_InitTypeDef gpio = {0};
    if (hcd->Instance != USB_OTG_FS) {
        return;
    }

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USB_OTG_FS_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_11 | GPIO_PIN_12;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF10_OTG_FS;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin = GPIO_PIN_15;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = 0U;
    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_15, GPIO_PIN_RESET);

    HAL_NVIC_SetPriority(OTG_FS_IRQn, 6U, 0U);
    HAL_NVIC_EnableIRQ(OTG_FS_IRQn);
}

void HAL_HCD_MspDeInit(HCD_HandleTypeDef *hcd)
{
    if (hcd->Instance == USB_OTG_FS) {
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_15, GPIO_PIN_RESET);
        HAL_NVIC_DisableIRQ(OTG_FS_IRQn);
        __HAL_RCC_USB_OTG_FS_CLK_DISABLE();
    }
}

void HAL_HCD_SOF_Callback(HCD_HandleTypeDef *hcd)
{
    USBH_LL_IncTimer(hcd->pData);
}

void HAL_HCD_Connect_Callback(HCD_HandleTypeDef *hcd)
{
    USBH_LL_Connect(hcd->pData);
}

void HAL_HCD_Disconnect_Callback(HCD_HandleTypeDef *hcd)
{
    USBH_LL_Disconnect(hcd->pData);
}

void HAL_HCD_PortEnabled_Callback(HCD_HandleTypeDef *hcd)
{
    USBH_LL_PortEnabled(hcd->pData);
}

void HAL_HCD_PortDisabled_Callback(HCD_HandleTypeDef *hcd)
{
    USBH_LL_PortDisabled(hcd->pData);
}

void HAL_HCD_HC_NotifyURBChange_Callback(
    HCD_HandleTypeDef *hcd, uint8_t channel, HCD_URBStateTypeDef state)
{
    (void)hcd;
    (void)channel;
    (void)state;
}

USBH_StatusTypeDef USBH_LL_Init(USBH_HandleTypeDef *host)
{
    hhcd.Instance = USB_OTG_FS;
    hhcd.Init.Host_channels = 11U;
    hhcd.Init.dma_enable = 0U;
    hhcd.Init.low_power_enable = 0U;
    hhcd.Init.phy_itface = HCD_PHY_EMBEDDED;
    hhcd.Init.Sof_enable = 0U;
    hhcd.Init.speed = HCD_SPEED_FULL;
    hhcd.Init.vbus_sensing_enable = 0U;
    hhcd.Init.lpm_enable = 0U;
    hhcd.pData = host;
    host->pData = &hhcd;

    if (HAL_HCD_Init(&hhcd) != HAL_OK) {
        return USBH_FAIL;
    }
    USBH_LL_SetTimer(host, HAL_HCD_GetCurrentFrame(&hhcd));
    return USBH_OK;
}

USBH_StatusTypeDef USBH_LL_DeInit(USBH_HandleTypeDef *host)
{
    return HAL_HCD_DeInit(host->pData) == HAL_OK ? USBH_OK : USBH_FAIL;
}

USBH_StatusTypeDef USBH_LL_Start(USBH_HandleTypeDef *host)
{
    return HAL_HCD_Start(host->pData) == HAL_OK ? USBH_OK : USBH_FAIL;
}

USBH_StatusTypeDef USBH_LL_Stop(USBH_HandleTypeDef *host)
{
    return HAL_HCD_Stop(host->pData) == HAL_OK ? USBH_OK : USBH_FAIL;
}

USBH_SpeedTypeDef USBH_LL_GetSpeed(USBH_HandleTypeDef *host)
{
    switch (HAL_HCD_GetCurrentSpeed(host->pData)) {
    case 0U:
        return USBH_SPEED_HIGH;
    case 2U:
        return USBH_SPEED_LOW;
    default:
        return USBH_SPEED_FULL;
    }
}

USBH_StatusTypeDef USBH_LL_ResetPort(USBH_HandleTypeDef *host)
{
    return HAL_HCD_ResetPort(host->pData) == HAL_OK ? USBH_OK : USBH_FAIL;
}

uint32_t USBH_LL_GetLastXferSize(
    USBH_HandleTypeDef *host, uint8_t pipe)
{
    return HAL_HCD_HC_GetXferCount(host->pData, pipe);
}

USBH_StatusTypeDef USBH_LL_OpenPipe(
    USBH_HandleTypeDef *host, uint8_t pipe, uint8_t endpoint,
    uint8_t address, uint8_t speed, uint8_t endpoint_type,
    uint16_t max_packet)
{
    return HAL_HCD_HC_Init(
               host->pData, pipe, endpoint, address, speed,
               endpoint_type, max_packet) == HAL_OK
               ? USBH_OK
               : USBH_FAIL;
}

USBH_StatusTypeDef USBH_LL_ActivatePipe(
    USBH_HandleTypeDef *host, uint8_t pipe)
{
    (void)host;
    (void)pipe;
    return USBH_OK;
}

USBH_StatusTypeDef USBH_LL_ClosePipe(
    USBH_HandleTypeDef *host, uint8_t pipe)
{
    return HAL_HCD_HC_Halt(host->pData, pipe) == HAL_OK
               ? USBH_OK
               : USBH_FAIL;
}

USBH_StatusTypeDef USBH_LL_SubmitURB(
    USBH_HandleTypeDef *host, uint8_t pipe, uint8_t direction,
    uint8_t endpoint_type, uint8_t token, uint8_t *buffer,
    uint16_t length, uint8_t do_ping)
{
    return HAL_HCD_HC_SubmitRequest(
               host->pData, pipe, direction, endpoint_type, token,
               buffer, length, do_ping) == HAL_OK
               ? USBH_OK
               : USBH_FAIL;
}

USBH_URBStateTypeDef USBH_LL_GetURBState(
    USBH_HandleTypeDef *host, uint8_t pipe)
{
    return (USBH_URBStateTypeDef)HAL_HCD_HC_GetURBState(host->pData, pipe);
}

USBH_StatusTypeDef USBH_LL_DriverVBUS(
    USBH_HandleTypeDef *host, uint8_t state)
{
    (void)host;
    HAL_GPIO_WritePin(
        GPIOA, GPIO_PIN_15, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_Delay(100U);
    return USBH_OK;
}

USBH_StatusTypeDef USBH_LL_SetToggle(
    USBH_HandleTypeDef *host, uint8_t pipe, uint8_t toggle)
{
    if (hhcd.hc[pipe].ep_is_in) {
        hhcd.hc[pipe].toggle_in = toggle;
    } else {
        hhcd.hc[pipe].toggle_out = toggle;
    }
    (void)host;
    return USBH_OK;
}

uint8_t USBH_LL_GetToggle(USBH_HandleTypeDef *host, uint8_t pipe)
{
    (void)host;
    return hhcd.hc[pipe].ep_is_in ? hhcd.hc[pipe].toggle_in
                                  : hhcd.hc[pipe].toggle_out;
}

void USBH_Delay(uint32_t delay_ms)
{
    HAL_Delay(delay_ms);
}

void OTG_FS_IRQHandler(void)
{
    HAL_HCD_IRQHandler(&hhcd);
}
