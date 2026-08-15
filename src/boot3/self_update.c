/**
 * https://github.com/DLehenbauer/pico-sdcard-bootloader
 * SPDX-License-Identifier: 0BSD
 */

// Optional: keep the installed stage-3 bootloader in sync with the copy on the SD
// card, so the card is authoritative for the bootloader as it already is for
// firmware. Only the bootloader's own region is ever rewritten.

#include "self_update.h"

#ifdef BOOTLOADER_SELF_UPDATE

// Standard
#include <assert.h>
#include <stdbool.h>
#include <string.h>

// Pico SDK
#include <boot/uf2.h>
#include <hardware/flash.h>
#include <hardware/structs/scb.h>
#include <hardware/structs/psm.h>
#include <hardware/structs/watchdog.h>
#include <hardware/sync.h>
#include <hardware/watchdog.h>
#include <pico/stdlib.h>

// SPI/FatFS
#include <ff.h>

// Project
#include "diag.h"
#include "vector_table.h"

#define SELF_REGION_OFFSET (PICO_FLASH_SIZE_BYTES - BOOTLOADER_SIZE)

// Private to the SDK's watchdog.c; watchdog_enable_caused_reboot() compares
// scratch[4] against this value.
#define WATCHDOG_NON_REBOOT_MAGIC 0x6ab73121

static_assert(SELF_REGION_OFFSET % FLASH_SECTOR_SIZE == 0 && BOOTLOADER_SIZE % FLASH_SECTOR_SIZE == 0,
    "BOOTLOADER_SIZE must be a whole number of flash sectors");

// Staged image of the bootloader region. We seed it from the current flash contents so
// pages the UF2 does not cover are preserved. The 64kB sits in .bss whether or not a
// bootloader.uf2 is ever present.
static uint8_t image[BOOTLOADER_SIZE];

// This runs entirely from RAM, since the code executing it is itself part of the region
// we're about to erase, and it never returns into flash. When firmware is installed we
// finish with the same enter-firmware watchdog reset run_firmware() would have done, so
// a bootloader update costs no extra reset; the register writes are inlined here because
// nothing in flash may be called once the region is reprogrammed. Without firmware we
// fall back to a plain SYSRESETREQ into the new bootloader.
static void __not_in_flash_func(self_flash_and_reset)(bool firmware_ok) {
    (void) save_and_disable_interrupts();
    flash_range_erase(SELF_REGION_OFFSET, BOOTLOADER_SIZE);
    flash_range_program(SELF_REGION_OFFSET, image, BOOTLOADER_SIZE);

    if (firmware_ok) {
        // watchdog_enable(0, true), unrolled: reset everything but ROSC/XOSC,
        // mark the reboot as "enter firmware", and trigger immediately.
        hw_clear_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_ENABLE_BITS);
        hw_set_bits(&psm_hw->wdsel, PSM_WDSEL_BITS & ~(PSM_WDSEL_ROSC_BITS | PSM_WDSEL_XOSC_BITS));
        hw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_PAUSE_DBG0_BITS |
                                        WATCHDOG_CTRL_PAUSE_DBG1_BITS |
                                        WATCHDOG_CTRL_PAUSE_JTAG_BITS);
        watchdog_hw->scratch[4] = WATCHDOG_NON_REBOOT_MAGIC;
        hw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_TRIGGER_BITS);
    } else {
        scb_hw->aircr = 0x05FA0004u;   // VECTKEY | SYSRESETREQ
    }
    while (true) { tight_loop_contents(); }
}

void self_update(bool firmware_ok) {
    // Once per boot: in the no-firmware retry loop there is nothing new to read.
    static bool ran = false;
    if (ran) {
        return;
    }
    ran = true;

    FIL file;
    if (f_open(&file, BOOTLOADER_SELF_FILENAME, FA_READ | FA_OPEN_EXISTING) != FR_OK) {
        return;
    }

    memcpy(image, (const void*) (XIP_BASE + SELF_REGION_OFFSET), BOOTLOADER_SIZE);

    // Validation mirrors the firmware path (prog.c): magic numbers, family ID, page
    // size and alignment, and a complete block count. Unlike the firmware path, blocks
    // are staged by address, so ordering doesn't matter.
    bool valid = true;
    uint32_t num_blocks = 0;
    uint32_t accepted = 0;
    struct uf2_block block;

    while (valid) {
        UINT n = 0;
        if (f_read(&file, &block, sizeof(block), &n) != FR_OK) { valid = false; break; }
        if (n == 0) break;
        if (n != sizeof(block)) { valid = false; break; }

        if (block.magic_start0 != UF2_MAGIC_START0 ||
            block.magic_start1 != UF2_MAGIC_START1 ||
            block.magic_end != UF2_MAGIC_END) { valid = false; break; }

        if ((block.flags & UF2_FLAG_FAMILY_ID_PRESENT) == 0 ||
            block.file_size != RP2040_FAMILY_ID) continue;
        if ((block.flags & UF2_FLAG_NOT_MAIN_FLASH) != 0) continue;

        if (block.payload_size != FLASH_PAGE_SIZE) { valid = false; break; }
        if ((block.target_addr % FLASH_PAGE_SIZE) != 0) { valid = false; break; }

        // Every block must claim the same total, and we must see all of them before
        // programming; a truncated copy of the file must not produce a mixed image.
        if (accepted == 0) {
            if (block.num_blocks == 0) { valid = false; break; }
            num_blocks = block.num_blocks;
        } else if (block.num_blocks != num_blocks) { valid = false; break; }

        // Sector zero (stage 2 and the firmware vector page) is shared with the
        // installed firmware, so we skip it rather than clobber either. This also
        // means a changed stage 2 can only be installed over USB.
        if (block.target_addr < XIP_BASE + FLASH_SECTOR_SIZE) { accepted++; continue; }

        // Everything else must land inside the bootloader's own region; anything
        // outside means this is not a bootloader image. Bounding the computed offset
        // avoids wrapping on file-supplied addresses.
        if (block.target_addr < XIP_BASE + SELF_REGION_OFFSET) { valid = false; break; }
        const uint32_t off = block.target_addr - (XIP_BASE + SELF_REGION_OFFSET);
        if (off > BOOTLOADER_SIZE - FLASH_PAGE_SIZE) { valid = false; break; }

        memcpy(image + off, block.data, FLASH_PAGE_SIZE);
        accepted++;
    }
    f_close(&file);

    // A malformed or foreign file is ignored rather than fatal: the installed
    // bootloader keeps working.
    if (!valid || accepted == 0 || accepted != num_blocks) {
        return;
    }

    if (memcmp(image, (const void*) (XIP_BASE + SELF_REGION_OFFSET), BOOTLOADER_SIZE) == 0) {
        return;
    }

    // Refuse to install an image that would not boot; the installed bootloader still
    // works, so there is nothing to gain by trying.
    if (!check_vector_table((const volatile uint32_t*) image)) {
        return;
    }

    led_on();
    self_flash_and_reset(firmware_ok);
}

#endif  // BOOTLOADER_SELF_UPDATE
