FW = C:/Users/fbois/STM32Cube/Repository/STM32Cube_FW_WB_V1.23.0

CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE = arm-none-eabi-size

MCU = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
DEFS = -DSTM32WB55xx -DUSE_HAL_DRIVER -DCORE_CM4

INCS = \
 -ICore/Inc \
 -ISTM32_WPAN/App \
 -I$(FW)/Drivers/CMSIS/Include \
 -I$(FW)/Drivers/CMSIS/Device/ST/STM32WBxx/Include \
 -I$(FW)/Drivers/STM32WBxx_HAL_Driver/Inc \
 -I$(FW)/Drivers/STM32WBxx_HAL_Driver/Inc/Legacy \
 -I$(FW)/Drivers/BSP/P-NUCLEO-WB55.Nucleo \
 -I$(FW)/Middlewares/ST/STM32_WPAN \
 -I$(FW)/Middlewares/ST/STM32_WPAN/ble \
 -I$(FW)/Middlewares/ST/STM32_WPAN/ble/core \
 -I$(FW)/Middlewares/ST/STM32_WPAN/ble/core/auto \
 -I$(FW)/Middlewares/ST/STM32_WPAN/ble/core/template \
 -I$(FW)/Middlewares/ST/STM32_WPAN/ble/svc/Inc \
 -I$(FW)/Middlewares/ST/STM32_WPAN/ble/svc/Src \
 -I$(FW)/Middlewares/ST/STM32_WPAN/interface/patterns/ble_thread \
 -I$(FW)/Middlewares/ST/STM32_WPAN/interface/patterns/ble_thread/tl \
 -I$(FW)/Middlewares/ST/STM32_WPAN/interface/patterns/ble_thread/shci \
 -I$(FW)/Middlewares/ST/STM32_WPAN/utilities \
 -I$(FW)/Utilities/lpm/tiny_lpm \
 -I$(FW)/Utilities/sequencer

CFLAGS = $(MCU) $(DEFS) $(INCS) -Os -ffunction-sections -fdata-sections -Wall -std=gnu11
ASFLAGS = $(MCU) -x assembler-with-cpp
LDFLAGS = $(MCU) -TSTM32WB55RGVX_FLASH.ld --specs=nosys.specs --specs=nano.specs -Wl,--gc-sections -Wl,-Map=build/BLE_Ota_SmileWatch.map

SRCS = \
 Core/Src/app_debug.c \
 Core/Src/app_entry.c \
 Core/Src/flash_driver.c \
 Core/Src/hw_timerserver.c \
 Core/Src/hw_uart.c \
 Core/Src/main.c \
 Core/Src/stm32_lpm_if.c \
 Core/Src/stm32wbxx_it.c \
 Core/Src/system_stm32wbxx.c \
 STM32_WPAN/App/app_ble.c \
 STM32_WPAN/App/otas_app.c \
 STM32_WPAN/Target/hw_ipcc.c \
 $(FW)/Utilities/lpm/tiny_lpm/stm32_lpm.c \
 $(FW)/Utilities/sequencer/stm32_seq.c \
 $(FW)/Drivers/BSP/P-NUCLEO-WB55.Nucleo/stm32wbxx_nucleo.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_adc.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_adc_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_cortex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_dma.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_flash.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_flash_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_gpio.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_pwr.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_pwr_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_rcc.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_rcc_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_rtc.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_rtc_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_spi.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_spi_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_uart.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_uart_ex.c \
 $(FW)/Middlewares/ST/STM32_WPAN/utilities/dbg_trace.c \
 $(FW)/Middlewares/ST/STM32_WPAN/utilities/otp.c \
 $(FW)/Middlewares/ST/STM32_WPAN/utilities/stm_list.c \
 $(FW)/Middlewares/ST/STM32_WPAN/utilities/stm_queue.c \
 $(FW)/Middlewares/ST/STM32_WPAN/ble/svc/Src/otas_stm.c \
 $(FW)/Middlewares/ST/STM32_WPAN/ble/svc/Src/svc_ctl.c \
 $(FW)/Middlewares/ST/STM32_WPAN/ble/core/auto/ble_gap_aci.c \
 $(FW)/Middlewares/ST/STM32_WPAN/ble/core/auto/ble_gatt_aci.c \
 $(FW)/Middlewares/ST/STM32_WPAN/ble/core/auto/ble_hal_aci.c \
 $(FW)/Middlewares/ST/STM32_WPAN/ble/core/auto/ble_hci_le.c \
 $(FW)/Middlewares/ST/STM32_WPAN/ble/core/auto/ble_l2cap_aci.c \
 $(FW)/Middlewares/ST/STM32_WPAN/ble/core/template/osal.c \
 $(FW)/Middlewares/ST/STM32_WPAN/interface/patterns/ble_thread/shci/shci.c \
 $(FW)/Middlewares/ST/STM32_WPAN/interface/patterns/ble_thread/tl/hci_tl.c \
 $(FW)/Middlewares/ST/STM32_WPAN/interface/patterns/ble_thread/tl/hci_tl_if.c \
 $(FW)/Middlewares/ST/STM32_WPAN/interface/patterns/ble_thread/tl/shci_tl.c \
 $(FW)/Middlewares/ST/STM32_WPAN/interface/patterns/ble_thread/tl/shci_tl_if.c \
 $(FW)/Middlewares/ST/STM32_WPAN/interface/patterns/ble_thread/tl/tl_mbox.c

OBJS = $(addprefix build/,$(notdir $(SRCS:.c=.o))) build/startup_stm32wb55rgvx.o

vpath %.c $(sort $(dir $(SRCS)))

all: build/BLE_Ota_SmileWatch.hex build/BLE_Ota_SmileWatch.bin

build:
	mkdir build

build/%.o: %.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/startup_stm32wb55rgvx.o: startup_stm32wb55rgvx.s | build
	$(CC) $(ASFLAGS) -c $< -o $@

build/BLE_Ota_SmileWatch.elf: $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@
	$(SIZE) $@

build/BLE_Ota_SmileWatch.hex: build/BLE_Ota_SmileWatch.elf
	$(OBJCOPY) -O ihex $< $@

build/BLE_Ota_SmileWatch.bin: build/BLE_Ota_SmileWatch.elf
	$(OBJCOPY) -O binary $< $@
