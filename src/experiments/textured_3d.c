/* A brick yard with a paved floor and crates, and the same camera as the
 * flat-shaded experiment.
 *
 * The cel engine can't correct perspective: a picture on a slanted face
 * bends, the more so close up. So near faces are split into smaller ones. P
 * turns the splitting off and on, to show what it does; with C, it turns the
 * camera a sixteenth of a circle. X: show or hide the time that a frame takes.
 * The rest is in core/camera.h. */
#include "experiments/experiment.h"

#include "mem.h"
#include "operror.h"

#include "core/camera.h"
#include "core/fix.h"
#include "core/mesh.h"
#include "core/rotate.h"
#include "core/shade.h"
#include "core/texture.h"
#include "core/ticks.h"
#include "experiments/frame_time.h"
#include "platform/clock.h"
#include "platform/display.h"
#include "platform/log.h"
#include "platform/render3d.h"

#define MAX_CELS 256
#define SKY      RGB15(12, 18, 27)

#define TILES     6 /* along each side of the floor, and of each wall */
#define TILE_SIZE FIX(11)
#define HALF      (TILES / 2 * TILE_SIZE)
#define ROUND     (4 * TILES)     /* wall faces */

#define CUBE_FACES 6

/* The eye keeps this far from the floor and the walls. Nearer, many more
 * pieces would reach past the eye, and those take the most cels. */
#define CLEAR FIX(3)
#define REACH (HALF - CLEAR)

typedef struct Crate {
    int pos[3];
    int yaw;
} Crate;

/* None may touch another, or the painter's order would show. */
static const Crate crates[] = {
    { { FIX(-9), FIX(2), FIX(-6) }, 200 },
    { { FIX(8), FIX(2), FIX(-2) }, 3700 },
    { { FIX(-3), FIX(2), FIX(9) }, 500 },
    { { FIX(27), FIX(2), FIX(27) }, 160 }, /* where the camera stops */
    { { FIX(-18), FIX(2), FIX(17) }, 850 },
    { { FIX(3), FIX(2), FIX(24) }, 300 }
};

#define CRATES ((int)(sizeof(crates) / sizeof(crates[0])))

enum { BRICK, PAVING, CRATE, TEXTURES };

/* Up, to the left and towards where the camera starts: (-2, 6, -3) / 7. */
static const int to_light[3] = { -18725, 56174, -28087 };
static const int origin[3] = { 0, 0, 0 };

/* Into the yard from the far, right, near and left walls. */
static const int wall_normals[4][3] = {
    { 0, 0, -FIX_ONE }, { -FIX_ONE, 0, 0 },
    { 0, 0, FIX_ONE }, { FIX_ONE, 0, 0 }
};

static Texture *textures; /* TEXTURES of them */
static int floor_points[(TILES + 1) * (TILES + 1)][3];
static int wall_points[2 * ROUND][3]; /* the top ones, then the bottom ones */
static int floor_shade;
static int wall_shades[4];
static int crate_axes[CRATES][3][3];
static int crate_shades[CRATES][CUBE_FACES];
static Camera camera;
static Ticks ticks;
static int splitting;
static int was_dropped;

static s32 textures_size(void)
{
    return (s32)(TEXTURES * sizeof(Texture));
}

/* Clockwise from above, so that each wall runs left to right as seen from
 * inside. */
static void make_walls(void)
{
    int i;
    int along;
    int x;
    int z;

    for (i = 0; i < ROUND; i++) {
        along = i % TILES * TILE_SIZE - HALF;
        switch (i / TILES) {
        case 0:
            x = along;
            z = HALF;
            break;
        case 1:
            x = HALF;
            z = -along;
            break;
        case 2:
            x = -along;
            z = -HALF;
            break;
        default:
            x = -HALF;
            z = along;
            break;
        }
        wall_points[i][0] = wall_points[ROUND + i][0] = x;
        wall_points[i][1] = TILE_SIZE;
        wall_points[ROUND + i][1] = 0;
        wall_points[i][2] = wall_points[ROUND + i][2] = z;
    }
    for (i = 0; i < 4; i++)
        wall_shades[i] = shade_eighths(shade_light(wall_normals[i],
                                                   to_light));
}

static void make_floor(void)
{
    static const int up[3] = { 0, FIX_ONE, 0 };
    int i;
    int j;
    int n = 0;

    for (i = 0; i <= TILES; i++)
        for (j = 0; j <= TILES; j++) {
            floor_points[n][0] = j * TILE_SIZE - HALF;
            floor_points[n][1] = 0;
            floor_points[n][2] = HALF - i * TILE_SIZE;
            n++;
        }
    floor_shade = shade_eighths(shade_light(up, to_light));
}

