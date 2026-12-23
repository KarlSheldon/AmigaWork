# AmigaWebIRC - AmigaOS 3.1 / 68040+ / hardware FPU
CC ?= m68k-amigaos-gcc
PREFIX ?= /opt/amiga
AMISSL ?= $(PREFIX)/AmiSSL/Developer
TARGET ?= AmigaWebIRC
SOURCE ?= AmigaWebIRC.c
CPPFLAGS += -I$(AMISSL)/include
CFLAGS += -m68040 -m68881 -O2 -Wall -Wextra -fno-strict-aliasing
LDFLAGS += -m68040 -m68881 -L$(AMISSL)/lib/AmigaOS3
LDLIBS += -lamisslstubs
.PHONY: all clean
all: $(TARGET)
$(TARGET): $(SOURCE)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS) -noixemul
clean:
	rm -f $(TARGET)
