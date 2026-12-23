/* Solid shapes over a floor, one colour a face, and a camera to fly.
 *
 * D-pad: move and turn. L, R: step sideways. A, B: rise, sink. C with up or
 * down: look. P: spin the shapes, or stop them; with C, turn them one step. X: show or hide the time that
 * a frame takes, the worst of the last second, in milliseconds. */
#include "experiments/experiment.h"

#include "core/camera.h"
#include "core/fix.h"
#include "core/mesh.h"
#include "core/readout.h"
#include "core/rotate.h"
#include "core/screen.h"
#include "core/shade.h"
#include "core/ticks.h"
#include "platform/clock.h"
#include "platform/display.h"
#include "platform/log.h"
#include "platform/render3d.h"

#define MAX_CELS 160
#define SKY      RGB15(12, 18, 27)

#define TILES     6 /* along each side of the floor */
#define TILE_SIZE FIX(11)
#define FLOOR_DIM RGB15(6, 14, 8)
#define FLOOR_LIT RGB15(9, 19, 10)

typedef struct Body {
    const Mesh *mesh;
    int pos[3];
    int spin_yaw; /* a tick */
    int spin_pitch;
    unsigned int rgb15;
} Body;

/* None may touch another, or the painter's order would show. */
static const Body bodies[] = {
    { &mesh_cube, { FIX(-9), FIX(2), FIX(-4) }, 12, 0, RGB15(29, 9, 7) },
    { &mesh_octahedron, { 0, FIX(6), 0 }, 16, 9, RGB15(30, 26, 8) },
    { &mesh_pyramid, { FIX(9), FIX(2), FIX(-4) }, -9, 0,
      RGB15(10, 14, 30) },
    { &mesh_cube, { FIX(12), FIX(7), FIX(14) }, 7, 13,
      RGB15(28, 14, 27) },
    { &mesh_pyramid, { FIX(-14), FIX(2), FIX(14) }, 5, 0,
      RGB15(30, 18, 8) },
    { &mesh_octahedron, { FIX(1), FIX(4), FIX(20) }, -14, 6,
      RGB15(9, 27, 27) }
};

#define TURN_STEP 32 /* ticks of spin, for C with P */

#define BODIES ((int)(sizeof(bodies) / sizeof(bodies[0])))

/* Up, to the left and towards where the camera starts: (-2, 6, -3) / 7. */
static const int to_light[3] = { -18725, 56174, -28087 };
static const int origin[3] = { 0, 0, 0 };

static int floor_points[(TILES + 1) * (TILES + 1)][3];
static Camera camera;
static Ticks ticks;
static int turned; /* ticks that the shapes have spun for */
static int spinning;
static int spin_from; /* turned, when the spin started */
static int was_dropped;

static int show_time;
static u32 worst; /* microseconds, in this second */
static int worst_ticks;
static char readout[READOUT_SIZE];

static Err flat_open(void)
{
    u32 now;
    Err err;
    int i;
    int j;
    int n = 0;

    err = clock_read(&now);
    if (err < 0)
        return err;
    err = render_open(MAX_CELS);
    if (err < 0)
        return err;
    for (i = 0; i <= TILES; i++)
        for (j = 0; j <= TILES; j++) {
            floor_points[n][0] = (j - TILES / 2) * TILE_SIZE;
            floor_points[n][1] = 0;
            floor_points[n][2] = (TILES / 2 - i) * TILE_SIZE;
            n++;
        }
    camera_init(&camera);
    ticks_init(&ticks, (unsigned int)now);
    turned = 0;
    spinning = 0;
    was_dropped = 0;
    show_time = 1;
    worst = 0;
    worst_ticks = 0;
    readout_format(readout, 0);
    return 0;
}

static void draw_floor(void)
{
    unsigned char c[4];
    int i;
    int j;

    render_points(floor_points, (TILES + 1) * (TILES + 1), origin, NULL);
    for (i = 0; i < TILES; i++)
        for (j = 0; j < TILES; j++) {
            c[0] = (unsigned char)(i * (TILES + 1) + j);
            c[1] = (unsigned char)(c[0] + 1);
            c[3] = (unsigned char)(c[0] + TILES + 1);
            c[2] = (unsigned char)(c[3] + 1);
            if (render_face(c))
                render_paint((i + j) & 1 ? FLOOR_DIM : FLOOR_LIT);
        }
}

