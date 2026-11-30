#ifndef TOUCH_H
#define TOUCH_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool ready;
    char chip[8];
    uint8_t address;
} touch_info_t;

void touch_init(void);
const touch_info_t *touch_info(void);
bool touch_poll_tap(uint16_t *x, uint16_t *y);

#endif
