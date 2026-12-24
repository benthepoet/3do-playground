#include "platform/render3d.h"

#include "celutils.h"
#include "graphics.h"
#include "mem.h"
#include "operamath.h"
#include "operror.h"
#include "string.h"

#include "core/fix.h"
#include "core/fog.h"
#include "core/shade.h"
#include "core/texture.h"
#include "core/view.h"
#include "platform/display.h"
#include "platform/log.h"
#include "platform/points.h"

#if RENDER_MAX_POINTS > POINTS_MOST
#error points.c and points.s take fewer points
#endif

#define PIXEL_WORDS 2 /* a cel's row is never shorter */
#define PIXC_AS_IS  0x1F001F00

/* A face is split until it hardly bends, is small on the screen, or shows
 * SMALLEST pixels of its picture each way. One that reaches past the near
 * plane or the guard is split further, down to SMALLEST_CUT. What still does
 * is drawn in one colour, which can be cut: that of the same place in a
 * smaller size of the picture. */
#define STEEP_PIXELS 64
#define SMALLEST     8
#define SMALLEST_BENT 16 /* for a cell of a grid: there are many more */
#define SMALLEST_CUT 4
#define CUT_LEVEL    2 /* the size with one pixel for SMALLEST_CUT */

/* A cell of a grid is drawn from this size of its picture. Few cells are small
 * enough for the next. */
#define GRID_LEVEL 1
#define GRID_BITS  (TEXTURE_BITS - GRID_LEVEL)

/* Pixels that a cell with a picture reaches over its neighbours: more to the
 * right and down, where the engine leaves off a little early. */
#define GRID_MORE 2
#define GRID_LESS 1

static CCB *cels;
static u32 *cel_pixels; /* PIXEL_WORDS for each cel */
static int cel_max;
static int cel_count;
static int cel_dropped;
static int cel_unpainted; /* the first one of the last face */

/* What differs between a cel of one colour and one with a picture. */
static u32 flat_flags;
static u32 flat_pre0;
static u32 flat_pre1;
static u32 picture_flags;
static u32 picture_pre0;
static u32 picture_pre1;
/* For a whole picture, by its size and by its shade. */
static u32 whole_pre0[TEXTURE_LEVELS];
static u32 whole_pre1[TEXTURE_LEVELS];
static u32 shade_pixc[9];
static const unsigned short *palette; /* the one that the list last loads */
static int split_steep;
static int fog_end; /* 0 without fog */
static int fog_nearer; /* than FOG_END */

static const Texture *face_texture; /* the face being added */
static const unsigned short *face_colours; /* its palette */
static int face_level; /* of fog */
static int face_shade;
static int face_bends; /* its corners needn't lie in one plane */

static int eye_pos[3];
static int eye_axes[3][3];
static mat33f16 view; /* v * view turns the world to view space */

/* The points of the last render_points. */
static vec3f16 placed[RENDER_MAX_POINTS];    /* before turning */
static vec3f16 projected[RENDER_MAX_POINTS]; /* x and y in pixels, 16.16 */
static vec3f16 turned[RENDER_MAX_POINTS];    /* only when needed */
static int screen_x[RENDER_MAX_POINTS];
static int screen_y[RENDER_MAX_POINTS];
static unsigned char good[RENDER_MAX_POINTS]; /* in front, near the screen:
                                               * only if not all_good */
static unsigned char outside[RENDER_MAX_POINTS]; /* OUT_ bits */
static int all_good;
static int all_ahead; /* none is nearer than the near plane */
static int have_turned;
static mat33f16 turn;       /* object, then view */
static mat33f16 *placed_by; /* what the last points went through */
static int placed_count;

static s32 cels_size(void)
{
    return (s32)cel_max * (s32)sizeof(CCB);
}

static s32 pixels_size(void)
{
    return (s32)cel_max * (s32)(PIXEL_WORDS * sizeof(u32));
}

static int dot(const int a[3], const int b[3])
{
    return fix_mul(a[0], b[0]) + fix_mul(a[1], b[1]) + fix_mul(a[2], b[2]);
}

