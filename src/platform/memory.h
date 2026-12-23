#ifndef PLATFORM_MEMORY_H
#define PLATFORM_MEMORY_H

#include "types.h"

/* All free bytes, DRAM and VRAM, whether the system or this task holds them. */
s32 memory_free(void);

#endif
