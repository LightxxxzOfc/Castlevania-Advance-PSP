TARGET = CastlevaniaAdv

CORE_ALL_C := $(wildcard core_gba/*.c) $(wildcard core_gba/libretro/*.c) $(wildcard core_gba/mips/*.c) $(shell find core_gba -path '*libretro-common*/*.c' 2>/dev/null)
CORE_C_SRCS := $(filter-out core_gba/warm.c core_gba/memmap.c, $(CORE_ALL_C))
CORE_S_SRCS := core_gba/mips/mips_stub.S core_gba/bios_data.S
CORE_OBJS   := $(CORE_C_SRCS:.c=.o) $(CORE_S_SRCS:.S=.o)

OBJS = src/main.o src/hal_video.o src/hal_audio.o src/hal_input.o src/rom_loader.o src/menu_bgm.o src/gba_runner.o src/rom_guard.o src/psp_sys_save.o src/trophies.o src/gpsp_psp_stubs.o $(CORE_OBJS)

INCDIR = src core_gba core_gba/libretro core_gba/mips core_gba/libretro-common/include $(shell find core_gba -type d -name include 2>/dev/null)
CFLAGS = -O3 -march=allegrex -mtune=allegrex -mfp32 -mgp32 -DNDEBUG -G0 -w -fomit-frame-pointer -ffast-math -fsingle-precision-constant -fno-math-errno -fno-strict-aliasing -D_PSP_FW_VERSION=660 -D__LIBRETRO__ -DHAVE_DYNAREC -DMIPS_32R2 -DPSP -DMMAP_JIT_CACHE=0 -DINLINE=inline -std=gnu99 -Wno-implicit-function-declaration -Wno-int-conversion -DHAVE_STDINT_H -DHAVE_INTTYPES_H -DNO_ZLIB
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS) -Wa,-Icore_gba

LIBDIR =
LIBS = -lpspgu -lpsputility -lpspgum -lpspaudio -lpspctrl -lpsprtc -lpsppower -lpspdebug -lstdc++ -lm
LDFLAGS = -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free

BUILD_PRX = 1
PSP_FW_VERSION = 660
PSP_LARGE_MEMORY = 1

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Castlevania Advance Collection

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
