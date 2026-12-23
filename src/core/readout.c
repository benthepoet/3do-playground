#include "core/readout.h"

void readout_format(char *text, unsigned int usec)
{
    int tenths = usec > 99900 ? 999 : (int)(usec / 100);

    text[0] = (char)('0' + tenths / 100);
    text[1] = (char)('0' + tenths / 10 % 10);
    text[2] = '.';
    text[3] = (char)('0' + tenths % 10);
    text[4] = ' ';
    text[5] = 'M';
    text[6] = 'S';
    text[7] = 0;
}
