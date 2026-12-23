# The pinned build environment. Every compile, disc build and test runs in
# this image: `make` on the host forwards here (see the root Makefile).
#
# Everything is pinned: the base image by digest, packages by a
# snapshot.debian.org date, the devkit and the emulator by commit. The image
# tag is a hash of this file (container/tag.sh), so any edit gives a new image.
#
# Don't push this image to a public registry: it contains the 3DO SDK
# libraries and Portfolio OS files from the devkit.
FROM debian:bookworm-20251208@sha256:7e5bc0e499a8d50cb1e32287944a90b9ec8fd7d500673e75daff3f52882f5798

ARG SNAPSHOT=20251208T000000Z

# gcc-multilib brings the 32-bit runtime that armcc (an i386 program) needs,
# and lets the PC tests build with -m32, so int, long and pointers have the
# same sizes as on the ARM60.
RUN rm -f /etc/apt/sources.list.d/debian.sources \
 && printf '%s\n' \
    "deb [check-valid-until=no] http://snapshot.debian.org/archive/debian/${SNAPSHOT} bookworm main" \
    "deb [check-valid-until=no] http://snapshot.debian.org/archive/debian/${SNAPSHOT} bookworm-updates main" \
    "deb [check-valid-until=no] http://snapshot.debian.org/archive/debian-security/${SNAPSHOT} bookworm-security main" \
    > /etc/apt/sources.list \
 && apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      gcc gcc-multilib libc6-dev make python3 git ca-certificates shellcheck \
 && rm -rf /var/lib/apt/lists/*

# trapexit's 3do-devkit: Norcroft ARM C 4.91 (native Linux build 130),
# Portfolio 2.5 headers and libraries, and the boot disc's base files
# (takeme/). docs/, src/ and examples/community/ are kept so that agents can
# search the SDK manuals and sample code offline.
ARG DEVKIT_COMMIT=54c277b1f2eb7b50961c56ea39a23b85075af305
RUN git clone --filter=blob:none --no-checkout \
      https://github.com/trapexit/3do-devkit.git /opt/3do-devkit \
 && cd /opt/3do-devkit \
 && git sparse-checkout set --no-cone \
      '/README.md' '/Makefile' '/bin/*/linux/' '/include/' '/lib/' \
      '/takeme/' '/docs/' '/src/' '/examples/community/' \
 && git checkout -q "${DEVKIT_COMMIT}" \
 && echo "${DEVKIT_COMMIT}" > COMMIT \
 && rm -rf .git

# Opera, the 3DO emulator, as a libretro core for the headless tests. It boots
# discs with its built-in open boot ROM, so no 3DO BIOS is needed. Never put a
# BIOS file in this image or the repo.
ARG OPERA_COMMIT=973f5dd1b9a85b9631c837c3de91bfac976487c7
RUN git clone --filter=blob:none --no-checkout \
      https://github.com/libretro/opera-libretro.git /tmp/opera \
 && git -C /tmp/opera checkout -q "${OPERA_COMMIT}" \
 && make -C /tmp/opera -j4 platform=unix \
 && mkdir -p /opt/opera/include \
 && cp /tmp/opera/opera_libretro.so /tmp/opera/LICENSE /opt/opera/ \
 && cp /tmp/opera/libretro-common/include/libretro.h /opt/opera/include/ \
 && echo "${OPERA_COMMIT}" > /opt/opera/COMMIT \
 && rm -rf /tmp/opera

ENV TDO_DEVKIT_PATH=/opt/3do-devkit \
    OPERA_CORE=/opt/opera/opera_libretro.so \
    TDO_IN_CONTAINER=1 \
    PATH=/opt/3do-devkit/bin/buildtools/linux:/opt/3do-devkit/bin/tools/linux:/opt/3do-devkit/bin/compiler/linux:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

WORKDIR /work
