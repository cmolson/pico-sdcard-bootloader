/**
 * https://github.com/DLehenbauer/pico-sdcard-bootloader
 * SPDX-License-Identifier: 0BSD
 */

// Optional: configure an Efinix Trion FPGA over passive SPI at power-on. On boards where
// the FPGA drives a CRT, this keeps the display alive through the bootloader phase.

#include "fpga_preload.h"

#ifdef BOOTLOADER_FPGA_PRELOAD

// Pico SDK
#include <hardware/clocks.h>
#include <hardware/gpio.h>
#include <hardware/pwm.h>
#include <hardware/spi.h>
#include <hardware/vreg.h>
#include <pico/stdlib.h>

// SPI/FatFS
#include <ff.h>

static void spi_zeros(size_t count) {
    uint8_t zeros[64] = {0};
    while (count > 0) {
        const size_t n = count < sizeof(zeros) ? count : sizeof(zeros);
        spi_write_blocking(BOOTLOADER_FPGA_SPI_INSTANCE, zeros, n);
        count -= n;
    }
}

void fpga_preload() {
    // CRESET_N is pulled low so the read below is deterministic. A JTAG programmer
    // actively drives the pin high while it owns the FPGA, overriding the pull.
    gpio_init(BOOTLOADER_FPGA_CRESET_GP);
    gpio_pull_down(BOOTLOADER_FPGA_CRESET_GP);

    // The FPGA PLL wants its reference clock during configuration. We raise the system
    // clock so an integer PWM divider lands on the reference exactly (SYS_KHZ / CLK_DIV).
    // This overclocks the RP2040 well past its 133MHz rating, so the core voltage goes
    // up first and gets a moment to settle.
    vreg_set_voltage(VREG_VOLTAGE_1_20);
    sleep_ms(10);
    if (!set_sys_clock_khz(BOOTLOADER_FPGA_SYS_KHZ, false)) {
        return;
    }

    // The SD card's SPI divider was configured at the boot clock when the card was
    // mounted; re-trim it for the new clk_peri or every later SD read fails.
    spi_set_baudrate(__CONCAT(spi, BOOTLOADER_SD_SPI), BOOTLOADER_SD_BAUD_RATE);

    const uint slice = pwm_gpio_to_slice_num(BOOTLOADER_FPGA_CLK_GP);
    const uint channel = pwm_gpio_to_channel(BOOTLOADER_FPGA_CLK_GP);
    pwm_config config = pwm_get_default_config();
    pwm_config_set_wrap(&config, BOOTLOADER_FPGA_CLK_DIV - 1);
    pwm_init(slice, &config, /* start: */ true);
    pwm_set_chan_level(slice, channel, 2);
    gpio_set_drive_strength(BOOTLOADER_FPGA_CLK_GP, GPIO_DRIVE_STRENGTH_2MA);
    gpio_set_function(BOOTLOADER_FPGA_CLK_GP, GPIO_FUNC_PWM);

    spi_init(BOOTLOADER_FPGA_SPI_INSTANCE, BOOTLOADER_FPGA_SPI_MHZ * 1000 * 1000);
    gpio_set_function(BOOTLOADER_FPGA_SPI_SCK_GP, GPIO_FUNC_SPI);
    gpio_set_function(BOOTLOADER_FPGA_SPI_SDO_GP, GPIO_FUNC_SPI);
    gpio_set_function(BOOTLOADER_FPGA_SPI_SDI_GP, GPIO_FUNC_SPI);

    gpio_init(BOOTLOADER_FPGA_SPI_CSN_GP);
    gpio_set_dir(BOOTLOADER_FPGA_SPI_CSN_GP, GPIO_OUT);
    gpio_put(BOOTLOADER_FPGA_SPI_CSN_GP, 1);

    // A JTAG programmer holds CRESET_N high, so we leave the FPGA to it.
    if (gpio_get(BOOTLOADER_FPGA_CRESET_GP)) {
        return;
    }

    FIL file;
    if (f_open(&file, BOOTLOADER_FPGA_BITSTREAM_FILENAME, FA_READ | FA_OPEN_EXISTING) != FR_OK) {
        return;
    }

    // Clean CRESET_N pulse to initiate configuration.
    gpio_set_dir(BOOTLOADER_FPGA_CRESET_GP, GPIO_OUT);
    gpio_put(BOOTLOADER_FPGA_CRESET_GP, 1);
    sleep_ms(1);
    gpio_put(BOOTLOADER_FPGA_CRESET_GP, 0);
    sleep_ms(1);

    // Efinix configuration is SPI mode 3. We clock the polarity change through while
    // CS_N is deasserted, then select passive SPI by sampling CS_N low on the rising
    // edge of CRESET_N.
    spi_set_format(BOOTLOADER_FPGA_SPI_INSTANCE, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
    spi_zeros(1);
    sleep_ms(1);
    gpio_put(BOOTLOADER_FPGA_SPI_CSN_GP, 0);
    sleep_ms(1);
    gpio_put(BOOTLOADER_FPGA_CRESET_GP, 1);
    sleep_ms(1);

    uint8_t buffer[512];
    UINT bytes_read = 0;
    do {
        if (f_read(&file, buffer, sizeof(buffer), &bytes_read) != FR_OK) {
            break;
        }
        spi_write_blocking(BOOTLOADER_FPGA_SPI_INSTANCE, buffer, bytes_read);
    } while (bytes_read == sizeof(buffer));
    f_close(&file);

    // The Trion needs >= 100 further clocks after the last data byte.
    spi_zeros(64);   // 512 clocks
    gpio_put(BOOTLOADER_FPGA_SPI_CSN_GP, 1);
}

#endif  // BOOTLOADER_FPGA_PRELOAD
