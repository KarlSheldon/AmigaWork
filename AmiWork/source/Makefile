ROOT := ../..
CC := $(ROOT)/tools/amiga-gcc/app/bin/m68k-amigaos-gcc
NDK := $(ROOT)/tools/amiga-gcc/app/m68k-amigaos/ndk-include
LIB := $(ROOT)/tools/amiga-gcc/app/m68k-amigaos/lib
CFLAGS := -std=c99 -Wall -Wextra -Werror -O2 -m68040 -m68881 -noixemul -DUSE_FILE32API
CPPFLAGS := -I$(NDK) -Ivendor/zlib -Ivendor/minizip -I../../AmiRuntime/include
LDLIBS := -L$(LIB) -lamisslstubs
SOURCES := main.c ui.c editor.c checkout.c github.c archive.c build.c \
	../../AmiRuntime/src/http.c ../../AmiRuntime/src/http_parse.c \
	../../AmiRuntime/src/url.c ../../AmiRuntime/src/amiga_net.c \
	../../AmiRuntime/src/amiga_tls.c \
	vendor/minizip/unzip.c vendor/minizip/ioapi.c \
	vendor/zlib/adler32.c vendor/zlib/crc32.c vendor/zlib/inffast.c \
	vendor/zlib/inflate.c vendor/zlib/inftrees.c vendor/zlib/zutil.c

.PHONY: all clean test
all: AmiWork.exe

AmiWork.exe: $(SOURCES)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(SOURCES) $(LDLIBS) -o $@

test: AmiWork.exe
	python tests/test_build.py
	python tests/test_cli.py

clean:
	rm -f AmiWork.exe
