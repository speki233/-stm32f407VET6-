#ifndef KEYS_H
#define KEYS_H

#include <stdbool.h>

typedef enum {
    KEY_EVENT_NONE = 0,
    KEY_EVENT_UP,
    KEY_EVENT_DOWN,
    KEY_EVENT_OK,
    KEY_EVENT_HOME,
} key_event_t;

void keys_init(void);
key_event_t keys_poll(void);

#endif
