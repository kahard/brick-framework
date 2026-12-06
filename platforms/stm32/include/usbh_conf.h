#pragma once

#include <stdlib.h>
#include <string.h>

// The ST USB host library's settings for both families of this platform.
#if defined(STM32H7) || defined(STM32H743xx) || defined(STM32H753xx) || defined(STM32H750xx)
#    include "stm32h7xx.h"
#else
#    include "stm32f1xx.h"
#endif

#define USBH_MAX_NUM_ENDPOINTS       2U
#define USBH_MAX_NUM_INTERFACES      2U
#define USBH_MAX_NUM_CONFIGURATION   1U
#define USBH_KEEP_CFG_DESCRIPTOR     1U
#define USBH_MAX_NUM_SUPPORTED_CLASS 1U
#define USBH_MAX_SIZE_CONFIGURATION  0x200U
#define USBH_MAX_DATA_BUFFER         0x200U
#define USBH_DEBUG_LEVEL             0U
#define USBH_USE_OS                  0U
#define USBH_IN_NAK_PROCESS          0U  // the H7's library version asks for it
#define USBH_malloc                  malloc
#define USBH_free                    free
#define USBH_memset                  memset
#define USBH_memcpy                  memcpy
#define USBH_UsrLog(...) \
    do                   \
    {                    \
    } while (0)
#define USBH_ErrLog(...) \
    do                   \
    {                    \
    } while (0)
#define USBH_DbgLog(...) \
    do                   \
    {                    \
    } while (0)
