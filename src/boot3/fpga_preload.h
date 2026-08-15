/**
 * https://github.com/DLehenbauer/pico-sdcard-bootloader
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

// Optionally configures an Efinix FPGA from a bitstream file on the SD card
// before the erase/program pass, so a display driven by the FPGA stays alive
// through the update. Enabled and pin-configured via config.cmake.

#ifdef BOOTLOADER_FPGA_PRELOAD
void fpga_preload();
#else
static inline void fpga_preload() {}
#endif
