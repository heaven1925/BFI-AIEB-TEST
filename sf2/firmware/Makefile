# BFI-AIEB SmartFusion2 (M2S090, Cortex-M3) test yazilimi - derleme kurallari
#
# Dogrudan cagirmak yerine scripts\build.ps1 kullanin (arac yollarini o ayarlar):
#   scripts\build.ps1                    -> APP=blink, MEM=esram
#   scripts\build.ps1 -App blink -Mem envm
#
# APP : apps/ altindaki uygulama klasoru
# MEM : esram -> kod eSRAM'de calisir (debugger yukler, guc kesilince gider; gelistirme icin)
#       envm  -> kod eNVM'ye yazilir (kalici; karttaki mevcut eNVM icerigini siler)

APP ?= blink
MEM ?= esram
OPT ?= -O0

SC_INSTALL_DIR ?= C:/Microchip/SoftConsole-v2021.1
PREFIX         ?= arm-none-eabi-

OUT := ../build/$(APP)-$(MEM)
ELF := $(OUT)/$(APP).elf

ifeq ($(wildcard apps/$(APP)),)
$(error apps/$(APP) klasoru yok)
endif

LD_esram := platform/CMSIS/startup_gcc/debug-in-microsemi-smartfusion2-esram.ld
LD_envm  := platform/CMSIS/startup_gcc/debug-in-microsemi-smartfusion2-envm.ld
LDSCRIPT := $(LD_$(MEM))
ifeq ($(LDSCRIPT),)
$(error MEM=$(MEM) gecersiz: esram ya da envm olmali)
endif

# --- Katmanlar (alttan uste; her katman yalnizca altindakileri kullanir) --------
# platform/     : Libero "Export Firmware" ciktisi (CMSIS, hal, MSS/Core suruculeri, sys_config)
# lib/          : platformdan bagimsiz kutuphaneler (io arayuzleri, hi3593, console, testkit)
# port/$(PORT)/ : lib/io arayuzlerinin bu MCU'daki karsiliklari (MSS SPI/GPIO/UART, CoreUARTapb)
# board/$(BOARD)/: kart + FPGA tasarimi: hangi cihaz hangi pinde (tek "baglanti" noktasi)
# apps/APP/     : uygulama. Ek klasor gerekiyorsa apps/APP/app.mk icinde APP_DIRS'e eklenir
#                 (ornek: aieb_test -> tests, tests/sf2)
PORT  ?= sf2
BOARD ?= aieb_sf2
APP_DIRS :=
-include apps/$(APP)/app.mk

C_SRCS := $(wildcard platform/CMSIS/*.c) \
          $(wildcard platform/CMSIS/startup_gcc/*.c) \
          $(wildcard platform/hal/CortexM3/*.c) \
          $(wildcard platform/drivers/*/*.c) \
          $(wildcard platform/drivers_config/sys_config/*.c) \
          $(wildcard lib/*/*.c) \
          $(wildcard port/$(PORT)/*.c) \
          $(wildcard board/$(BOARD)/*.c) \
          $(foreach d,$(APP_DIRS),$(wildcard $(d)/*.c)) \
          $(wildcard apps/$(APP)/*.c)
S_SRCS := $(wildcard platform/CMSIS/startup_gcc/*.S) \
          $(wildcard platform/hal/CortexM3/GNU/*.S)

OBJS := $(C_SRCS:%.c=$(OUT)/obj/%.o) $(S_SRCS:%.S=$(OUT)/obj/%.o)
DEPS := $(OBJS:.o=.d)

INCLUDES := -Iplatform -Iplatform/CMSIS -Iplatform/hal -Iplatform/hal/CortexM3 \
            -Iplatform/hal/CortexM3/GNU -Iplatform/drivers_config/sys_config \
            -Ilib -Iport -Iboard/$(BOARD) -Itests -Iapps/$(APP) \
            -I$(SC_INSTALL_DIR)/CMSIS/V4.5/Include

# --- Bayraklar (SoftConsole'un urettigi makefile ile ayni) ------------------
ARCH    := -mcpu=cortex-m3 -mthumb
COMMON  := $(ARCH) $(OPT) -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -g3
CFLAGS  := $(COMMON) -std=gnu11 -Wall $(INCLUDES) $(DEFINES)
ASFLAGS := $(COMMON) -x assembler-with-cpp $(INCLUDES)
LDFLAGS := $(COMMON) -T $(LDSCRIPT) -Xlinker --gc-sections -Wl,-Map,$(OUT)/$(APP).map --specs=nano.specs

.PHONY: all clean
all: $(ELF) $(OUT)/$(APP).hex $(OUT)/$(APP).lst
	@$(PREFIX)size --format=berkeley $(ELF)

$(ELF): $(OBJS) $(LDSCRIPT)
	@echo "LD   $@"
	@$(PREFIX)gcc $(LDFLAGS) -o $@ $(OBJS)

$(OUT)/$(APP).hex: $(ELF)
	@$(PREFIX)objcopy -O ihex $< $@

$(OUT)/$(APP).lst: $(ELF)
	@$(PREFIX)objdump --source --all-headers --demangle --line-numbers --wide $< > $@

$(OUT)/obj/%.o: %.c
	@mkdir -p $(dir $@)
	@echo "CC   $<"
	@$(PREFIX)gcc $(CFLAGS) -MMD -MP -c -o $@ $<

$(OUT)/obj/%.o: %.S
	@mkdir -p $(dir $@)
	@echo "AS   $<"
	@$(PREFIX)gcc $(ASFLAGS) -MMD -MP -c -o $@ $<

clean:
	rm -rf $(OUT)

-include $(DEPS)
