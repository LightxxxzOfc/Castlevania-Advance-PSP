TARGET = CastlevaniaAdv

OBJS = src/main.o src/hal_video.o src/hal_audio.o src/hal_input.o src/rom_loader.o src/menu_bgm.o src/gba_runner.o

INCDIR = src
CFLAGS = -O2 -G0 -Wall -D_PSP_FW_VERSION=660
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR = core_gba
LIBS = -lvba_next_libretro_psp -lpspgu -lpspgum -lpspaudio -lpspctrl -lpsprtc -lpsppower -lpspdebug -lstdc++ -lm
LDFLAGS =

BUILD_PRX = 1
PSP_FW_VERSION = 660

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Castlevania Advance Collection

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
