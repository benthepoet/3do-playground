#ifndef CORE_FIX_H
#define CORE_FIX_H

/* 16.16 fixed point in plain C, for rules that must also run on the PC and
 * for single products. For arrays of points use the matrix calls in
 * operamath.h. int is 32 bits on the ARM60 and in the PC tests. */

#define FIX_ONE 65536
#define FIX(n)  ((n) * FIX_ONE) /* a whole number */

/* a * b, rounded down. The result must fit: nothing checks it. */
int fix_mul(int a, int b);

/* a . b for vectors no longer than 1. One multiply a term where fix_mul takes
 * three, and within 8 / 65536. A longer vector overflows. */
int fix_unit_dot(const int a[3], const int b[3]);

/* The same for two numbers from -1 to 1. */
#define FIX_UNIT_MUL(a, b) (((a) >> 1) * ((b) >> 1) >> 14)

/* num / den as 16.16, rounded down, for 0 <= num <= den and den > 0. */
int fix_ratio(int num, int den);

#endif
