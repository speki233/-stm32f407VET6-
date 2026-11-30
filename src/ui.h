#ifndef UI_H
#define UI_H

#include "fat32.h"

#include <stdbool.h>

void ui_run(
    fat32_fs_t *tf_fs, bool tf_ready, fat32_fs_t *usb_fs);

#endif
