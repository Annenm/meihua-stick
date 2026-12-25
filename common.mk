# 公共编译设置（与 WCH EVT / MounRiver 工程一致）
# 工具链：MounRiver Studio 自带的 RISC-V Embedded GCC (8.2, riscv-none-embed-)

MRS      ?= C:/MounRiver/MounRiver_Studio
TOOLBIN  ?= $(MRS)/toolchain/RISC-V Embedded GCC/bin
PREFIX   := $(TOOLBIN)/riscv-none-embed-

# make 默认用 cmd.exe，cmd 的 mkdir 不认 -p；改用 MRS 自带的 sh
SHELL    := $(MRS)/toolchain/Build Tools/bin/sh.exe

CC       := "$(PREFIX)gcc"
OBJCOPY  := "$(PREFIX)objcopy"
SIZE     := "$(PREFIX)size"

SDK      := ../sdk

ARCH     := -march=rv32imac -mabi=ilp32 -msmall-data-limit=8 -mno-save-restore
CFLAGS   += $(ARCH) -Os -g -std=gnu99 -fmessage-length=0 -fsigned-char \
            -ffunction-sections -fdata-sections -fno-common \
            -Wall -Wno-unused-parameter -Wno-comment -MMD -MP
ASFLAGS  += $(ARCH) -g -x assembler-with-cpp
LDFLAGS  += $(ARCH) -nostartfiles -Xlinker --gc-sections -Xlinker --print-memory-usage \
            -Wl,-Map,$(BUILD)/$(TARGET).map --specs=nano.specs --specs=nosys.specs

BUILD    := build

OBJS := $(addprefix $(BUILD)/,$(notdir $(C_SRCS:.c=.o)) $(notdir $(S_SRCS:.S=.o)))
vpath %.c $(sort $(dir $(C_SRCS)))
vpath %.S $(sort $(dir $(S_SRCS)))

all: $(BUILD)/$(TARGET).hex $(BUILD)/$(TARGET).bin

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/%.o: %.c | $(BUILD)
	@echo CC $<
	@$(CC) $(CFLAGS) $(INCS) $(DEFS) -c $< -o $@

$(BUILD)/%.o: %.S | $(BUILD)
	@echo AS $<
	@$(CC) $(ASFLAGS) $(INCS) $(DEFS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) $(LDSCRIPT)
	@echo LD $@
	@$(CC) $(LDFLAGS) -T $(LDSCRIPT) $(OBJS) $(LIBDIRS) $(LIBS) -o $@
	@$(SIZE) $@

$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	@$(OBJCOPY) -O ihex $< $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	@$(OBJCOPY) -O binary $< $@

-include $(OBJS:.o=.d)

clean:
	@rm -rf $(BUILD)

.PHONY: all clean
