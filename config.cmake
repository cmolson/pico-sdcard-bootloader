# Adjust the PICO_BOARD type as needed below. This will select the correct
# stage 2 bootloader for the flash ram on the target as well as the default
# UART and SPI configurations.
#
# Note: PICO_BOARD must be set before including pico_sdk_import.cmake
set(PICO_BOARD pico)

# Name of the '.uf2' firmware file to write to flash.
if (NOT DEFINED BOOTLOADER_FIRMWARE_FILENAME)
    set(BOOTLOADER_FIRMWARE_FILENAME "firmware.uf2")
endif()

# Typically, PICO_FLASH_SIZE_BYTES is set by the SDK based on the board type.
# math(EXPR PICO_FLASH_SIZE_BYTES "2 * 1024 * 1024" OUTPUT_FORMAT HEXADECIMAL)

# Reserve 64kB for the bootloader
math(EXPR BOOTLOADER_SIZE "64 * 1024" OUTPUT_FORMAT HEXADECIMAL)

# Configure the LED status indicator
if (NOT DEFINED BOOTLOADER_USE_LED)
    set(BOOTLOADER_USE_LED true)
endif()
if (NOT DEFINED BOOTLOADER_LED_PIN)
    set(BOOTLOADER_LED_PIN "PICO_DEFAULT_LED_PIN")
endif()

# Configure UART logging.
if (NOT DEFINED BOOTLOADER_USE_UART)
    set(BOOTLOADER_USE_UART false)
endif()
if (NOT DEFINED BOOTLOADER_UART)
    set(BOOTLOADER_UART "PICO_DEFAULT_UART")
endif()
if (NOT DEFINED BOOTLOADER_UART_TX_PIN)
    set(BOOTLOADER_UART_TX_PIN "PICO_DEFAULT_UART_TX_PIN")
endif()
if (NOT DEFINED BOOTLOADER_UART_RX_PIN)
    set(BOOTLOADER_UART_RX_PIN "PICO_DEFAULT_UART_RX_PIN")
endif()
if (NOT DEFINED BOOTLOADER_UART_BAUD_RATE)
    set(BOOTLOADER_UART_BAUD_RATE "PICO_DEFAULT_UART_BAUD_RATE")
endif()

#  Pico Pin | GPIO      | Adapter Pin | Description               
# ----------|-----------|-------------|---------------------------
#  21       | 16 (RX)   | DO          | Data out (from SD card)
#  22       | 17        | CS / SS     | Chip select
#  24       | 18 (SCK)  | SCK         | Serial clock
#  25       | 19 (TX)   | DI          | Data in (to SD card)
#  23       | GND       | GND / VSS   | Ground
#  36       | 3V3 (Out) | 3V3 / VCC   | Power
#  29       | 22 (In)   | CD or DAT3  | Card detect (if used)

if (NOT DEFINED BOOTLOADER_SD_SPI)
    set(BOOTLOADER_SD_SPI "PICO_DEFAULT_SPI")
endif()
if (NOT DEFINED BOOTLOADER_SD_SPI_SCK_PIN)
    set(BOOTLOADER_SD_SPI_SCK_PIN "PICO_DEFAULT_SPI_SCK_PIN")
endif()
if (NOT DEFINED BOOTLOADER_SD_SPI_TX_PIN)
    set(BOOTLOADER_SD_SPI_TX_PIN "PICO_DEFAULT_SPI_TX_PIN")
endif()
if (NOT DEFINED BOOTLOADER_SD_SPI_RX_PIN)
    set(BOOTLOADER_SD_SPI_RX_PIN "PICO_DEFAULT_SPI_RX_PIN")
endif()
if (NOT DEFINED BOOTLOADER_SD_SPI_CSN_PIN)
    set(BOOTLOADER_SD_SPI_CSN_PIN "PICO_DEFAULT_SPI_CSN_PIN")
endif()

# Optionally use the card detect pin to determine if an SD card is present.
# If not used, the bootloader will poll for the SD card by seeing if it responds
# to commands.
if (NOT DEFINED BOOTLOADER_SD_USE_DETECT)
    set(BOOTLOADER_SD_USE_DETECT false)
endif()
if (NOT DEFINED BOOTLOADER_SD_DETECT_PIN)
    set(BOOTLOADER_SD_DETECT_PIN 22)
endif()

# SD card SPI baud rate: 12.5MHz
if (NOT DEFINED BOOTLOADER_SD_BAUD_RATE)
    set(BOOTLOADER_SD_BAUD_RATE 12500000)
endif()

# Optionally configure an Efinix FPGA from the SD card before programming, so
# a display driven by the FPGA stays alive through the update. Off by default;
# boards enable it and supply their pins via -D cache options (values below
# are examples for the EconoPET 40/8096).
if (NOT DEFINED BOOTLOADER_FPGA_PRELOAD)
    set(BOOTLOADER_FPGA_PRELOAD false)
endif()
if (NOT DEFINED BOOTLOADER_FPGA_BITSTREAM_FILENAME)
    set(BOOTLOADER_FPGA_BITSTREAM_FILENAME "/fpga/EconoPET.hex.bin")
endif()
if (NOT DEFINED BOOTLOADER_FPGA_SPI_INSTANCE)
    set(BOOTLOADER_FPGA_SPI_INSTANCE spi0)
endif()
if (NOT DEFINED BOOTLOADER_FPGA_SPI_MHZ)
    set(BOOTLOADER_FPGA_SPI_MHZ 24)
endif()
if (NOT DEFINED BOOTLOADER_FPGA_SPI_CSN_GP)
    set(BOOTLOADER_FPGA_SPI_CSN_GP 5)
endif()
if (NOT DEFINED BOOTLOADER_FPGA_SPI_SCK_GP)
    set(BOOTLOADER_FPGA_SPI_SCK_GP 6)
endif()
if (NOT DEFINED BOOTLOADER_FPGA_SPI_SDO_GP)
    set(BOOTLOADER_FPGA_SPI_SDO_GP 7)
endif()
if (NOT DEFINED BOOTLOADER_FPGA_SPI_SDI_GP)
    set(BOOTLOADER_FPGA_SPI_SDI_GP 4)
endif()
if (NOT DEFINED BOOTLOADER_FPGA_CRESET_GP)
    set(BOOTLOADER_FPGA_CRESET_GP 26)
endif()
if (NOT DEFINED BOOTLOADER_FPGA_CLK_GP)
    set(BOOTLOADER_FPGA_CLK_GP 15)
endif()
# FPGA PLL reference = SYS_KHZ / CLK_DIV (270 MHz / 15 = 18 MHz).
if (NOT DEFINED BOOTLOADER_FPGA_CLK_DIV)
    set(BOOTLOADER_FPGA_CLK_DIV 15)
endif()
if (NOT DEFINED BOOTLOADER_FPGA_SYS_KHZ)
    set(BOOTLOADER_FPGA_SYS_KHZ 270000)
endif()

# Keep the installed stage-3 bootloader in sync with the card's bootloader.uf2
# (see src/boot3/self_update.c). The card becomes authoritative, downgrades
# included.
if (NOT DEFINED BOOTLOADER_SELF_UPDATE)
    set(BOOTLOADER_SELF_UPDATE false)
endif()
if (NOT DEFINED BOOTLOADER_SELF_FILENAME)
    set(BOOTLOADER_SELF_FILENAME "bootloader.uf2")
endif()
