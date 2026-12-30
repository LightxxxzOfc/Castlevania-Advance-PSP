TARGET = CastlevaniaAdv

CORE_SRCS = $(wildcard core_gba/src/*.cpp) $(wildcard core_gba/libretro/*.cpp)
CORE_OBJS = $(CORE_SRCS:.cpp=.o)

OBJS = src/main.o src/hal_video.o src/hal_audio.o src/hal_input.o src/rom_loader.o src/menu_bgm.o src/steam_features.o src/gba_runner.o $(CORE_OBJS)

INCDIR = src core_gba/src core_gba/libretro
CFLAGS = -O2 -G0 -Wall -D_PSP_FW_VERSION=660 -D__LIBRETRO__ -DFRONTEND_SUPPORTS_RGB565 -DC_CORE -DNO_DEBUG
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR =
LIBS = -lpspgu -lpspgum -lpspaudio -lpspctrl -lpsprtc -lpsppower -lpspdebug -lstdc++ -lm
LDFLAGS =

BUILD_PRX = 1
PSP_FW_VERSION = 660

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Castlevania Advance Collection

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
