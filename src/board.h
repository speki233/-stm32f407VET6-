#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

void board_init(void);
void board_delay_us(uint32_t us);
void board_log(const char *fmt, ...);
void Error_Handler(void);

#endif
