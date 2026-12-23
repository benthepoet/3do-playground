#ifndef CORE_READOUT_H
#define CORE_READOUT_H

#define READOUT_SIZE 8 /* "12.3 MS" and its end */

/* Write a time as milliseconds with one decimal, rounded down, at most
 * 99.9. */
void readout_format(char *text, unsigned int usec);

#endif
