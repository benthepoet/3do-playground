#include "platform/memory.h"

#include "mem.h"

static s32 free_of(u32 type)
{
    MemInfo info;

    AvailMem(&info, type);
    return (s32)(info.minfo_SysFree + info.minfo_TaskFree);
}

s32 memory_free(void)
{
    return free_of(MEMTYPE_DRAM) + free_of(MEMTYPE_VRAM);
}
