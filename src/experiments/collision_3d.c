/* A yard of solid boxes to walk in: slide along walls, climb steps, jump, and
 * fall. The boxes that you push against or stand on light up.
 *
 * D-pad: walk and turn. L, R: step sideways. A: jump. C with up or down:
 * look. P: back to the start; with C, turn a sixteenth of a circle. X: show
 * or hide the time that a frame takes. */
#include "experiments/experiment.h"

#include "core/fix.h"
#include "core/mesh.h"
#include "core/rotate.h"
#include "core/shade.h"
#include "core/solid.h"
#include "core/ticks.h"
#include "core/walker.h"
#include "experiments/frame_time.h"
#include "platform/clock.h"
#include "platform/display.h"
#include "platform/log.h"
#include "platform/render3d.h"

#define MAX_CELS 160
#define SKY      RGB15(12, 18, 27)

#define TILES     6 /* along each side of the floor */
#define TILE_SIZE FIX(11)
#define FLOOR_DIM RGB15(13, 13, 12)
#define FLOOR_LIT RGB15(17, 17, 15)

#define HALF   (TILES / 2 * 11) /* whole units, as in SOLID */
#define WALL_H 9
#define WALLS  RGB15(20, 17, 14)

#define SOLID(x0, x1, y0, y1, z0, z1) \
    { { FIX(x0), FIX(y0), FIX(z0) }, { FIX(x1), FIX(y1), FIX(z1) } }

/* The boxes that are drawn as such, then what surrounds the yard. */
static const Solid solids[] = {
    /* Steps up to a bridge, which ends on a tower. */
    SOLID(-20, -14, 0, 1, -12, -9),
    SOLID(-20, -14, 0, 2, -9, -6),
    SOLID(-20, -14, 0, 3, -6, -3),
    SOLID(-20, -14, 0, 4, -3, 0),
    SOLID(-20, -14, 0, 5, 0, 3),
    SOLID(-20, -14, 0, 6, 3, 7),
    SOLID(-14, 8, 5, 6, 3, 7),
    SOLID(8, 14, 0, 6, 2, 8),
    /* On them: a parapet, so that you don't walk off the top step, and the
     * goal. */
    SOLID(-20, -14, 6, 8, 6, 7),
    SOLID(12, 14, 6, 11, 2, 8),
    /* The other way up: from the first to the tower. */
    SOLID(9, 13, 0, 4, -7, -3),
    SOLID(2, 6, 0, 3, -9, -5),
    /* A wall with a doorway, one unit wider than the walker. */
    SOLID(-33, -2, 0, 7, 17, 19),
    SOLID(2, 33, 0, 7, 17, 19),
    SOLID(-2, 2, 5, 7, 17, 19),
    /* Behind it. */
    SOLID(-3, 3, 0, 2, 27, 33),
    SOLID(12, 16, 0, 4, 24, 28),

    SOLID(-HALF, HALF, -8, 0, -HALF, HALF),
    SOLID(-HALF - 8, -HALF, -8, 99, -HALF, HALF),
    SOLID(HALF, HALF + 8, -8, 99, -HALF, HALF),
    SOLID(-HALF, HALF, -8, 99, -HALF - 8, -HALF),
    SOLID(-HALF, HALF, -8, 99, HALF, HALF + 8)
};

#define SOLIDS ((int)(sizeof(solids) / sizeof(solids[0])))
#define BOXES  (SOLIDS - 5)

static const unsigned int colours[] = {
    RGB15(27, 22, 12), RGB15(27, 20, 11), RGB15(27, 18, 10),
    RGB15(27, 16, 9), RGB15(27, 14, 8), RGB15(27, 12, 7),
    RGB15(21, 13, 8), RGB15(10, 16, 26),
    RGB15(27, 12, 7), RGB15(29, 26, 6),
    RGB15(9, 20, 24), RGB15(24, 10, 10),
    RGB15(12, 20, 12), RGB15(12, 20, 12), RGB15(15, 23, 14),
    RGB15(22, 14, 24), RGB15(26, 23, 9)
};

/* Refuses to compile when a box has no colour, or there are too many. */
typedef char colours_fit[sizeof(colours) / sizeof(colours[0]) == BOXES
                         && SOLIDS <= SOLIDS_MAX ? 1 : -1];

#define FACES 6

/* Sunk a little under the floor, which is drawn over it, so that no sky
 * shows where they meet. */
static const Solid yard = {
    { FIX(-HALF), -FIX_ONE / 2, FIX(-HALF) },
    { FIX(HALF), FIX(WALL_H), FIX(HALF) }
};

/* Up, to the left and towards where you start: (-2, 6, -3) / 7. */
static const int to_light[3] = { -18725, 56174, -28087 };
static const int origin[3] = { 0, 0, 0 };
static const int start_pos[3] = { 0, 0, FIX(-26) };

static int floor_points[(TILES + 1) * (TILES + 1)][3];
static int face_lights[FACES];
static Walker walker;
static Ticks ticks;
static int was_dropped;

