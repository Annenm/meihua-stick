# 梅花签 APP（Flash 0x1000 起，配合 ../iap 使用）
TARGET   := meihua_app

SPL      := ../sdk/StdPeriphDriver

C_SRCS   := $(wildcard src/*.c) $(wildcard ../core/*.c) \
            $(SPL)/CH59x_adc.c $(SPL)/CH59x_clk.c $(SPL)/CH59x_flash.c \
            $(SPL)/CH59x_gpio.c $(SPL)/CH59x_pwr.c $(SPL)/CH59x_sys.c \
            ../sdk/RVMSIS/core_riscv.c
S_SRCS   := Startup/startup_CH592.S
LDSCRIPT := Ld/Link.ld

INCS     := -Isrc -I$(SPL)/inc -I../sdk/RVMSIS
# 不定义 DCDC_ENABLE：板上 VSW 直接接 VDCID，内部 DC-DC 绝不能打开
DEFS     :=
LIBDIRS  := -L$(SPL)
LIBS     := -lISP592

include ../common.mk
