#ifndef USBH_CONF_H
#define USBH_CONF_H

#include "stm32f4xx_hal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define USBH_MAX_NUM_ENDPOINTS          2U
#define USBH_MAX_NUM_INTERFACES         2U
#define USBH_MAX_NUM_CONFIGURATION      1U
#define USBH_MAX_NUM_SUPPORTED_CLASS    1U
#define USBH_KEEP_CFG_DESCRIPTOR        0U
#define USBH_MAX_SIZE_CONFIGURATION     512U
#define USBH_MAX_DATA_BUFFER            512U
#define USBH_DEBUG_LEVEL                0U
#define USBH_USE_OS                     0U
#define MAX_SUPPORTED_LUN               1U

#define USBH_malloc                     malloc
#define USBH_free                       free
#define USBH_memset                     memset
#define USBH_memcpy                     memcpy

#define USBH_UsrLog(...)                do { } while (0)
#define USBH_ErrLog(...)                do { } while (0)
#define USBH_DbgLog(...)                do { } while (0)

#endif
