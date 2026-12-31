TARGET = CastlevaniaAdv

CORE_C_SRCS = \
core_gba/bios.c \
core_gba/cheats.c \
core_gba/cpu.c \
core_gba/cpu_threaded.c \
core_gba/gba_memory.c \
core_gba/input.c \
core_gba/libretro.c \
core_gba/main.c \
core_gba/memory.c \
core_gba/sha1.c \
core_gba/sound.c \
core_gba/video.c \
core_gba/zip.c \
$(wildcard core_gba/libretro-common/*/*.c)

CORE_S_SRCS = core_gba/mips/mips_stub.S
CORE_OBJS   = $(CORE_C_SRCS:.c=.o) $(CORE_S_SRCS:.S=.o)

OBJS = src/main.o src/hal_video.o src/hal_audio.o src/hal_input.o src/rom_loader.o src/menu_bgm.o src/gba_runner.o src/rom_guard.o src/psp_sys_save.o src/trophies.o $(CORE_OBJS)

INCDIR = src core_gba core_gba/mips core_gba/libretro-common/include
CFLAGS = -O3 -march=allegrex -mtune=allegrex -mfp32 -mgp32 -DNDEBUG -G0 -Wall -fomit-frame-pointer -ffast-math -fsingle-precision-constant -fno-math-errno -fno-strict-aliasing -D_PSP_FW_VERSION=660 -D__LIBRETRO__ -DHAVE_DYNAREC -Dmips -DPSP -DHAVE_STDINT_H -DHAVE_INTTYPES_H -DNO_ZLIB -DNO_FILE_SYSTEM
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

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
