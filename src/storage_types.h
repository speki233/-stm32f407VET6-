#ifndef STORAGE_TYPES_H
#define STORAGE_TYPES_H

#include <stdint.h>

typedef enum {
    STORAGE_SOURCE_NONE = 0,
    STORAGE_SOURCE_TF = 1,
    STORAGE_SOURCE_USB = 2,
} storage_source_t;

static inline const char *storage_source_label(storage_source_t source)
{
    switch (source) {
    case STORAGE_SOURCE_TF:
        return "TF";
    case STORAGE_SOURCE_USB:
        return "USB";
    default:
        return "--";
    }
}

#endif
