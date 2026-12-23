# AmigaFTP60 — original AmigaOS C++ FTP client and server

PROJECT := AmigaFTP60
VERSION := 1.0.0

CROSS_CXX ?= m68k-amigaos-g++
HOST_CXX ?= g++
BUILD_DIR ?= build

SOURCES := \
	src/common.cpp \
	src/net.cpp \
	src/files.cpp \
	src/transfer.cpp \
	src/client.cpp \
	src/server.cpp \
	src/main.cpp

HEADERS := \
	src/common.hpp \
	src/net.hpp \
	src/files.hpp \
	src/transfer.hpp \
	src/client.hpp \
	src/server.hpp

WARNINGS := -Wall -Wextra -Wpedantic
DEFINES := -DAMIGAFTP60_VERSION=\"$(VERSION)\"
AMIGA_FLAGS := -std=c++17 -Os -m68060 -fomit-frame-pointer $(WARNINGS) $(DEFINES)
HOST_FLAGS := -std=c++17 -O1 -g $(WARNINGS) $(DEFINES)
HOST_PROGRAM := $(BUILD_DIR)/amigaftp60-host
UNIT_TEST := $(BUILD_DIR)/test-protocol

.PHONY: all amiga host test clean help

all: amiga

amiga: $(PROJECT)

$(PROJECT): $(SOURCES) $(HEADERS)
	$(CROSS_CXX) $(AMIGA_FLAGS) $(SOURCES) -o $@ -noixemul

host: $(HOST_PROGRAM)

$(HOST_PROGRAM): $(SOURCES) $(HEADERS)
	mkdir -p $(BUILD_DIR)
	$(HOST_CXX) $(HOST_FLAGS) $(SOURCES) -o $@

$(UNIT_TEST): tests/test_protocol.cpp src/common.cpp src/common.hpp
	mkdir -p $(BUILD_DIR)
	$(HOST_CXX) $(HOST_FLAGS) tests/test_protocol.cpp src/common.cpp -o $@

test: $(HOST_PROGRAM) $(UNIT_TEST)
	$(UNIT_TEST)
	python3 tests/test_integration.py $(HOST_PROGRAM)

clean:
	rm -f $(PROJECT) $(HOST_PROGRAM) $(UNIT_TEST)

help:
	@printf '%s\n' \
	  'make amiga                 Build the 68060 AmigaOS executable' \
	  'make host                  Build a Linux/POSIX test executable' \
	  'make test                  Run unit and client/server integration tests' \
	  'make clean                 Remove generated executables' \
	  '' \
	  'Set CROSS_CXX if the compiler is not on PATH, for example:' \
	  'make amiga CROSS_CXX=/opt/amiga/bin/m68k-amigaos-g++'
