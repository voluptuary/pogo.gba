# PCEAdvance DSSMM/PogoShell plugin build (host devkitARM, no Docker).
# Original emulator sources in src/ (converted SDT -> GAS, see
# tools/sdt2gas.py and ADAPTATION.md); plugin glue in this folder.
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. source work/offline/devkitpro/devkitarm.sh")
endif

CROSS	:= $(DEVKITARM)/bin/arm-none-eabi-
CC		:= $(CROSS)gcc
AS		:= $(CROSS)as
OBJCOPY	:= $(CROSS)objcopy
GBAFIX	:= gbafix

OUT	:= pceadvance
GBASD_DIR := ../gbavid/gbaSD
CFLAGS	:= -mcpu=arm7tdmi -mthumb -mthumb-interwork -O2 -std=gnu99 -Wall -fno-builtin -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections \
			-Wno-implicit-function-declaration -Wno-implicit-int -Wno-unused-parameter \
			-Isrc -I$(GBASD_DIR)/include
BUILD_NUMBER := $(shell git -C .. rev-list --count HEAD 2>/dev/null)
ifeq ($(strip $(BUILD_NUMBER)),)
BUILD_NUMBER := 0
endif
CFLAGS	+= -DPCEADVANCE_BUILD_NUMBER=$(BUILD_NUMBER)

BUILD	:= build
C_SRC	:= main.c ui.c sram.c
ASM_SRC	:= arcadecard.s cart.s cdrom.s h6280.s io.s memory.s sound.s vdc.s
GBASD_SRC	:= $(wildcard $(GBASD_DIR)/src/*.c)
SC_ASM		:= $(GBASD_DIR)/src/supercard_io.s $(GBASD_DIR)/src/supercard_write.s

OBJS	:= $(BUILD)/plugin-startup.o $(BUILD)/plugin_exit.o $(BUILD)/plugin_stubs.o \
			$(patsubst %.c,$(BUILD)/%.o,$(C_SRC)) \
			$(patsubst %.s,$(BUILD)/%.o,$(ASM_SRC)) \
			$(patsubst $(GBASD_DIR)/src/%.c,$(BUILD)/gbasd-%.o,$(GBASD_SRC)) \
			$(patsubst $(GBASD_DIR)/src/%.s,$(BUILD)/gbasd-%.o,$(SC_ASM))

.PHONY: all clean
all: $(OUT).gba

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.c src/gba.h src/client.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: src/%.s $(wildcard src/*.h) | $(BUILD)
	cd src && $(AS) -mcpu=arm7tdmi -o ../$@ $(notdir $<)

$(BUILD)/plugin-startup.o: plugin-startup.S | $(BUILD)
	cd src && $(AS) -mcpu=arm7tdmi -o ../$@ ../plugin-startup.S

$(BUILD)/plugin_exit.o: plugin_exit.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/plugin_stubs.o: plugin_stubs.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/gbasd-%.o: $(GBASD_DIR)/src/%.c $(wildcard $(GBASD_DIR)/include/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -I$(GBASD_DIR)/fatfs -c $< -o $@

# gbaSD placement for PCEAdvance's tight IWRAM budget (h6280 core +
# opz table + 8 KiB PCE RAM; see ADAPTATION.md):
# - EZ-Flash driver: outer functions (ezfo_read/write/detect) in ROM,
#   per-command + probe code in EWRAM (must be RAM while the kernel
#   page is mapped, per ezfo_driver.c). SuperCard SD stays in IWRAM:
#   SC SD mode remaps the ROM window.
# - SuperCard sector writer in EWRAM (gbaSD's GBASD_SC_WRITE_IN_EWRAM).
$(BUILD)/gbasd-ezfo_driver.o: $(GBASD_DIR)/src/ezfo_driver.c $(wildcard $(GBASD_DIR)/include/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -I$(GBASD_DIR)/fatfs \
		-DEZFO_SECTION='".ewram.ezfo"' -DEZFO_PROBE_SECTION='".ewram.ezfo"' \
		-DEZFO_OUTER_SECTION='".text.ezfo"' -c $< -o $@

# SuperCard SD reader: EWRAM instead of IWRAM (SD mode remaps the ROM
# window, not EWRAM; saves 0x24C of IWRAM for the h6280 core).
$(BUILD)/gbasd-supercard_io.o: $(GBASD_DIR)/src/supercard_io.s | $(BUILD)
	$(CC) -mcpu=arm7tdmi -mthumb -mthumb-interwork \
		-I$(GBASD_DIR)/include -I$(GBASD_DIR)/fatfs -x assembler-with-cpp -c $< -o $@
	$(OBJCOPY) --rename-section .iwram.text=.ewram.text $@

$(BUILD)/gbasd-supercard_write.o: $(GBASD_DIR)/src/supercard_write.s | $(BUILD)
	$(CC) -mcpu=arm7tdmi -mthumb -mthumb-interwork -DGBASD_SC_WRITE_IN_EWRAM \
		-I$(GBASD_DIR)/include -I$(GBASD_DIR)/fatfs -x assembler-with-cpp -c $< -o $@

$(BUILD)/gbasd-%.o: $(GBASD_DIR)/src/%.s | $(BUILD)
	$(CC) -mcpu=arm7tdmi -mthumb -mthumb-interwork -I$(GBASD_DIR)/include -I$(GBASD_DIR)/fatfs -x assembler-with-cpp -c $< -o $@

# Link with ld directly: the gcc driver specs inject gba_cart.ld and
# ld would merge it with gba_pce.ld. --sysroot is required too: without
# it ld also picks up a default script and ABSOLUTE(.) symbols in
# gba_pce.ld evaluate to section bases.
LIBGCC_DIR	:= $(dir $(shell $(CC) -print-libgcc-file-name))

$(OUT).elf: $(OBJS)
	$(CROSS)ld --sysroot=$(DEVKITARM)/arm-none-eabi -T gba_pce.ld --gc-sections -Map=$(OUT).map $(OBJS) -L$(LIBGCC_DIR) -L$(DEVKITARM)/arm-none-eabi/lib -lgcc -lc -o $@
	@python3 -c "import subprocess,sys; out=subprocess.check_output(['$(CROSS)nm','$@']).decode(); a=[l.split()[0] for l in out.splitlines() if l.rstrip().endswith(' __iwram_end__')][0]; sys.exit(1 if int(a,16)>0x3005C00 else 0)" || { echo "error: __iwram_end__ exceeds PCE_RAM 0x3005C00 (IWRAM budget)"; exit 1; }

$(OUT).gba: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(GBAFIX) $@

clean:
	rm -rf $(BUILD) $(OUT).elf $(OUT).gba $(OUT).map
