/**
 * https://github.com/DLehenbauer/pico-sdcard-bootloader
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

#include <stdbool.h>

#ifdef BOOTLOADER_SELF_UPDATE
void self_update(bool firmware_ok);
#else
static inline void self_update(bool firmware_ok) { (void) firmware_ok; }
#endif
