#ifndef PLATFORM_MEMORY_H
#define PLATFORM_MEMORY_H

#include "types.h"

/* All free bytes, DRAM and VRAM, whether the system or this task holds them.
 * It doesn't show Items: the kernel keeps them in memory of its own. A leaked
 * IOReq left this number unchanged in Opera. */
s32 memory_free(void);

#endif
