# bugs - Sinclair QL (xtc68/C68), made with `make new` of development-kit-ql-and-fujinet.
#
#   make           build/ql/bugs (a QDOS program): the C files in ../../core/ together with platform.c
#   make run       the kit's sQLux with the program (its folder is WIN1_, EXEC_W win1_bugs)
#   make shot      a run without a window in the kit: build/shot.png + build/shot.txt
#                  (SHOT_MS=20000, KEYS='wait 15000ms; type AB; key ENTER')
#   make disk      bugs.img, a QL floppy with the program and a BOOT file (the kit's make disk)
#   make program   prints the program's path (for tools)
#   make clean
#
# The kit is looked for in ../../devkits/ and next to the project folder; or make DEV=/path/to/kit.

KIT     := development-kit-ql-and-fujinet
NAME    := bugs
TOP     := $(abspath ../..)
DEV     ?= $(firstword $(wildcard $(TOP)/devkits/$(KIT) $(abspath $(TOP)/../$(KIT))))
ifeq ($(DEV),)
$(error the QL kit $(KIT) is neither in $(TOP)/devkits/ nor next to $(TOP): make DEV=/path/to/kit)
endif
QCC     := $(DEV)/opt/xtc68/bin/qcc
export PATH := $(DEV)/opt/xtc68/bin:$(PATH)
SHOT_MS ?= 20000
KEYS    ?=

include $(TOP)/scores.mk
ifneq ($(SCORES),)
NET     := net/network.c
NETINC  := -Inet
endif
CORE    := $(wildcard ../../core/*.c)
HDRS    := $(wildcard ../../core/*.h) platform.h build/scores_host.h
PROG    := build/ql/$(NAME)

.PHONY: all run shot disk program clean
.DELETE_ON_ERROR:
all: $(PROG)

$(PROG): $(CORE) platform.c $(HDRS)
	mkdir -p build/ql
	$(QCC) -O -ms -I. -Ibuild -I../../core $(NETINC) -o $@ $(CORE) platform.c $(NET)

ifneq ($(SCORES),)
# with the online scores: fujinet-ql's driver, FujiNet-PC on the QL's second serial port
FNQL    ?= $(firstword $(wildcard $(TOP)/devkits/fujinet-ql $(abspath $(TOP)/../fujinet-ql)))
FRAMES  ?= $(shell echo $$(( ($(SHOT_MS) * 50 + 500) / 1000 )))
netdisk: $(PROG)
	$(MAKE) -s -C $(FNQL) ql
	cp $(FNQL)/build/ql/fndrv_bin $(FNQL)/build/ql/fnsrv $(FNQL)/build/ql/fnsrvp build/ql/
.PHONY: netdisk

run: netdisk
	SOUND=4 RUN=1 TEST=quest PROG=$(NAME) QLDIR=$(CURDIR)/build/ql $(FNQL)/tools/test.sh

shot: netdisk
	TEST=quest PROG=$(NAME) QLDIR=$(CURDIR)/build/ql FRAMES=$(FRAMES) QUEST_KEYS='$(KEYS)' $(FNQL)/tools/test.sh
	cp $(FNQL)/build/shot.png $(DEV)/build/shot.txt build/
else
run: $(PROG)
	SOUND=4 $(MAKE) -C $(DEV) run PROGRAM=$(CURDIR)/$(PROG)

shot: $(PROG)
	$(MAKE) -C $(DEV) shot PROGRAM=$(CURDIR)/$(PROG) SHOT_MS=$(SHOT_MS) KEYS='$(KEYS)'
	mkdir -p build && cp $(DEV)/build/shot.png $(DEV)/build/shot.txt build/
endif

ifneq ($(SCORES),)
# with the online scores: fujinet-ql's driver and its job are on the disk too, BOOT starts all of it
disk: netdisk
	printf '10 a=RESPR(2048):LBYTES flp1_fndrv_bin,a:CALL a\n20 EXEC flp1_fnsrv\n30 PAUSE 100\n40 EXEC_W flp1_$(NAME)\n' > build/ql/BOOT
	$(DEV)/opt/qltools/qltools $(CURDIR)/$(NAME).img -fdd $(NAME) > /dev/null
	cd build/ql && $(DEV)/opt/qltools/qltools $(CURDIR)/$(NAME).img -W BOOT fndrv_bin fnsrv $(NAME) > /dev/null
else
disk: $(PROG)
	$(MAKE) -C $(DEV) disk PROGRAM=$(CURDIR)/$(PROG) IMAGE=$(CURDIR)/$(NAME).img
endif

program:
	@echo $(CURDIR)/$(PROG)

clean:
	rm -rf build $(NAME).img
