TARGET = CastlevaniaAdv

CORE_LIB := $(firstword $(wildcard core_gba/*.a))

OBJS = src/main.o src/hal_video.o src/hal_audio.o src/hal_input.o src/rom_loader.o src/menu_bgm.o src/gba_runner.o src/rom_guard.o src/psp_sys_save.o src/trophies.o src/gpsp_psp_stubs.o

INCDIR = src core_gba core_gba/libretro core_gba/mips $(shell find core_gba -type d -name include 2>/dev/null)
CFLAGS = -O2 -march=allegrex -mtune=allegrex -mfp32 -mgp32 -DNDEBUG -G0 -w -fsingle-precision-constant -fno-math-errno -fno-strict-aliasing -D_PSP_FW_VERSION=660 -D__LIBRETRO__ -DPSP -DINLINE=inline -std=gnu99 -Wno-implicit-function-declaration -Wno-int-conversion -DHAVE_STDINT_H -DHAVE_INTTYPES_H
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS) -Wa,-Icore_gba

LIBDIR =
LIBS = $(CORE_LIB) -lpspgu -lpsputility -lpspgum -lpspaudio -lpspctrl -lpsprtc -lpsppower -lpspdebug -lstdc++ -lz -lm
LDFLAGS = -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free

BUILD_PRX = 1
PSP_FW_VERSION = 660
PSP_LARGE_MEMORY = 1

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Castlevania Advance Collection
PSP_EBOOT_ICON = assets/ICON0.PNG
PSP_EBOOT_PIC1 = assets/PIC1.PNG

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
