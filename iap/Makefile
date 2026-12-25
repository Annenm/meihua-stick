# USB IAP 引导程序（Flash 0x0000–0x0FFF）
TARGET   := meihua_iap

C_SRCS   := src/Main.c src/iap.c
S_SRCS   := Startup/startup_CH592.S
LDSCRIPT := Ld/Link.ld

INCS     := -Isrc -I../sdk/StdPeriphDriver/inc -I../sdk/RVMSIS
LIBDIRS  := -L../sdk/StdPeriphDriver
LIBS     := -lISP592

include ../common.mk