/* They never move, so their light is worked out once. */
static void make_crates(void)
{
    int light[3];
    int i;
    int j;

    for (i = 0; i < CRATES; i++) {
        rotate_axes(crate_axes[i], crates[i].yaw, 0);
        for (j = 0; j < 3; j++)
            light[j] = fix_unit_dot(to_light, crate_axes[i][j]);
        for (j = 0; j < CUBE_FACES; j++)
            crate_shades[i][j] = shade_eighths(
                shade_light(mesh_cube.faces[j].normal, light));
    }
}

static Err textured_open(void)
{
    u32 now;
    Err err;

    err = clock_read(&now);
    if (err < 0)
        return err;
    err = render_open(MAX_CELS);
    if (err < 0)
        return err;
    textures = (Texture *)AllocMem(textures_size(), MEMTYPE_CEL);
    if (textures == NULL) {
        render_close();
        return NOMEM;
    }
    texture_brick(&textures[BRICK]);
    texture_paving(&textures[PAVING]);
    texture_crate(&textures[CRATE]);
    make_floor();
    make_walls();
    make_crates();
    camera_init(&camera, REACH, CLEAR);
    err = clock_read(&now); /* the textures took a while */
    if (err < 0) {
        FreeMem(textures, textures_size());
        render_close();
        return err;
    }
    ticks_init(&ticks, (unsigned int)now);
    frame_time_open();
    splitting = 1;
    was_dropped = 0;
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
            render_textured(c, &textures[PAVING], floor_shade);
        }
}

static void draw_walls(void)
{
    unsigned char c[4];
    int i;
    int next;

    render_points(wall_points, 2 * ROUND, origin, NULL);
    for (i = 0; i < ROUND; i++) {
        next = i + 1 < ROUND ? i + 1 : 0;
        c[0] = (unsigned char)i;
        c[1] = (unsigned char)next;
        c[2] = (unsigned char)(ROUND + next);
        c[3] = (unsigned char)(ROUND + i);
        render_textured(c, &textures[BRICK], wall_shades[i / TILES]);
    }
}

static void draw_crates(void)
{
    int seen[CRATES];
    int depths[CRATES];
    int count = 0;
    int depth;
    int i;
    int j;
    int n;

    for (i = 0; i < CRATES; i++) {
        if (!render_sees(crates[i].pos, mesh_cube.radius, &depth))
            continue;
        for (j = count; j > 0 && depths[j - 1] < depth; j--) {
            depths[j] = depths[j - 1];
            seen[j] = seen[j - 1];
        }
        depths[j] = depth;
        seen[j] = i;
        count++;
    }
    for (i = 0; i < count; i++) {
        n = seen[i];
        render_points(mesh_cube.verts, mesh_cube.vert_count, crates[n].pos,
                      crate_axes[n]);
        for (j = 0; j < CUBE_FACES; j++)
            render_textured(mesh_cube.faces[j].v, &textures[CRATE],
                            crate_shades[n][j]);
    }
}

static Err textured_frame(const Pad *pad)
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
        camera.yaw = (camera.yaw + ANGLE_FULL / 16) & ANGLE_MASK;
        kprintf(LOG "yaw %d\n", camera.yaw);
    } else if (pad->pressed & PAD_P) {
        splitting = !splitting;
        kprintf(LOG "splitting %d\n", splitting);
        kprintf(LOG "camera %d %d %d\n", camera.pos[0] >> 16,
                camera.pos[1] >> 16, camera.pos[2] >> 16);
    }
    if (pad->pressed & PAD_X)
        frame_time_toggle();

    err = display_clear(SKY);
    if (err < 0)
        return err;
    rotate_axes(axes, camera.yaw, camera.pitch);
    render_begin(camera.pos, axes);
    render_split(splitting);
    /* From inside the yard, its floor and walls never hide each other, and
     * the crates stand in front of both. */
    draw_floor();
    draw_walls();
    draw_crates();
    err = render_end(&dropped);
    if (err < 0)
        return err;
    if (dropped > 0 && !was_dropped) {
        was_dropped = 1;
        kprintf(LOG "no room for %d cels\n", dropped);
    }
    return frame_time_draw(now, steps);
}

static void textured_close(void)
{
    FreeMem(textures, textures_size());
    render_close();
}

const Experiment textured_3d = {
    "Textured 3D", textured_open, textured_frame, textured_close
};
