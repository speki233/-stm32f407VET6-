#ifndef USB_STORAGE_H
#define USB_STORAGE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    USB_STORAGE_EVENT_NONE = 0,
    USB_STORAGE_EVENT_ATTACHED,
    USB_STORAGE_EVENT_DETACHED,
    USB_STORAGE_EVENT_ERROR,
} usb_storage_event_t;

void usb_storage_init(void);
void usb_storage_poll(void);
bool usb_storage_is_ready(void);
usb_storage_event_t usb_storage_take_event(void);
bool usb_storage_read_block(uint32_t block, uint8_t *data);
uint32_t usb_storage_block_count(void);
uint32_t usb_storage_block_size(void);

#endif
