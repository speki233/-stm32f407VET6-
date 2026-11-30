#include "usb_storage.h"

#include "board.h"
#include "usbh_core.h"
#include "usbh_msc.h"

#include <string.h>

typedef enum {
    USB_STATE_IDLE = 0,
    USB_STATE_ENUMERATING,
    USB_STATE_CLASS_ACTIVE,
    USB_STATE_READY,
} usb_state_t;

static USBH_HandleTypeDef host;
static volatile usb_state_t state;
static volatile usb_storage_event_t pending_event;
static uint32_t capacity_blocks;
static uint16_t capacity_block_size;
static bool started;

static void usb_host_user_callback(
    USBH_HandleTypeDef *handle, uint8_t event)
{
    (void)handle;
    switch (event) {
    case HOST_USER_CONNECTION:
        state = USB_STATE_ENUMERATING;
        board_log("USB: device connected\r\n");
        break;
    case HOST_USER_CLASS_ACTIVE:
        state = USB_STATE_CLASS_ACTIVE;
        board_log("USB: MSC class active\r\n");
        break;
    case HOST_USER_DISCONNECTION:
        state = USB_STATE_IDLE;
        capacity_blocks = 0U;
        capacity_block_size = 0U;
        pending_event = USB_STORAGE_EVENT_DETACHED;
        board_log("USB: device removed\r\n");
        break;
    case HOST_USER_UNRECOVERED_ERROR:
        state = USB_STATE_IDLE;
        pending_event = USB_STORAGE_EVENT_ERROR;
        board_log("USB: unrecovered error\r\n");
        break;
    default:
        break;
    }
}

void usb_storage_init(void)
{
    memset(&host, 0, sizeof(host));
    state = USB_STATE_IDLE;
    pending_event = USB_STORAGE_EVENT_NONE;
    capacity_blocks = 0U;
    capacity_block_size = 0U;
    started = false;

    if (USBH_Init(&host, usb_host_user_callback, 0U) != USBH_OK) {
        pending_event = USB_STORAGE_EVENT_ERROR;
        return;
    }
    if (USBH_RegisterClass(&host, USBH_MSC_CLASS) != USBH_OK) {
        pending_event = USB_STORAGE_EVENT_ERROR;
        return;
    }
    if (USBH_Start(&host) != USBH_OK) {
        pending_event = USB_STORAGE_EVENT_ERROR;
        return;
    }
    started = true;
    board_log("USB: host started\r\n");
}

void usb_storage_poll(void)
{
    if (!started) {
        return;
    }
    (void)USBH_Process(&host);

    if (state == USB_STATE_CLASS_ACTIVE &&
        USBH_MSC_UnitIsReady(&host, 0U)) {
        MSC_LUNTypeDef info;
        if (USBH_MSC_GetLUNInfo(&host, 0U, &info) == USBH_OK &&
            info.capacity.block_size == 512U &&
            info.capacity.block_nbr > 0U) {
            /* SCSI READ CAPACITY reports the highest addressable LBA. */
            capacity_blocks =
                info.capacity.block_nbr == 0xFFFFFFFFUL
                    ? 0xFFFFFFFFUL
                    : info.capacity.block_nbr + 1UL;
            capacity_block_size = info.capacity.block_size;
            state = USB_STATE_READY;
            pending_event = USB_STORAGE_EVENT_ATTACHED;
            board_log(
                "USB: %lu blocks x %u bytes\r\n",
                (unsigned long)capacity_blocks,
                (unsigned)capacity_block_size);
        }
    } else if (state == USB_STATE_READY &&
               !USBH_MSC_UnitIsReady(&host, 0U)) {
        state = USB_STATE_CLASS_ACTIVE;
    }
}

bool usb_storage_is_ready(void)
{
    return state == USB_STATE_READY;
}

usb_storage_event_t usb_storage_take_event(void)
{
    const usb_storage_event_t event = pending_event;
    pending_event = USB_STORAGE_EVENT_NONE;
    return event;
}

bool usb_storage_read_block(uint32_t block, uint8_t *data)
{
    if (state != USB_STATE_READY || block >= capacity_blocks) {
        return false;
    }
    for (uint8_t attempt = 0U; attempt < 3U; ++attempt) {
        if (USBH_MSC_Read(&host, 0U, block, data, 1U) == USBH_OK) {
            return true;
        }
        HAL_Delay(2U);
    }
    board_log("USB: read failed at block %lu\r\n", (unsigned long)block);
    return false;
}

uint32_t usb_storage_block_count(void)
{
    return capacity_blocks;
}

uint32_t usb_storage_block_size(void)
{
    return capacity_block_size;
}
