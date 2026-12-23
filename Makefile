# On the host, every target is forwarded to the pinned container. The real
# rules are in build.mk and refuse to run anywhere else.
#
#   make            PC tests, then the ISO
#   make iso        build/release/<NAME>.iso
#   make test       PC tests of src/core
#   make smoke      play the scenarios in headless Opera and compare the screens
#   make approve    save the current screens as the approved ones
#   make repro      two clean builds must be byte-identical
#   make check      everything CI runs
#   make lint       shellcheck the scripts
#   make run        open the ISO in RetroArch on the host
#   make shell      a shell in the container
#   make clean
#
# Add DEBUG=1 for an unoptimised build with stack checks (build/debug/).
include project.mk

ifdef TDO_IN_CONTAINER
include build.mk
else

GOALS := $(or $(MAKECMDGOALS),all)
.PHONY: forward run shell $(GOALS)

ifneq ($(filter run shell,$(GOALS)),)
VARIANT := $(if $(filter 1,$(DEBUG)),debug,release)
run:
	@container/run.sh make iso $(MAKEOVERRIDES)
	retroarch -L opera_libretro.so build/$(VARIANT)/$(NAME).iso
shell:
	@docker run --rm -it --platform linux/amd64 -u "$$(id -u):$$(id -g)" \
	  -e HOME=/tmp -v "$(CURDIR):/work" -w /work "$$(container/tag.sh)" bash
else
$(GOALS): forward
	@:
forward:
	@container/run.sh make $(GOALS) $(MAKEOVERRIDES)
endif
endif
