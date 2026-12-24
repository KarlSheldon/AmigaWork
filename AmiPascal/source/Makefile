CC = m68k-amigaos-gcc
CFLAGS = -std=c99 -Wall -Wextra -Werror -O2 -m68040 -m68881 -noixemul
TARGET = ../build/AmiPascal.exe
SOURCES = main.c project.c compiler.c

all: $(TARGET)

$(TARGET): $(SOURCES) compiler.h project.h
	$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET)

clean:
	$(RM) $(TARGET)
