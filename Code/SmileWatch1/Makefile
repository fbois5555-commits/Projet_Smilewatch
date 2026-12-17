FW = C:/Users/fbois/STM32Cube/Repository/STM32Cube_FW_WB_V1.23.0

CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE = arm-none-eabi-size

MCU = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
DEFS = -DSTM32WB5Mxx -DUSE_HAL_DRIVER -DCORE_CM4 -DDEBUG

INCS = \
 -ICore/Inc \
 -ISTM32_WPAN/App \
 -I$(FW)/Drivers/CMSIS/Include \
 -I$(FW)/Drivers/CMSIS/Device/ST/STM32WBxx/Include \
 -I$(FW)/Drivers/STM32WBxx_HAL_Driver/Inc \
 -I$(FW)/Drivers/STM32WBxx_HAL_Driver/Inc/Legacy \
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

CFLAGS = $(MCU) $(DEFS) $(INCS) -O0 -g3 -ffunction-sections -fdata-sections -Wall -std=gnu11
ASFLAGS = $(MCU) -x assembler-with-cpp
LDFLAGS = $(MCU) -TSTM32WB5MMGHX_FLASH.ld --specs=nosys.specs --specs=nano.specs -Wl,--gc-sections -Wl,-Map=Debug/SmileWatch1.map

SRCS = \
 Core/Src/app_entry.c \
 Core/Src/ble_smilewatch.c \
 Core/Src/flash_storage.c \
 Core/Src/hw_timerserver.c \
 Core/Src/main.c \
 Core/Src/miyota_driver.c \
 Core/Src/oled_ch1115.c \
 Core/Src/sensors_driver.c \
 Core/Src/smilewatch_ui.c \
 Core/Src/smilewatch_ux.c \
 Core/Src/stm32_lpm_if.c \
 Core/Src/stm32wbxx_hal_msp.c \
 Core/Src/stm32wbxx_it.c \
 Core/Src/syscalls.c \
 Core/Src/sysmem.c \
 Core/Src/system_stm32wbxx.c \
 STM32_WPAN/App/app_ble.c \
 STM32_WPAN/Target/hw_ipcc.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_adc.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_adc_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_cortex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_dma.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_exti.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_flash.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_flash_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_gpio.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_hsem.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_i2c.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_i2c_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_ipcc.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_pwr.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_pwr_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_rcc.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_rcc_ex.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_rtc.c \
 $(FW)/Drivers/STM32WBxx_HAL_Driver/Src/stm32wbxx_hal_rtc_ex.c \
 $(FW)/Utilities/lpm/tiny_lpm/stm32_lpm.c \
 $(FW)/Utilities/sequencer/stm32_seq.c \
 $(FW)/Middlewares/ST/STM32_WPAN/utilities/dbg_trace.c \
 $(FW)/Middlewares/ST/STM32_WPAN/utilities/otp.c \
 $(FW)/Middlewares/ST/STM32_WPAN/utilities/stm_list.c \
 $(FW)/Middlewares/ST/STM32_WPAN/utilities/stm_queue.c \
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

OBJS = $(addprefix Debug/obj/,$(notdir $(SRCS:.c=.o))) Debug/obj/startup_stm32wb5mmghx.o

vpath %.c $(sort $(dir $(SRCS)))

all: Debug/SmileWatch1.elf Debug/SmileWatch1.bin

Debug/obj:
	mkdir -p Debug/obj

Debug/obj/%.o: %.c | Debug/obj
	$(CC) $(CFLAGS) -c $< -o $@

Debug/obj/startup_stm32wb5mmghx.o: Core/Startup/startup_stm32wb5mmghx.s | Debug/obj
	$(CC) $(ASFLAGS) -c $< -o $@

Debug/SmileWatch1.elf: $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@
	$(SIZE) $@

Debug/SmileWatch1.bin: Debug/SmileWatch1.elf
	$(OBJCOPY) -O binary $< $@
