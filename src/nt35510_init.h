#ifndef NT35510_INIT_H
#define NT35510_INIT_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint16_t command;
    uint16_t data;
} nt35510_reg_t;

extern const nt35510_reg_t nt35510_init_table[];
extern const size_t nt35510_init_count;

#endif
