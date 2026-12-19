TARGET = Kublox
OBJS = main.o

CFLAGS = -O2 -G0 -Wall -std=gnu11
LIBS = -lpspgum -lpspgu -lm

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Kublox

PSPSDK := $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
