CROSS ?= m68k-amigaos-
CC := $(CROSS)gcc
OBJDUMP := $(CROSS)objdump
NDK_INCLUDE ?=
VOLAMOS ?= volamos

CPPFLAGS := -I. -I../AmiRuntime/include
ifneq ($(strip $(NDK_INCLUDE)),)
CPPFLAGS += -I$(NDK_INCLUDE)
endif
CFLAGS := -std=c99 -Wall -Wextra -Werror -O2 -m68040 -m68881 -noixemul
SOURCES := main.c telnet.c ../AmiRuntime/src/amiga_net.c ../AmiRuntime/src/amiga_tls.c
LDLIBS := -lamisslstubs

.PHONY: all test clean

all: AmiTelnet.exe

AmiTelnet.exe: $(SOURCES) telnet.h
	$(CC) $(CFLAGS) $(CPPFLAGS) $(SOURCES) $(LDLIBS) -o $@

build/test_telnet.exe: tests/test_telnet.c telnet.c telnet.h
	mkdir -p build
	$(CC) -std=c99 -Wall -Wextra -Werror -m68040 -m68881 -noixemul $(CPPFLAGS) tests/test_telnet.c telnet.c -o $@

build/run_redirected.exe: tests/run_redirected.c
	mkdir -p build
	$(CC) $(CFLAGS) $(CPPFLAGS) tests/run_redirected.c -o $@

test: AmiTelnet.exe build/test_telnet.exe build/run_redirected.exe
	$(VOLAMOS) --cpu 68040 --sanitize build/test_telnet.exe
	python tests/test_cli.py $(VOLAMOS) AmiTelnet.exe
	python tests/test_network.py $(VOLAMOS) AmiTelnet.exe build/run_redirected.exe
	$(OBJDUMP) -f AmiTelnet.exe

clean:
	rm -rf AmiTelnet.exe build
