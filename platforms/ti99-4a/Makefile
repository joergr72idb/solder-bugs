# bugs - TI-99/4A with the 32K card (GCC for the TMS9900, libti99ALL), made with `make new` of
# development-kit-ti99-4a-and-tipi.
#
#   make           the program files (bugs in capitals, at most 9 characters, and a number: ...1, ...2 when it
#                  is bigger than 8 KB): the C files in ../../core/ together with platform.c
#   make run       the kit's MAME with the program
#   make shot      a run without a window in the kit: build/shot.png + build/shot.txt
#                  (SHOT_MS=3000 after the program's start, KEYS='wait 2000ms; type AB; key ENTER')
#   make disk      the program files on a disk image, .dsk (the kit's make disk)
#   make program   prints the program's path (for tools): the first file
#   make clean
#
# A real TI: copy all the program files to the TIPI, then in TI BASIC: CALL TIPI("TIPI.<the first file>")
# The kit is looked for in ../../devkits/ and next to the project folder; or make DEV=/path/to/kit.

KIT     := development-kit-ti99-4a-and-tipi
NAME    := bugs
TOP     := $(abspath ../..)
DEV     ?= $(firstword $(wildcard $(TOP)/devkits/$(KIT) $(abspath $(TOP)/../$(KIT))))
ifeq ($(DEV),)
$(error the TI-99/4A kit $(KIT) is neither in $(TOP)/devkits/ nor next to $(TOP): make DEV=/path/to/kit)
endif
SHOT_MS ?= 3000
KEYS    ?=

# a file on a TI disk has at most 10 characters, and the last one counts up
FILES   := $(shell printf %s '$(NAME)' | tr a-z A-Z | cut -c1-9)
PROG    := $(FILES)1
CORE    := $(wildcard ../../core/*.c)
HDRS    := $(wildcard ../../core/*.h) platform.h build/scores_host.h
CFLAGS  := -I. -Ibuild -I../../core
include $(TOP)/scores.mk
ifneq ($(SCORES),)
# one connection (FN_UNITS=1 saves 800 bytes)
FNTI    ?= $(firstword $(wildcard $(TOP)/devkits/fujinet-network-ti99-4a $(abspath $(TOP)/../fujinet-network-ti99-4a) $(DEV)/opt/fujinet-network-ti99-4a))
ifeq ($(FNTI),)
$(error the online scores need fujinet-network-ti99-4a: run tools/setup-linux.sh (macOS: tools/setup-macos.sh) in $(DEV))
endif
CFLAGS  += -DFN_UNITS=1 -I$(FNTI)/include
NET     := $(FNTI)/src/fujinet-network.c
endif

.PHONY: all run shot netdisk disk program clean
.DELETE_ON_ERROR:
all: $(PROG)

$(PROG): $(CORE) platform.c $(NET) $(HDRS) $(DEV)/tools/ticc.sh
	rm -f $(FILES)[1-9] build/$(FILES)[1-9]
	$(DEV)/tools/ticc.sh build/$(PROG) '$(NAME)' $(CORE) platform.c $(NET) $(CFLAGS)
	cp build/$(FILES)[1-9] .

# the network goes through the kit's TIPI, which gets the library's plugin: without it the TI does not notice when
# the other side closes the connection
netdisk: $(PROG)
ifneq ($(SCORES),)
	@mkdir -p $(DEV)/tipi/tipi_disk/PLUGINS && cp $(FNTI)/plugin/26.py $(DEV)/tipi/tipi_disk/PLUGINS/
endif
TIPI    := $(if $(SCORES),TIPI=1)

run: $(PROG) netdisk
	$(MAKE) -C $(DEV) run PROGRAM=$(CURDIR)/$(PROG) $(TIPI)

shot: $(PROG) netdisk
	$(MAKE) -C $(DEV) shot PROGRAM=$(CURDIR)/$(PROG) SHOT_MS=$(SHOT_MS) KEYS='$(KEYS)' $(TIPI)
	@mkdir -p build && cp $(DEV)/build/shot.png $(DEV)/build/shot.txt build/

disk: $(PROG)
	$(MAKE) -C $(DEV) disk PROGRAM=$(CURDIR)/$(PROG) IMAGE=$(CURDIR)/$(FILES).dsk

program:
	@echo $(CURDIR)/$(PROG)

clean:
	rm -rf build $(FILES)[1-9] $(FILES).dsk