static u32 size_pre0(int high)
{
    return picture_pre0 | ((u32)high - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT;
}

/* stride is the words in a row. */
static u32 size_pre1(int wide, int stride)
{
    return picture_pre1
           | ((u32)stride - PRE1_WOFFSET_PREFETCH) << PRE1_WOFFSET8_SHIFT
           | ((u32)wide - PRE1_TLHPCNT_PREFETCH);
}

/* The picture times shade / 8, the same for both of a pixel's modes. */
static u32 pixc_of(int shade)
{
    u32 half = ((u32)shade - 1) << 10 | 0x300;

    return half << 16 | half;
}

Err render_open(int max_cels)
{
    CCB *first;
    CCB *picture;
    Err err;
    int i;

    err = OpenMathFolio();
    if (err < 0)
        return err;
    cel_max = max_cels;
    cels = (CCB *)AllocMem(cels_size(), MEMTYPE_CEL);
    cel_pixels = (u32 *)AllocMem(pixels_size(), MEMTYPE_CEL);
    first = CreateCel(1, 1, 16, CREATECEL_UNCODED, NULL);
    picture = CreateCel(8, 8, 4, CREATECEL_CODED, NULL);
    if (cels == NULL || cel_pixels == NULL || first == NULL
        || picture == NULL) {
        if (picture != NULL)
            DeleteCel(picture);
        if (first != NULL)
            DeleteCel(first);
        render_close();
        return NOMEM;
    }
    /* BGND: a face shaded down to black is drawn, not see-through.
     * place_cel culls, so the engine needn't. */
    flat_flags = (first->ccb_Flags | CCB_BGND | CCB_SPABS | CCB_NPABS)
                 & ~CCB_LAST;
    flat_pre0 = first->ccb_PRE0;
    flat_pre1 = first->ccb_PRE1;
    for (i = 0; i < max_cels; i++) {
        memcpy(&cels[i], first, sizeof(CCB));
        cels[i].ccb_SourcePtr = (CelData *)&cel_pixels[i * PIXEL_WORDS];
        cels[i].ccb_Flags = flat_flags;
        cels[i].ccb_PIXC = PIXC_AS_IS;
        cels[i].ccb_NextPtr = i + 1 < max_cels ? &cels[i + 1] : NULL;
        cel_pixels[i * PIXEL_WORDS + 1] = 0;
    }
    DeleteCel(first);
    picture_flags = (picture->ccb_Flags | CCB_SPABS | CCB_NPABS | CCB_PPABS)
                    & ~(CCB_LAST | CCB_LDPLUT);
    picture_pre0 = picture->ccb_PRE0 & ~PRE0_VCNT_MASK;
    picture_pre1 = picture->ccb_PRE1
                   & ~(PRE1_WOFFSET8_MASK | PRE1_WOFFSET10_MASK
                       | PRE1_TLHPCNT_MASK);
    DeleteCel(picture);
    for (i = 0; i < TEXTURE_LEVELS; i++) {
        whole_pre0[i] = size_pre0(TEXTURE_SIZE >> i);
        whole_pre1[i] = size_pre1(TEXTURE_SIZE >> i, texture_stride(i));
    }
    for (i = 1; i <= 8; i++)
        shade_pixc[i] = pixc_of(i);
    return 0;
}

void render_close(void)
{
    if (cel_pixels != NULL)
        FreeMem(cel_pixels, pixels_size());
    if (cels != NULL)
        FreeMem(cels, cels_size());
    cel_pixels = NULL;
    cels = NULL;
    CloseMathFolio();
}

void render_begin(const int eye[3], int axes[3][3])
{
    int i;
    int j;

    for (i = 0; i < 3; i++) {
        eye_pos[i] = eye[i];
        for (j = 0; j < 3; j++) {
            eye_axes[i][j] = axes[i][j];
            view[j][i] = axes[i][j]; /* the inverse of a turn */
        }
    }
    cel_count = 0;
    cel_unpainted = 0;
    cel_dropped = 0;
    palette = NULL;
    split_steep = 1;
    fog_end = 0;
}

void render_fog(int end)
{
    fog_end = end;
    fog_nearer = FOG_END - end;
}

void render_split(int for_perspective)
{
    split_steep = for_perspective;
}

int render_sees(const int pos[3], int radius, int *depth)
{
    int d[3];
    int p[3];
    int i;

    for (i = 0; i < 3; i++)
        d[i] = pos[i] - eye_pos[i];
    for (i = 0; i < 3; i++)
        p[i] = dot(d, eye_axes[i]);
    *depth = p[2];
    return view_ball(p[0], p[1], p[2], radius);
}

/* The points in view space. Few objects need them. */
static void need_turned(void)
{
    if (have_turned)
        return;
    MulManyVec3Mat33_F16(turned, placed, *placed_by, placed_count);
    have_turned = 1;
}

/* The matrix call checks nothing. Behind the eye its x and y mean nothing. In
 * front they can't have wrapped: that takes |x| over 163 at the near plane,
 * and points are within 120. Sets all_good and all_ahead, and returns the OUT_
 * bits that all of the points in front share. good is filled in only if some
 * point isn't, and outside is left to fill in for those behind. */
static int find_pixels(int count)
{
    int done = 0;
    int shared = 0xFF;
    int n;

    all_good = 1;
    all_ahead = 1;
    for (;;) {
        n = points_pixels(projected[done], &screen_x[done], &screen_y[done],
                          count - done, &outside[done]);
#ifdef DEBUG
        points_check_pixels(n, projected[done], &screen_x[done],
                            &screen_y[done], count - done, &outside[done]);
#endif
        shared &= n >> 8;
        done += n & 0xFF;
        if (done == count)
            return shared;
        /* It stopped at one that isn't good. */
        if (all_good) {
            memset(good, 1, (size_t)count);
            all_good = 0;
        }
        good[done] = 0;
        if (projected[done][2] >= VIEW_NEAR) {
            n = view_pixel_outside(
                SCREEN_W / 2 + (int)(projected[done][0] >> 16),
                SCREEN_H / 2 - (int)(projected[done][1] >> 16));
            outside[done] = (unsigned char)n;
            shared &= n;
        } else {
            all_ahead = 0;
        }
        if (++done == count)
            return shared;
    }
}

#ifdef DEBUG
#define UNSET 0xEE

/* Log it if not every point has its OUT_ bits, or shared isn't what all of them
 * have. A scenario fails on a line that it doesn't expect. */
static void check_outside(int count, int shared)
{
    int all = 0xFF;
    int i;
    int want;

    for (i = 0; i < count; i++) {
        all &= outside[i];
        if (projected[i][2] >= VIEW_NEAR)
            want = view_pixel_outside(
                SCREEN_W / 2 + (int)(projected[i][0] >> 16),
                SCREEN_H / 2 - (int)(projected[i][1] >> 16));
        else
            want = view_outside((int)turned[i][0], (int)turned[i][1],
                                (int)turned[i][2]);
        if (outside[i] != want) {
            kprintf(LOG "point %d is outside by %x, not %x\n", i, outside[i],
                    want);
            return;
        }
    }
    if (all != shared)
        kprintf(LOG "points share %x, not %x\n", shared, all);
}
#endif

int render_points(const int (*points)[3], int count, const int pos[3],
                  int axes[3][3])
{
    mmv3m33d job;
    mat33f16 object;
    int d[3];
    int o[3];
    int shared;
    int i;
    int j;

    /* The matrix call runs on through memory if it is given a count of 0. */
    if (count < 1 || count > RENDER_MAX_POINTS)
        check(BADSIZE, "render_points count");

    /* p * axes + d = (p + o) * axes, where o is d turned back. So one matrix
     * call can turn, move and project. */
    for (i = 0; i < 3; i++)
        d[i] = pos[i] - eye_pos[i];
    if (axes == NULL) {
        for (i = 0; i < 3; i++)
            o[i] = d[i];
        job.mat = &view;
    } else {
        for (i = 0; i < 3; i++) {
            o[i] = dot(d, axes[i]);
            for (j = 0; j < 3; j++)
                object[i][j] = axes[i][j];
        }
        MulMat33Mat33_F16(turn, object, view);
        job.mat = &turn;
    }
    points_place(placed[0], points[0], count, o);
#ifdef DEBUG
    points_check_place(placed[0], points[0], count, o);
#endif
    placed_by = job.mat;
    placed_count = count;
    have_turned = 0;
    job.dest = projected;
    job.src = placed;
    job.n = FIX(VIEW_DIST);
    job.count = count;
    MulManyVec3Mat33DivZ_F16(&job);

#ifdef DEBUG
    memset(outside, UNSET, sizeof(outside));
#endif
    shared = find_pixels(count);
    if (all_ahead) {
#ifdef DEBUG
        if (!all_good) /* or points_check_pixels has seen them all */
            check_outside(count, shared);
#endif
        return shared == 0;
    }
    need_turned();
    for (i = 0; i < count; i++)
        if (projected[i][2] < VIEW_NEAR) {
            j = view_outside((int)turned[i][0], (int)turned[i][1],
                             (int)turned[i][2]);
            outside[i] = (unsigned char)j;
            shared &= j;
        }
#ifdef DEBUG
    check_outside(count, shared);
#endif
    return shared == 0;
}

/* The next cel, stretched over corners in pixels, each within the guard. Its
 * picture is 1 << across pixels wide and 1 << down high. NULL if there is
 * no cel left. The caller has dropped back faces. */
static CCB *place_cel(const int *x, const int *y, int across, int down)
{
    CCB *cel;

    if (cel_count == cel_max) {
        cel_dropped++;
        return NULL;
    }
    /* What FastMapCel does for a side that is a power of 2: a step is the
     * edge over the side. H is 12.20, and V and the position 16.16. */
    cel = &cels[cel_count];
    cel->ccb_XPos = (s32)x[0] << 16;
    cel->ccb_YPos = (s32)y[0] << 16;
    cel->ccb_HDX = ((s32)x[1] - x[0]) << (20 - across);
    cel->ccb_HDY = ((s32)y[1] - y[0]) << (20 - across);
    cel->ccb_VDX = ((s32)x[3] - x[0]) << (16 - down);
    cel->ccb_VDY = ((s32)y[3] - y[0]) << (16 - down);
    /* The bottom edge less the top one. The sum can pass 12.20, but adding
     * it to HDX gives the bottom edge again. */
    cel->ccb_HDDX = ((s32)x[2] - x[3] - x[1] + x[0]) << (20 - across - down);
    cel->ccb_HDDY = ((s32)y[2] - y[3] - y[1] + y[0]) << (20 - across - down);
    cel_count++;
    return cel;
}

static void make_flat(CCB *cel, u32 *pixels)
{
    cel->ccb_SourcePtr = (CelData *)pixels;
    cel->ccb_Flags = flat_flags;
    cel->ccb_PRE0 = flat_pre0;
    cel->ccb_PRE1 = flat_pre1;
    cel->ccb_PIXC = PIXC_AS_IS;
}

/* One colour, which render_paint gives it. */
static void add_quad(const int *x, const int *y)
{
    u32 *pixels = &cel_pixels[cel_count * PIXEL_WORDS];
    CCB *cel;

    if (view_area2(x, y) <= 0)
        return;
    cel = place_cel(x, y, 0, 0);
    /* It may have held a picture in an earlier frame. */
    if (cel != NULL && cel->ccb_SourcePtr != (CelData *)pixels)
        make_flat(cel, pixels);
}

/* tag is the corner's number, for those with a pixel already. */
static void add_cut_face(const ViewPoint *in)
{
    ViewPoint out[CLIP_MAX];
    int px[CLIP_MAX];
    int py[CLIP_MAX];
    int x[4];
    int y[4];
    int n;
    int i;
    int v;

    n = view_clip(out, in);
    for (i = 0; i < n; i++) {
        v = out[i].tag;
        if (v >= 0 && (all_good || good[v])) { /* the pixel that whole faces use */
            px[i] = screen_x[v];
            py[i] = screen_y[v];
        } else {
            view_project(&px[i], &py[i], &out[i]);
        }
    }
    /* A fan of quads from corner 0. */
    for (i = 1; i + 1 < n; i += 2) {
        v = i + 2 < n ? i + 2 : i + 1;
        x[0] = px[0];
        y[0] = py[0];
        x[1] = px[i];
        y[1] = py[i];
        x[2] = px[i + 1];
        y[2] = py[i + 1];
        x[3] = px[v];
        y[3] = py[v];
        add_quad(x, y);
    }
}

/* After need_turned. */
static void get_corner(ViewPoint *p, int v)
{
#ifdef DEBUG
    if (!have_turned) /* a scenario fails on a line that it doesn't expect */
        kprintf(LOG "point %d isn't turned\n", v);
#endif
    p->x = (int)turned[v][0];
    p->y = (int)turned[v][1];
    p->z = (int)turned[v][2];
    p->tag = v;
}

int render_face(const unsigned char corners[4])
{
    ViewPoint in[4];
    int x[4];
    int y[4];
    int i;
    int v;

    if (outside[corners[0]] & outside[corners[1]] & outside[corners[2]]
        & outside[corners[3]])
        return 0;
    cel_unpainted = cel_count;
    if (!all_good
        && !(good[corners[0]] && good[corners[1]] && good[corners[2]]
             && good[corners[3]])) {
        need_turned();
        for (i = 0; i < 4; i++)
            get_corner(&in[i], corners[i]);
        add_cut_face(in);
        return cel_count > cel_unpainted;
    }
    for (i = 0; i < 4; i++) {
        v = corners[i];
        x[i] = screen_x[v];
        y[i] = screen_y[v];
    }
    add_quad(x, y);
    return cel_count > cel_unpainted;
}

void render_paint(unsigned int rgb15)
{
    int i;

    for (i = cel_unpainted; i < cel_count; i++)
        cel_pixels[i * PIXEL_WORDS] = (u32)rgb15 << 16; /* the left one */
}

/* Two triangles. add_quad drops one that is turned away. */
static void add_halves(int *x, int *y)
{
    int last_x = x[3];
    int last_y = y[3];

    x[3] = x[2];
    y[3] = y[2];
    add_quad(x, y);
    x[1] = x[2];
    y[1] = y[2];
    x[2] = x[3] = last_x;
    y[2] = y[3] = last_y;
    add_quad(x, y);
}

/* What render_face, add_quad, place_cel and render_paint do, in one place: a
 * height map calls this for every cell, and those calls were the larger part
 * of its time. */
void render_grid_cell(int first, int side, unsigned int rgb15)
{
    const unsigned char *o = &outside[first];
    const unsigned char *g = &good[first];
    const int *sx = &screen_x[first];
    const int *sy = &screen_y[first];
    unsigned char corners[4];
    int x[4];
    int y[4];
    u32 *pixels;
    CCB *cel;
    s32 across_x;
    s32 across_y;
    int x0;
    int y0;
    int x1;
    int y1;
    int x2;
    int y2;
    int x3;
    int y3;

    if (o[0] & o[1] & o[side] & o[side + 1])
        return;
    if (!all_good && !(g[0] && g[1] && g[side] && g[side + 1])) {
        corners[0] = (unsigned char)(first + side);
        corners[1] = (unsigned char)(first + side + 1);
        corners[2] = (unsigned char)(first + 1);
        corners[3] = (unsigned char)first;
        if (render_face(corners)) /* cutting it culls its parts one by one */
            render_paint(rgb15);
        return;
    }
    x3 = sx[0];
    x2 = sx[1];
    x0 = sx[side];
    x1 = sx[side + 1];
    y3 = sy[0];
    y2 = sy[1];
    y0 = sy[side];
    y1 = sy[side + 1];
    if ((x2 - x0) * (y3 - y1) <= (x3 - x1) * (y2 - y0)) {
        x[0] = x0;
        x[1] = x1;
        x[2] = x2;
        x[3] = x3;
        y[0] = y0;
        y[1] = y1;
        y[2] = y2;
        y[3] = y3;
        if (view_halves_away(x, y))
            return;
        cel_unpainted = cel_count;
        add_halves(x, y);
        render_paint(rgb15);
        return;
    }
    if (cel_count == cel_max) {
        cel_dropped++;
        return;
    }
    cel = &cels[cel_count];
    pixels = &cel_pixels[cel_count * PIXEL_WORDS];
    cel_count++;
    across_x = (s32)x1 - x0;
    across_y = (s32)y1 - y0;
    cel->ccb_XPos = (s32)x0 << 16;
    cel->ccb_YPos = (s32)y0 << 16;
    cel->ccb_HDX = across_x << 20;
    cel->ccb_HDY = across_y << 20;
    cel->ccb_VDX = ((s32)x3 - x0) << 16;
    cel->ccb_VDY = ((s32)y3 - y0) << 16;
    cel->ccb_HDDX = ((s32)x2 - x3 - across_x) << 20;
    cel->ccb_HDDY = ((s32)y2 - y3 - across_y) << 20;
    pixels[0] = (u32)rgb15 << 16;
    if (cel->ccb_SourcePtr != (CelData *)pixels)
        make_flat(cel, pixels);
}

int render_band(int top, int bottom)
{
    int x[4];
    int y[4];

    if (top < 0)
        top = 0;
    if (bottom > SCREEN_H)
        bottom = SCREEN_H;
    if (top >= bottom)
        return 0;
    x[0] = x[3] = 0;
    x[1] = x[2] = SCREEN_W;
    y[0] = y[1] = top;
    y[2] = y[3] = bottom;
    cel_unpainted = cel_count;
    add_quad(x, y);
    return cel_count > cel_unpainted;
}

/* The greatest distance between any two. */
static int spread(int a, int b, int c, int d)
{
    int lo = a;
    int hi = a;

    if (b < lo)
        lo = b;
    if (b > hi)
        hi = b;
    if (c < lo)
        lo = c;
    if (c > hi)
        hi = c;
    if (d < lo)
        lo = d;
    if (d > hi)
        hi = d;
    return hi - lo;
}

static int is_large(const int *x, const int *y)
{
    return spread(x[0], x[1], x[2], x[3]) > STEEP_PIXELS
           || spread(y[0], y[1], y[2], y[3]) > STEEP_PIXELS;
}

static int log2_side(int side) /* a power of 2 */
{
    int n = 0;

    while (side > 1) {
        side >>= 1;
        n++;
    }
    return n;
}

/* What the face being added looks like. Inline, for the sake of the cells
 * without fog. */
static __inline void set_face(const Texture *texture, int shade, int bends)
{
    face_texture = texture;
    face_bends = bends;
    face_shade = shade;
    face_colours = texture->colours;
}

/* After set_face, how it looks from z away in the fog. */
static void fade_face(s32 z)
{
    face_level = fog_level((int)z + fog_nearer);
    face_shade = fog_shade(face_shade, face_level);
    face_colours = face_texture->faded[face_level];
}

unsigned int render_faded(int point, unsigned int rgb15)
{
    if (!fog_end)
        return rgb15;
    return fog_colour(rgb15, fog_level((int)projected[point][2]
                                       + fog_nearer));
}

/* The engine keeps the last palette that it loaded. */
static void use_palette(CCB *cel)
{
    const unsigned short *colours = face_colours;

    cel->ccb_Flags = picture_flags;
    if (colours == palette)
        return;
    cel->ccb_Flags |= CCB_LDPLUT;
    cel->ccb_PLUTPtr = (void *)colours;
    palette = colours;
}

static __inline int size_of(int distance)
{
    return distance < 0 ? -distance : distance;
}

/* One direction of two opposite corners' move. */
static __inline void grid_reach(int way, int other, int *corner, int *opposite)
{
    *corner = 0;
    *opposite = 0;
    if (size_of(way) * 2 < size_of(other))
        return;
    if (way > 0) {
        *corner = GRID_MORE;
        *opposite = -GRID_LESS;
    } else if (way < 0) {
        *corner = -GRID_LESS;
        *opposite = GRID_MORE;
    }
}

/* What view_widen does, for a piece of a cell. */
static int grid_widen(int *x, int *y)
{
    int over_x[4];
    int over_y[4];
    int i;

    if (view_area2(x, y) <= 0)
        return 0;
    grid_reach(y[2] - y[0], x[2] - x[0], &over_x[1], &over_x[3]);
    grid_reach(x[0] - x[2], y[2] - y[0], &over_y[1], &over_y[3]);
    grid_reach(y[3] - y[1], x[3] - x[1], &over_x[2], &over_x[0]);
    grid_reach(x[1] - x[3], y[3] - y[1], &over_y[2], &over_y[0]);
    for (i = 0; i < 4; i++) {
        x[i] += over_x[i];
        y[i] += over_y[i];
    }
    return 1;
}

/* A piece of the picture that starts at column u and row v of its largest
 * size, and is w by h pixels there. */
static void add_picture(int *x, int *y, int u, int v, int w, int h)
{
    const Texture *t = face_texture;
    CCB *cel;
    int level = 0;
    int stride;
    int wide;
    int high;

    /* The smallest picture that isn't stretched much. */
    wide = spread(x[0], x[1], x[2], x[3]);
    high = spread(y[0], y[1], y[2], y[3]);
    while (level < TEXTURE_LEVELS - 1 && w > 8 && h > 8
           && ((face_bends && level < GRID_LEVEL)
               || (wide <= w * 3 / 4 && high <= h * 3 / 4))) {
        level++;
        w >>= 1;
        h >>= 1;
        u >>= 1;
        v >>= 1;
    }
    if (!(face_bends ? grid_widen(x, y) : view_widen(x, y)))
        return;
    cel = place_cel(x, y, log2_side(w), log2_side(h));
    if (cel == NULL)
        return;
    if (u & 4)
        level = TEXTURE_MOVED; /* only pieces 4 wide, at the largest size */
    stride = texture_stride(level);
    cel->ccb_SourcePtr = (CelData *)&t->words[texture_start(level)
                                              + v * stride + (u >> 3)];
    cel->ccb_PRE0 = size_pre0(h);
    cel->ccb_PRE1 = size_pre1(w, stride);
    cel->ccb_PIXC = pixc_of(face_shade);
    use_palette(cel);
}

#define UNKNOWN (-1)

/* A corner of a piece. */
typedef struct Corner {
    ViewPoint p;
    int x, y; /* in pixels, if good */
    int good; /* or UNKNOWN: a division that may not be needed */
    int outside;
} Corner;

/* The same for both faces on an edge, whichever way round they have it. */
static void halfway(Corner *m, const Corner *a, const Corner *b)
{
    m->p.x = (a->p.x >> 1) + (b->p.x >> 1);
    m->p.y = (a->p.y >> 1) + (b->p.y >> 1);
    m->p.z = (a->p.z >> 1) + (b->p.z >> 1);
    m->p.tag = -1;
    m->outside = view_outside(m->p.x, m->p.y, m->p.z);
    m->good = UNKNOWN;
}

static int find_pixel(Corner *m)
{
    int z = m->p.z;

    if (m->good != UNKNOWN)
        return m->good;
    m->good = 0;
    if (z < VIEW_NEAR || m->p.x > z * VIEW_GUARD || m->p.x < -z * VIEW_GUARD
        || m->p.y > z * VIEW_GUARD || m->p.y < -z * VIEW_GUARD)
        return 0;
    m->good = 1;
    view_project(&m->x, &m->y, &m->p);
    return 1;
}

static int gap(int a, int b)
{
    return a > b ? a - b : b - a;
}

/* Which way to cut a face in two so that its picture bends less: SPLIT_U
 * across the picture, SPLIT_V down it, or 0 if it hardly bends. It bends
 * along a direction in which the far end is over 1.75 times as far away as the
 * near one, or twice for a cell of a grid. The arguments are its corners' z. */
#define SPLIT_U 1
#define SPLIT_V 2
static int steep_way(int a, int b, int c, int d)
{
    int along_u = gap(a, b) + gap(d, c);
    int along_v = gap(a, d) + gap(b, c);
    int near_z = a;

    if (b < near_z)
        near_z = b;
    if (c < near_z)
        near_z = c;
    if (d < near_z)
        near_z = d;
    near_z += face_bends ? near_z : near_z >> 1; /* the sums count two edges */
    if (along_u <= near_z && along_v <= near_z)
        return 0;
    return along_u > along_v ? SPLIT_U : SPLIT_V;
}

static void add_piece(Corner *a, Corner *b, Corner *c, Corner *d,
                      int u, int v, int w, int h)
{
    ViewPoint in[4];
    Corner m;
    Corner n;
    int x[4];
    int y[4];
    int good;
    int way = 0;
    int smallest = face_bends ? SMALLEST_BENT : SMALLEST;
    int i;

    if (a->outside & b->outside & c->outside & d->outside)
        return;
    good = find_pixel(a) && find_pixel(b) && find_pixel(c) && find_pixel(d);
    if (good) {
        x[0] = a->x;
        y[0] = a->y;
        x[1] = b->x;
        y[1] = b->y;
        x[2] = c->x;
        y[2] = c->y;
        x[3] = d->x;
        y[3] = d->y;
        if (split_steep && is_large(x, y))
            way = steep_way(a->p.z, b->p.z, c->p.z, d->p.z);
    } else {
        smallest = SMALLEST_CUT;
        way = steep_way(a->p.z, b->p.z, c->p.z, d->p.z);
        if (way == 0 || (way == SPLIT_U ? w : h) == smallest)
            way = w > h ? SPLIT_U : SPLIT_V;
    }
    if (way == SPLIT_U && w > smallest) {
        w >>= 1;
        halfway(&m, a, b);
        halfway(&n, d, c);
        add_piece(a, &m, &n, d, u, v, w, h);
        add_piece(&m, b, c, &n, u + w, v, w, h);
        return;
    }
    if (way == SPLIT_V && h > smallest) {
        h >>= 1;
        halfway(&m, a, d);
        halfway(&n, b, c);
        add_piece(a, b, &n, &m, u, v, w, h);
        add_piece(&m, &n, c, d, u, v + h, w, h);
        return;
    }
    if (good) {
        add_picture(x, y, u, v, w, h);
        return;
    }
    i = face_colours[texture_pixel(face_texture, CUT_LEVEL, u >> CUT_LEVEL,
                                   v >> CUT_LEVEL)];
    if (i == 0) /* see-through */
        return;
    memcpy(&in[0], &a->p, sizeof(ViewPoint));
    memcpy(&in[1], &b->p, sizeof(ViewPoint));
    memcpy(&in[2], &c->p, sizeof(ViewPoint));
    memcpy(&in[3], &d->p, sizeof(ViewPoint));
    cel_unpainted = cel_count;
    add_cut_face(in);
    if (cel_count > cel_unpainted)
        render_paint(shade_colour((unsigned int)i,
                                  face_shade * (FIX_ONE / 8)));
}

void render_textured(const unsigned char corners[4], const Texture *texture,
                     int shade)
{
    Corner c[4];
    int x[4];
    int y[4];
    int i;
    int v;

    if (outside[corners[0]] & outside[corners[1]] & outside[corners[2]]
        & outside[corners[3]])
        return;
    set_face(texture, shade, 0); /* no fog for these */
    if (all_good
        || (good[corners[0]] && good[corners[1]] && good[corners[2]]
            && good[corners[3]])) {
        for (i = 0; i < 4; i++) {
            v = corners[i];
            x[i] = screen_x[v];
            y[i] = screen_y[v];
        }
        if (view_area2(x, y) <= 0)
            return;
        if (!split_steep || !is_large(x, y)
            || !steep_way((int)projected[corners[0]][2],
                          (int)projected[corners[1]][2],
                          (int)projected[corners[2]][2],
                          (int)projected[corners[3]][2])) {
            add_picture(x, y, 0, 0, TEXTURE_SIZE, TEXTURE_SIZE);
            return;
        }
    }
    need_turned();
    for (i = 0; i < 4; i++) {
        v = corners[i];
        get_corner(&c[i].p, v);
        c[i].x = screen_x[v];
        c[i].y = screen_y[v];
        c[i].good = all_good || good[v];
        c[i].outside = outside[v];
    }
    /* Before the many pieces that a face past the eye may take. */
    if (view_faces_away(&c[0].p, &c[1].p, &c[3].p))
        return;
    add_piece(&c[0], &c[1], &c[2], &c[3], 0, 0, TEXTURE_SIZE, TEXTURE_SIZE);
}

/* A corner of a card. Without roll, the way to the side is the same in the
 * world and on the screen. */
static void card_corner(Corner *c, int point, int aside)
{
    get_corner(&c->p, point);
    c->p.x += aside;
    c->p.tag = -1;
    c->outside = view_outside(c->p.x, c->p.y, c->p.z);
    c->good = UNKNOWN;
}

void render_card(int top, int foot, int half, const Texture *texture,
                 int shade)
{
    Corner c[4];
    CCB *cel;
    int x[4];
    int y[4];
    int wide;
    int high;
    int level = 0;

    set_face(texture, shade, 0);
    if (fog_end) {
        if (projected[foot][2] >= fog_end)
            return;
        fade_face(projected[foot][2]);
        shade = face_shade;
    }
    if (!all_good && !(good[top] && good[foot])) {
        need_turned();
        card_corner(&c[0], top, -half);
        card_corner(&c[1], top, half);
        card_corner(&c[2], foot, half);
        card_corner(&c[3], foot, -half);
        add_piece(&c[0], &c[1], &c[2], &c[3], 0, 0, TEXTURE_SIZE,
                  TEXTURE_SIZE);
        return;
    }
    if (outside[top] & outside[foot] & (OUT_TOP | OUT_BOTTOM))
        return;
    wide = half * VIEW_DIST / (int)projected[top][2];
    x[0] = screen_x[top] - wide;
    x[1] = screen_x[top] + wide;
    wide = half * VIEW_DIST / (int)projected[foot][2];
    x[2] = screen_x[foot] + wide;
    x[3] = screen_x[foot] - wide;
    if ((x[1] < 0 && x[2] < 0) || (x[0] >= SCREEN_W && x[3] >= SCREEN_W))
        return;
    y[0] = y[1] = screen_y[top];
    y[2] = y[3] = screen_y[foot];
    if (view_area2(x, y) <= 0) /* straight below the eye */
        return;
    wide = x[2] - x[3];
    if (x[1] - x[0] > wide)
        wide = x[1] - x[0];
    high = y[2] - y[0];
    while (level < TEXTURE_LEVELS - 1
           && wide <= (TEXTURE_SIZE >> level) * 3 / 4
           && high <= (TEXTURE_SIZE >> level) * 3 / 4)
        level++;
    cel = place_cel(x, y, TEXTURE_BITS - level, TEXTURE_BITS - level);
    if (cel == NULL)
        return;
    cel->ccb_SourcePtr = (CelData *)&texture->words[texture_start(level)];
    cel->ccb_PRE0 = whole_pre0[level];
    cel->ccb_PRE1 = whole_pre1[level];
    cel->ccb_PIXC = shade_pixc[shade];
    use_palette(cel);
}

/* On the screen, a cell about this thin is drawn plain. It is on the crest of
 * a hill, where part of a cell that bends may be turned away. The picture would
 * leave that part out, and what is behind the hill would show between it and
 * the next cell. */
#define THIN_PIXELS 4

/* A cell without its picture. */
static void add_plain(int first, int side, unsigned int rgb15)
{
    if (fog_end)
        rgb15 = fog_colour(rgb15, face_level);
    render_grid_cell(first, side, rgb15);
}

/* A cell that reaches past the eye, or is near enough to bend. */
static void add_grid_pieces(int first, int side, unsigned int rgb15)
{
    Corner c[4];
    int away = 0;
    int i;
    int v;

    need_turned();
    for (i = 0; i < 4; i++) {
        v = first + (i < 2 ? side : 0) + (i == 1 || i == 2 ? 1 : 0);
        get_corner(&c[i].p, v);
        c[i].x = screen_x[v];
        c[i].y = screen_y[v];
        c[i].good = all_good || good[v];
        c[i].outside = outside[v];
    }
    /* By each corner in turn, as a cell bends. If they don't agree, it is a
     * sliver on a crest: see THIN_PIXELS. */
    for (i = 0; i < 4; i++)
        away += view_faces_away(&c[i].p, &c[(i + 1) & 3].p, &c[(i + 3) & 3].p);
    if (away == 4)
        return;
    if (away > 0) {
        add_plain(first, side, rgb15);
        return;
    }
    add_piece(&c[0], &c[1], &c[2], &c[3], 0, 0, TEXTURE_SIZE, TEXTURE_SIZE);
}

/* Most cells take the path to the end, in one place for the same reason as
 * render_grid_cell. */
void render_grid_picture(int first, int side, const Texture *texture,
                         int shade, unsigned int rgb15)
{
    const unsigned char *o = &outside[first];
    const unsigned char *g = &good[first];
    const int *sx = &screen_x[first];
    const int *sy = &screen_y[first];
    const s32 (*p)[3];
    CCB *cel;
    s32 x;
    s32 y;
    s32 across_x;
    s32 across_y;
    int x0;
    int y0;
    int x1;
    int y1;
    int x2;
    int y2;
    int x3;
    int y3;
    int down_x; /* from corner 0 to 2, and from 1 to 3 */
    int down_y;
    int up_x;
    int up_y;
    int wide;
    int high;
    int over_x[4];
    int over_y[4];

    if (o[0] & o[1] & o[side] & o[side + 1])
        return;
    set_face(texture, shade, 1);
    if (fog_end) {
        if (projected[first][2] >= fog_end && projected[first + 1][2] >= fog_end
            && projected[first + side][2] >= fog_end
            && projected[first + side + 1][2] >= fog_end)
            return;
        /* By its middle: a corner of a large cell is too near or too far. */
        fade_face((projected[first][2] + projected[first + side + 1][2]) >> 1);
        shade = face_shade;
    }
    if (!all_good && !(g[0] && g[1] && g[side] && g[side + 1])) {
        add_grid_pieces(first, side, rgb15);
        return;
    }
    x3 = sx[0];
    x2 = sx[1];
    x0 = sx[side];
    x1 = sx[side + 1];
    y3 = sy[0];
    y2 = sy[1];
    y0 = sy[side];
    y1 = sy[side + 1];
    down_x = x2 - x0;
    down_y = y2 - y0;
    up_x = x3 - x1;
    up_y = y3 - y1;
    /* About the size on the screen, from the diagonals. */
    wide = size_of(down_x);
    high = size_of(down_y);
    if (size_of(up_x) > wide)
        wide = size_of(up_x);
    if (size_of(up_y) > high)
        high = size_of(up_y);
    if (down_x * up_y - up_x * down_y
        <= THIN_PIXELS * (wide > high ? wide : high)) {
        over_x[0] = x0; /* as good a place as any */
        over_x[1] = x1;
        over_x[2] = x2;
        over_x[3] = x3;
        over_y[0] = y0;
        over_y[1] = y1;
        over_y[2] = y2;
        over_y[3] = y3;
        if (!view_halves_away(over_x, over_y))
            add_plain(first, side, rgb15);
        return;
    }
    if (split_steep && (wide > STEEP_PIXELS || high > STEEP_PIXELS)) {
        p = (const s32 (*)[3])&projected[first];
        if (steep_way((int)p[side][2], (int)p[side + 1][2], (int)p[1][2],
                      (int)p[0][2])) {
            add_grid_pieces(first, side, rgb15);
            return;
        }
    }
    if (cel_count == cel_max) {
        cel_dropped++;
        return;
    }
    cel = &cels[cel_count++];

    /* Move each corner out, at right angles to the diagonal between its two
     * neighbours. (Moving them all right and down, as view_widen does, moves
     * an edge that slopes that way along itself, and leaves holes.) A
     * diagonal that is nearly level or upright moves them one way only. */
    grid_reach(down_y, down_x, &over_x[1], &over_x[3]);
    grid_reach(-down_x, down_y, &over_y[1], &over_y[3]);
    grid_reach(up_y, up_x, &over_x[2], &over_x[0]);
    grid_reach(-up_x, up_y, &over_y[2], &over_y[0]);
    x = (s32)x0 + over_x[0];
    y = (s32)y0 + over_y[0];
    across_x = (s32)x1 + over_x[1] - x;
    across_y = (s32)y1 + over_y[1] - y;
    cel->ccb_XPos = x << 16;
    cel->ccb_YPos = y << 16;
    cel->ccb_HDX = across_x << (20 - GRID_BITS);
    cel->ccb_HDY = across_y << (20 - GRID_BITS);
    x = (s32)x3 + over_x[3] - x;
    y = (s32)y3 + over_y[3] - y;
    cel->ccb_VDX = x << (16 - GRID_BITS);
    cel->ccb_VDY = y << (16 - GRID_BITS);
    x = (cel->ccb_XPos >> 16) + x; /* corner 3 again */
    y = (cel->ccb_YPos >> 16) + y;
    cel->ccb_HDDX = ((s32)x2 + over_x[2] - x - across_x)
                    << (20 - 2 * GRID_BITS);
    cel->ccb_HDDY = ((s32)y2 + over_y[2] - y - across_y)
                    << (20 - 2 * GRID_BITS);
    cel->ccb_SourcePtr = (CelData *)&texture->words[texture_start(GRID_LEVEL)];
    cel->ccb_PRE0 = whole_pre0[GRID_LEVEL];
    cel->ccb_PRE1 = whole_pre1[GRID_LEVEL];
    cel->ccb_PIXC = shade_pixc[shade];
    use_palette(cel);
}

Err render_end(int *dropped)
{
    CCB *last;
    Err err;

    *dropped = cel_dropped;
    if (cel_count == 0)
        return 0;
    /* The links never change. Only the end of the list moves. */
    last = &cels[cel_count - 1];
    last->ccb_Flags |= CCB_LAST;
    err = display_draw(cels);
    last->ccb_Flags &= ~CCB_LAST;
    return err < 0 ? err : cel_count;
}