static void draw_body(const Body *b)
{
    int axes[3][3];
    int light[3];
    const MeshFace *f;
    int i;

    rotate_axes(axes, turned * b->spin_yaw, turned * b->spin_pitch);
    /* Turn the light once, instead of every normal. */
    for (i = 0; i < 3; i++)
        light[i] = fix_unit_dot(to_light, axes[i]);
    render_points(b->mesh->verts, b->mesh->vert_count, b->pos, axes);
    f = b->mesh->faces;
    for (i = b->mesh->face_count; i > 0; i--, f++)
        if (render_face(f->v))
            render_paint(shade_colour(b->rgb15,
                                      shade_light(f->normal, light)));
}

static void draw_bodies(void)
{
    const Body *seen[BODIES];
    int depths[BODIES];
    int count = 0;
    int depth;
    int i;
    int j;

    for (i = 0; i < BODIES; i++) {
        if (!render_sees(bodies[i].pos, bodies[i].mesh->radius, &depth))
            continue;
        for (j = count; j > 0 && depths[j - 1] < depth; j--) {
            depths[j] = depths[j - 1];
            seen[j] = seen[j - 1];
        }
        depths[j] = depth;
        seen[j] = &bodies[i];
        count++;
    }
    for (i = 0; i < count; i++)
        draw_body(seen[i]);
}

/* The time is taken before the text is drawn, because the text is slow. */
static Err draw_time(u32 started, int steps)
{
    u32 now;
    Err err;

    err = clock_read(&now);
    if (err < 0)
        return err;
    if (now - started > worst)
        worst = now - started;
    worst_ticks += steps;
    if (worst_ticks >= TICKS_PER_SEC) {
        readout_format(readout, (unsigned int)worst);
        worst = 0;
        worst_ticks = 0;
    }
    if (!show_time)
        return 0;
    return display_text(SAFE_LEFT, SAFE_TOP, readout);
}

static Err flat_frame(const Pad *pad)
{
    int axes[3][3];
    u32 now;
    Err err;
    int steps;
    int dropped;

    err = clock_read(&now);
    if (err < 0)
        return err;
    steps = ticks_step(&ticks, (unsigned int)now);
    camera_step(&camera, pad->held, steps);
    if ((pad->pressed & PAD_P) && (pad->held & PAD_C)) {
        turned = (turned + TURN_STEP) & ANGLE_MASK;
        kprintf(LOG "turned %d\n", turned);
    } else if (pad->pressed & PAD_P) {
        spinning = !spinning;
        if (spinning) {
            spin_from = turned;
            kprintf(LOG "spin\n");
        } else { /* yes or no: the angle depends on the timing */
            kprintf(LOG "stop, turned %s\n",
                    turned != spin_from ? "yes" : "no");
        }
        kprintf(LOG "camera %d %d %d\n", camera.pos[0] >> 16,
                camera.pos[1] >> 16, camera.pos[2] >> 16);
    }
    if (pad->pressed & PAD_X)
        show_time = !show_time;
    if (spinning) /* a whole number of turns for any spin, so it wraps */
        turned = (turned + steps) & ANGLE_MASK;

    err = display_clear(SKY);
    if (err < 0)
        return err;
    rotate_axes(axes, camera.yaw, camera.pitch);
    render_begin(camera.pos, axes);
    draw_floor(); /* everything stands on it, and the camera is above */
    draw_bodies();
    err = render_end(&dropped);
    if (err < 0)
        return err;
    if (dropped > 0 && !was_dropped) {
        was_dropped = 1;
        kprintf(LOG "no room for %d cels\n", dropped);
    }
    return draw_time(now, steps);
}

static void flat_close(void)
{
    render_close();
}

const Experiment flat_3d = {
    "Flat-shaded 3D", flat_open, flat_frame, flat_close
};
