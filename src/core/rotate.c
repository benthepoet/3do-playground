#include "core/rotate.h"

#include "core/fix.h"

#define STEP_BITS 4 /* log2 of the angle between two table entries */
#define STEPS     (ANGLE_QUARTER >> STEP_BITS)

/* sin of 0 to 90 degrees, 16.16. */
static const int quarter[STEPS + 1] = {
        0,  1608,  3216,  4821,  6424,  8022,  9616, 11204,
    12785, 14359, 15924, 17479, 19024, 20557, 22078, 23586,
    25080, 26558, 28020, 29466, 30893, 32303, 33692, 35062,
    36410, 37736, 39040, 40320, 41576, 42806, 44011, 45190,
    46341, 47464, 48559, 49624, 50660, 51665, 52639, 53581,
    54491, 55368, 56212, 57022, 57798, 58538, 59244, 59914,
    60547, 61145, 61705, 62228, 62714, 63162, 63572, 63944,
    64277, 64571, 64827, 65043, 65220, 65358, 65457, 65516,
    65536
};

int angle_sin(int angle)
{
    int a = angle & ANGLE_MASK;
    int negative = a >= 2 * ANGLE_QUARTER;
    int i;
    int s;

    if (negative)
        a -= 2 * ANGLE_QUARTER;
    if (a > ANGLE_QUARTER)
        a = 2 * ANGLE_QUARTER - a;
    i = a >> STEP_BITS;
    s = quarter[i];
    a &= (1 << STEP_BITS) - 1;
    if (a != 0)
        s += (quarter[i + 1] - s) * a >> STEP_BITS;
    return negative ? -s : s;
}

int angle_cos(int angle)
{
    return angle_sin(angle + ANGLE_QUARTER);
}

void rotate_axes(int rows[3][3], int yaw, int pitch)
{
    int sy = angle_sin(yaw);
    int cy = angle_cos(yaw);
    int sp = angle_sin(pitch);
    int cp = angle_cos(pitch);

    rows[0][0] = cy;
    rows[0][1] = 0;
    rows[0][2] = -sy;
    rows[1][0] = -FIX_UNIT_MUL(sy, sp);
    rows[1][1] = cp;
    rows[1][2] = -FIX_UNIT_MUL(cy, sp);
    rows[2][0] = FIX_UNIT_MUL(sy, cp);
    rows[2][1] = sp;
    rows[2][2] = FIX_UNIT_MUL(cy, cp);
}
