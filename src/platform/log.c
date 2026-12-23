#include "platform/log.h"

#include "graphics.h"
#include "operror.h"
#include "stdlib.h"

void check(Err err, const char *what)
{
    Item vbl_io;

    if (err >= 0)
        return;
    kprintf(LOG "FAILED %s\n", what);
    PrintfSysErr(err);
    vbl_io = CreateVBLIOReq();
    if (vbl_io < 0)
        exit(1); /* without it the loop below would spin */
    for (;;)
        WaitVBL(vbl_io, 60);
}
