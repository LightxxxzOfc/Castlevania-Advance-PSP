TARGET = CastlevaniaAdv

CORE_C_SRCS   = $(wildcard core_gba/src/*.c) $(wildcard core_gba/libretro/*.c) $(wildcard core_gba/libretro-common/*/*.c)
CORE_CXX_SRCS = $(wildcard core_gba/src/*.cpp) $(wildcard core_gba/libretro/*.cpp)
CORE_OBJS     = $(CORE_C_SRCS:.c=.o) $(CORE_CXX_SRCS:.cpp=.o)

OBJS = src/main.o src/hal_video.o src/hal_audio.o src/hal_input.o src/rom_loader.o src/menu_bgm.o src/gba_runner.o src/rom_guard.o src/psp_sys_save.o src/trophies.o $(CORE_OBJS)

INCDIR = src core_gba core_gba/src core_gba/libretro core_gba/libretro-common/include
CFLAGS = -O3 -march=allegrex -mtune=allegrex -mfp32 -mgp32 -DSPEEDHAX -DBRANCHLESS_GBA_GFX -DNDEBUG -G0 -Wall -fomit-frame-pointer -ffast-math -fsingle-precision-constant -fno-math-errno -fno-strict-aliasing -D_PSP_FW_VERSION=660 -D__LIBRETRO__ -DHAVE_HLE_BIOS -DINLINE=inline -DFRONTEND_SUPPORTS_RGB565 -DC_CORE -DLOAD_FROM_MEMORY -DHAVE_STDINT_H -DHAVE_INTTYPES_H -DGBA_ROM_CAPACITY=0x1000000 -DUSE_FRAME_SKIP=1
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
