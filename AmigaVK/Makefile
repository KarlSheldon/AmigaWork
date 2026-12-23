# AmigaVK 0.1: native AmigaOS 3.1 / 68060 + hardware FPU, plus host tests.
CROSS ?= m68k-amigaos-gcc
AR ?= m68k-amigaos-ar
RANLIB ?= m68k-amigaos-ranlib
HOSTCC ?= cc

CPPFLAGS := -Iinclude -Ithird_party/Vulkan-Headers/include -Isrc
COMMON_WARN := -Wall -Wextra -Wpedantic -fno-strict-aliasing
AMIGA_FLAGS := -m68060 -m68881 -O2 -std=c99 $(COMMON_WARN)
HOST_FLAGS := -O2 -std=c99 $(COMMON_WARN)

CORE := src/core.c src/raster.c
AMIGA_OBJECTS := build/amiga/core.o build/amiga/raster.o build/amiga/amiga_backend.o
HOST_OBJECTS := build/host/core.o build/host/raster.o build/host/headless_backend.o

.PHONY: all amiga host-test host-demo clean
all: amiga
amiga: AmigaVKDemo libAmigaVK.a

build/amiga/%.o: src/%.c src/internal.h include/amigavk.h
	@mkdir -p $(@D)
	$(CROSS) $(CPPFLAGS) $(AMIGA_FLAGS) -c $< -o $@

libAmigaVK.a: $(AMIGA_OBJECTS)
	$(AR) rcs $@ $^
	$(RANLIB) $@

AmigaVKDemo: demo/main.c libAmigaVK.a
	$(CROSS) $(CPPFLAGS) $(AMIGA_FLAGS) -noixemul $< libAmigaVK.a -lm -o $@

build/host/%.o: src/%.c src/internal.h include/amigavk.h
	@mkdir -p $(@D)
	$(HOSTCC) $(CPPFLAGS) $(HOST_FLAGS) -c $< -o $@

build/host/test_core: tests/test_core.c $(HOST_OBJECTS)
	$(HOSTCC) $(CPPFLAGS) $(HOST_FLAGS) $^ -lm -o $@

build/host/AmigaVKDemo: demo/main.c $(HOST_OBJECTS)
	$(HOSTCC) $(CPPFLAGS) $(HOST_FLAGS) $^ -lm -o $@

host-test: build/host/test_core
	./build/host/test_core

host-demo: build/host/AmigaVKDemo

clean:
	rm -rf build AmigaVKDemo libAmigaVK.a
