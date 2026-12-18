TARGET = MM2

OBJS = main.o

CFLAGS = -O2 -G0 -Wall

LIBS = -lpspgum -lpspgu -lm

EXTRA_TARGETS = EBOOT.PBP

PSP_EBOOT_TITLE = MM2 Offline 0.4

PSPSDK := $(shell psp-config --pspsdk-path)

include $(PSPSDK)/lib/build.mak
