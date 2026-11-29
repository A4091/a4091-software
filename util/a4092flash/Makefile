.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
include ../../mk/build-config.mk

PROJECT=a4092flash
CC=m68k-amigaos-gcc
STRIP=m68k-amigaos-strip
VASM=vasmm68k_mot
# The ROM's ZX0 depacker, shared with the driver
DEPACKER_DIR=../../3rdparty/salvador/asm/68000
HOSTCC=gcc
# Compiler flags (do not place libraries here)
CFLAGS=-mcrt=clib2 -mcpu=68030 -Wall -Wno-pointer-sign -s -Os -fomit-frame-pointer
NDK_INCLUDE ?= /opt/amiga/m68k-amigaos/ndk-include
CFLAGS+=-I$(NDK_INCLUDE)
# Libraries must come last on the link line
LDLIBS=-lamiga -lgcc
QUIET?=@
.PHONY:	clean all

GIT_HASH := $(shell git rev-parse --short HEAD 2>/dev/null || echo unknown)
GIT_REF_NAME := $(shell git branch --show-current 2>/dev/null)
GIT_EXACT_TAG := $(shell git describe --tags --exact-match 2>/dev/null)

ifeq ($(strip $(GIT_REF_NAME)),)
ifneq ($(filter release_% v%,$(GIT_EXACT_TAG)),)
GIT_REF_NAME := release
endif
endif

ifneq ($(strip $(GIT_REF_NAME)),)
GIT_REF := "$(GIT_REF_NAME)-$(GIT_HASH)"
else
GIT_REF := "$(GIT_HASH)"
endif
BUILD_DATE := $(shell date '+%-d.%-m.%Y')
DEVICE_VERSION  ?= 1
DEVICE_REVISION ?= 0

ifneq ($(DEVICE_VERSION), )
CFLAGS+=-DDEVICE_VERSION=$(DEVICE_VERSION) -DDEVICE_REVISION=$(DEVICE_REVISION)
CFLAGS+=-DGIT_REF=$(GIT_REF) -DBUILD_DATE=$(BUILD_DATE)
endif

# Flash type configuration - enable both by default, for the
# a4092flash utility the space consumed is not critical but
# in the driver we don't want to carry a parralel flash driver
# if the verilog has parallel flash disabled.
#
# Override with: make FLASH_PARALLEL=0 or make FLASH_SPI=0
FLASH_PARALLEL ?= 1
FLASH_SPI ?= 1

ifeq ($(FLASH_PARALLEL), 1)
CFLAGS += -DFLASH_PARALLEL=1
endif

ifeq ($(FLASH_SPI), 1)
CFLAGS += -DFLASH_SPI=1
endif

all:	$(PROJECT) mfgtool

SRCS = flash.c \
       gui.c \
       hardware.c \
       spi.c \
       config.c \
       main.c \
       nvram_flash.c \
       zx0.c

.build-config: CONFIG_TEXT := $(CC) $(CFLAGS) $(LDLIBS) $(STRIP) $(VASM)
.build-config: FORCE
	$(write-config)

$(PROJECT) mfgtool: Makefile .build-config ../../a4091.h ../../ndkcompat.h

unzx0.o: unzx0.S $(DEPACKER_DIR)/unzx0_68000.S Makefile
	@echo Building $@
	$(QUIET)$(VASM) -quiet -m68000 -Fhunk -I$(DEPACKER_DIR) -o $@ $<

a4092flash: $(SRCS) unzx0.o *.h
	@echo Building $@
	$(QUIET)$(CC) $(CFLAGS) -o $@ $(SRCS) unzx0.o $(LDLIBS)
	$(QUIET)$(STRIP) -s $@

mfgtool: mfgtool.c mfg_flash.h oem_flash.h spi.c spi.h flash.h nibble_word.h
	@echo Building $@
	$(QUIET)$(CC) $(CFLAGS) -o $@ mfgtool.c spi.c $(LDLIBS)

test:
	@echo Building NVRAM tests
	$(HOSTCC) -o nvram_test nvram_test.c
	@echo Running NVRAM tests
	./nvram_test

clean:
	-rm -rf $(PROJECT) nvram_test mfgtool unzx0.o .build-config
