# The real build. Included by the Makefile inside the container only.
ifndef TDO_IN_CONTAINER
$(error build.mk runs only in the container: use `make` from the repo root)
endif

.DEFAULT_GOAL := all
.DELETE_ON_ERROR:

DK      := $(TDO_DEVKIT_PATH)
VARIANT := $(if $(filter 1,$(DEBUG)),debug,release)
OUT     := build/$(VARIANT)
ISO     := $(OUT)/$(NAME).iso

# Compiler and linker flags follow the devkit's Makefile, which explains each.
# Keep -za1: the ARM60 has no 16-bit loads, and a disc built with -za0 failed
# on a real FZ-1 although it worked in Opera.
ifeq ($(VARIANT),debug)
OPT := -O0 -DDEBUG=1
else
OPT := -O2 -zpno_check_stack -DNDEBUG=1
endif
APCS     := 3/32/nofp/swst/wide/softfp
INCFLAGS := -Isrc -I$(DK)/include/3do -I$(DK)/include/community
CFLAGS   := $(OPT) -bigend -za1 -zi4 -fa -fh -fx -fpu none -arch 3 -apcs $(APCS)
ASFLAGS  := -bigend -fpu none -arch 3 -apcs 3/32/nofp/swst
LDFLAGS  := -match 0x1 -nodebug -noscanlib -nozeropad -verbose -remove \
            -aif -reloc -dupok -ro-base 0
LIBS := $(addprefix $(DK)/lib/3do/, \
          3dlib.lib audio.lib codec.lib compression.lib cpluslib.lib \
          DataAcq.lib DataAcqShuttle.lib DS.lib DSShuttle.lib exampleslib.lib \
          filesystem.lib graphics.lib input.lib international.lib intmath.lib \
          lib3do.lib music.lib mvelib.lib operamath.lib pgl.lib string.lib \
          Subscriber.lib swi.lib) \
        $(addprefix $(DK)/lib/community/, \
          cpplib.lib example_folio.lib svc_funcs.lib svc_mem.lib libc.lib)

SRCS := $(sort $(wildcard src/*.c src/*/*.c))
ASMS := $(sort $(wildcard src/*.s src/*/*.s))
HDRS := $(sort $(wildcard src/*.h src/*/*.h))
OBJS := $(SRCS:src/%.c=$(OUT)/obj/%.o) $(ASMS:src/%.s=$(OUT)/obj/%.s.o)
MKS  := Makefile build.mk project.mk tools/armcc.sh

.PHONY: all iso test smoke approve repro lint check clean FORCE

all: test iso
iso: $(ISO)

# One after another, even under make -j: repro deletes what smoke uses. The debug
# build compares the assembly with C. It goes first, so that build/smoke is left
# with the release build's screens.
check:
	@for t in lint test iso "smoke DEBUG=1" smoke repro; do $(MAKE) $$t SCENARIO= || exit 1; done

# Every object depends on every header of ours: simple, and never stale.
$(OUT)/obj/%.o: src/%.c $(HDRS) $(MKS)
	@mkdir -p $(@D)
	tools/armcc.sh armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(OUT)/obj/%.s.o: src/%.s $(MKS)
	@mkdir -p $(@D)
	tools/armcc.sh armasm $(ASFLAGS) $< -o $@

$(OUT)/LaunchMe: $(OBJS)
	@armlink -o $@ $(LDFLAGS) $(DK)/lib/3do/cstartup.o $(LIBS) $(OBJS) \
	  > $(OUT)/link.log 2>&1 || { cat $(OUT)/link.log; exit 1; }
	@modbin --name="$(NAME)" --stack=$(STACKSIZE) $@ $@ >> $(OUT)/link.log

# The disc is staged from scratch each time: the devkit's base files
# (Portfolio OS, from the image), then our disc/, then the program. modbin's
# --time is left out because it would make every build different.
$(ISO): $(OUT)/LaunchMe FORCE
	@rm -rf $(OUT)/disc && mkdir -p $(OUT)/disc
	@cp -a $(DK)/takeme/. $(OUT)/disc/
	@cp -R disc/. $(OUT)/disc/
	@rm -f $(OUT)/disc/README.md
	@cp $(OUT)/LaunchMe $(OUT)/disc/LaunchMe
	3dt pack $(OUT)/disc -o $@

# PC tests. src/core has no 3DO includes, so it also builds with gcc.
# -m32 gives the ARM60's type sizes; -funsigned-char its char.
PCFLAGS := -m32 -std=c89 -pedantic -funsigned-char -O1 -g \
           -Wall -Wextra -Werror -Isrc
CORE  := $(sort $(wildcard src/core/*.c))
TESTS := $(patsubst tests/%.c,build/tests/%,$(sort $(wildcard tests/test_*.c)))

build/tests/%: tests/%.c $(wildcard tests/*.h) $(CORE) $(HDRS) $(MKS)
	@mkdir -p $(@D)
	gcc $(PCFLAGS) $< $(CORE) -o $@

test: $(TESTS)
	@set -e; for t in $(TESTS); do $$t; done
	@python3 -B tools/emu/test_scenarios.py

# Emulator test. gnu89, not c89: libretro.h needs the newer integer types.
build/tools/oprun: tools/emu/oprun.c
	@mkdir -p $(@D)
	gcc -std=gnu89 -Wall -Wextra -Werror -O2 -I/opt/opera/include $< -o $@ -ldl

SCENARIO :=
smoke: $(ISO) build/tools/oprun
	@python3 -B tools/emu/scenarios.py --only "$(SCENARIO)" $(ISO)

# Saves the screens as the approved ones. Look at them first.
approve: $(ISO) build/tools/oprun
	@python3 -B tools/emu/scenarios.py --approve --only "$(SCENARIO)" $(ISO)

repro:
	@rm -rf build/release && $(MAKE) -s iso DEBUG= >/dev/null
	@sha256sum build/release/$(NAME).iso > build/repro.sum
	@rm -rf build/release && $(MAKE) -s iso DEBUG= >/dev/null
	@sha256sum -c build/repro.sum

lint:
	shellcheck container/*.sh scripts/* tools/*.sh .githooks/*

clean:
	rm -rf build
