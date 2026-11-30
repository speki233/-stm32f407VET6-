#ifndef SDIO_DISK_H
#define SDIO_DISK_H

#include <stdbool.h>
#include <stdint.h>

bool sdio_disk_init(void);
bool sdio_read_block(uint32_t block, uint8_t data[512]);
uint32_t sdio_block_count(void);
uint32_t sdio_block_size(void);

#endif
