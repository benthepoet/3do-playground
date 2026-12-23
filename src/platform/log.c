#include "platform/log.h"

#include "graphics.h"
#include "operror.h"

void check(Err err, const char *what)
{
    Item vbl_io;

    if (err >= 0)
        return;
    kprintf(LOG "FAILED %s\n", what);
    PrintfSysErr(err);
    vbl_io = CreateVBLIOReq();
    for (;;)
        WaitVBL(vbl_io, 60);
}
