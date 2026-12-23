#include "platform/input.h"

#include "controlpad.h"
#include "event.h"

#define ALL_BUTTONS 0xffffffff

static const struct {
    u32 control;
    unsigned int pad;
} buttons[] = {
    { ControlLeft, PAD_LEFT },   { ControlRight, PAD_RIGHT },
    { ControlUp, PAD_UP },       { ControlDown, PAD_DOWN },
    { ControlA, PAD_A },         { ControlB, PAD_B },
    { ControlC, PAD_C },         { ControlStart, PAD_P },
    { ControlX, PAD_X },         { ControlLeftShift, PAD_L },
    { ControlRightShift, PAD_R }
};

#define BUTTONS ((int)(sizeof(buttons) / sizeof(buttons[0])))

Err input_open(void)
{
    return InitControlPad(1);
}

Err input_read(Pad *pad)
{
    u32 raw = 0;
    unsigned int down = 0;
    Err err;
    int i;

    /* Ask for every button's present state. pad_update finds the presses. */
    err = DoControlPad(1, &raw, (s32)ALL_BUTTONS);
    if (err < 0)
        return err;
    for (i = 0; i < BUTTONS; i++)
        if (raw & buttons[i].control)
            down |= buttons[i].pad;
    pad_update(pad, down);
    return 0;
}