static Err collision_open(void)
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
    for (i = 0; i < FACES; i++)
        face_lights[i] = shade_light(mesh_cube.faces[i].normal, to_light);
    walker_init(&walker, start_pos);
    ticks_init(&ticks, (unsigned int)now);
    was_dropped = 0;
    frame_time_open();
    return 0;
}

/* The corners in the order of mesh_cube, so that its faces fit. */
static void place_box(const Solid *s)
{
    int points[MESH_MAX_VERTS][3];
    int i;
    int k;

    for (i = 0; i < mesh_cube.vert_count; i++)
        for (k = 0; k < 3; k++)
            points[i][k] = mesh_cube.verts[i][k] < 0 ? s->lo[k] : s->hi[k];
    render_points((const int (*)[3])points, mesh_cube.vert_count, origin,
                  NULL);
}

/* The box around the yard from inside: each side the other way round, which
 * gives it the light of the side opposite. */
static void draw_walls(void)
{
    const MeshFace *f = mesh_cube.faces;
    unsigned char c[4];
    int i;

    place_box(&yard);
    for (i = 0; i < FACES; i++, f++) {
        if (f->normal[1] != 0)
            continue; /* no roof, and the floor has its own tiles */
        c[0] = f->v[0];
        c[1] = f->v[3];
        c[2] = f->v[2];
        c[3] = f->v[1];
        if (render_face(c))
            render_paint(shade_colour(WALLS, face_lights[i ^ 1]));
    }
}

static void draw_floor(void)
{
    unsigned char c[4];
    int i;
    int j;

    render_points((const int (*)[3])floor_points,
                  (TILES + 1) * (TILES + 1), origin, NULL);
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

/* Halfway to white. */
static unsigned int light_up(unsigned int rgb15)
{
    return (rgb15 >> 1 & RGB15(15, 15, 15)) + RGB15(16, 16, 16);
}

/* render_face drops the sides that are turned away too, but only after it has
 * cut those that reach past the eye, which is slow. */
static int faces_eye(const Solid *s, const MeshFace *f, const int eye[3])
{
    int k;

    for (k = 0; k < 2 && f->normal[k] == 0; k++)
        ;
    return f->normal[k] < 0 ? eye[k] < s->lo[k] : eye[k] > s->hi[k];
}

static void draw_boxes(const int eye[3])
{
    int seen[BOXES];
    int mid[3];
    const MeshFace *f;
    const Solid *s;
    unsigned int colour;
    int count = 0;
    int radius;
    int depth;
    int i;
    int j;
    int k;

    for (i = 0; i < BOXES; i++) {
        s = &solids[i];
        radius = 0;
        for (k = 0; k < 3; k++) {
            mid[k] = (s->lo[k] + s->hi[k]) >> 1;
            radius += (s->hi[k] - s->lo[k]) >> 1; /* more than enough */
        }
        if (render_sees(mid, radius, &depth))
            seen[count++] = i;
    }
    solid_sort(solids, seen, count, eye);
    for (i = 0; i < count; i++) {
        colour = colours[seen[i]];
        if (walker.touched >> seen[i] & 1)
            colour = light_up(colour);
        s = &solids[seen[i]];
        place_box(s);
        f = mesh_cube.faces;
        for (j = 0; j < FACES; j++, f++)
            if (faces_eye(s, f, eye) && render_face(f->v))
                render_paint(shade_colour(colour, face_lights[j]));
    }
}

static Err collision_frame(const Pad *pad)
{
    int axes[3][3];
    int eye[3];
    u32 now;
    Err err;
    int steps;
    int dropped;

    err = clock_read(&now);
    if (err < 0)
        return err;
    steps = ticks_step(&ticks, (unsigned int)now);
    walker_step(&walker, solids, SOLIDS, pad, steps);
    if ((pad->pressed & PAD_P) && (pad->held & PAD_C)) {
        walker.yaw = (walker.yaw + ANGLE_FULL / 16) & ANGLE_MASK;
        kprintf(LOG "yaw %d\n", walker.yaw);
    } else if (pad->pressed & PAD_P) {
        kprintf(LOG "left %d %d %d\n", walker.pos[0] >> 16,
                walker.pos[1] >> 16, walker.pos[2] >> 16);
        walker_init(&walker, start_pos);
    }
    if (pad->pressed & PAD_X)
        frame_time_toggle();

    err = display_clear(SKY);
    if (err < 0)
        return err;
    walker_eye(&walker, eye);
    rotate_axes(axes, walker.yaw, walker.pitch);
    render_begin(eye, axes);
    draw_walls();
    draw_floor();
    draw_boxes(eye);
    err = render_end(&dropped);
    if (err < 0)
        return err;
    if (dropped > 0 && !was_dropped) {
        was_dropped = 1;
        kprintf(LOG "no room for %d cels\n", dropped);
    }
    return frame_time_draw(now, steps);
}

static void collision_close(void)
{
    render_close();
}

const Experiment collision_3d = {
    "3D collision", collision_open, collision_frame, collision_close
};
