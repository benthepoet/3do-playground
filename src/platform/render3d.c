#include "platform/render3d.h"

#include "celutils.h"
#include "graphics.h"
#include "mem.h"
#include "operamath.h"
#include "operror.h"
#include "string.h"

#include "core/fix.h"
#include "core/shade.h"
#include "core/texture.h"
#include "core/view.h"
#include "platform/display.h"
#include "platform/log.h"

#define PIXEL_WORDS 2 /* a cel's row is never shorter */
#define PIXC_AS_IS  0x1F001F00

/* A face is split until it hardly bends, is small on the screen, or shows
 * SMALLEST pixels of its picture each way. One that reaches past the near
 * plane or the guard is split further, down to single pixels if it must be:
 * those have one colour, so they can be cut. A piece narrower than NARROWEST
 * can't be drawn as a picture, because its row wouldn't start on a word. */
#define STEEP_PIXELS 64
#define SMALLEST     8
#define NARROWEST    4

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
static const Texture *palette; /* the one that the list last loads */
static int split_steep;
static const Texture *face_texture; /* the face being added */
static int face_shade;

static int eye_pos[3];
static int eye_axes[3][3];
static mat33f16 view; /* v * view turns the world to view space */

/* The points of the last render_points. */
static vec3f16 placed[RENDER_MAX_POINTS];    /* before turning */
static vec3f16 projected[RENDER_MAX_POINTS]; /* x and y in pixels, 16.16 */
static vec3f16 turned[RENDER_MAX_POINTS];    /* only when needed */
static int screen_x[RENDER_MAX_POINTS];
static int screen_y[RENDER_MAX_POINTS];
static unsigned char good[RENDER_MAX_POINTS]; /* in front, near the screen */
static unsigned char outside[RENDER_MAX_POINTS]; /* OUT_ bits */
static int all_good;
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

void render_points(const int (*points)[3], int count, const int pos[3],
                   int axes[3][3])
{
    mmv3m33d job;
    mat33f16 object;
    int d[3];
    int o[3];
    int i;
    int j;
    int x;
    int y;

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
    for (i = 0; i < count; i++) {
        placed[i][0] = (s32)points[i][0] + o[0];
        placed[i][1] = (s32)points[i][1] + o[1];
        placed[i][2] = (s32)points[i][2] + o[2];
    }
    placed_by = job.mat;
    placed_count = count;
    have_turned = 0;
    job.dest = projected;
    job.src = placed;
    job.n = FIX(VIEW_DIST);
    job.count = count;
    MulManyVec3Mat33DivZ_F16(&job);

    /* The call checks nothing. Behind the eye its x and y mean nothing. In
     * front they can't have wrapped: that takes |x| over 163 at the near
     * plane, and points are within 120. */
    all_good = 1;
    for (i = 0; i < count; i++) {
        good[i] = 0;
        if (projected[i][2] >= VIEW_NEAR) {
            x = (int)(projected[i][0] >> 16);
            y = (int)(projected[i][1] >> 16);
            if (x >= -VIEW_GUARD_PIXELS && x <= VIEW_GUARD_PIXELS
                && y >= -VIEW_GUARD_PIXELS && y <= VIEW_GUARD_PIXELS) {
                screen_x[i] = SCREEN_W / 2 + x;
                screen_y[i] = SCREEN_H / 2 - y;
                good[i] = 1;
                x = screen_x[i];
                y = screen_y[i];
                outside[i] = (unsigned char)((x < 0 ? OUT_LEFT : 0)
                                             | (x >= SCREEN_W ? OUT_RIGHT : 0)
                                             | (y < 0 ? OUT_TOP : 0)
                                             | (y >= SCREEN_H ? OUT_BOTTOM
                                                              : 0));
            }
        }
        if (!good[i])
            all_good = 0;
    }
    if (all_good)
        return;
    need_turned();
    for (i = 0; i < count; i++)
        if (!good[i])
            outside[i] = (unsigned char)view_outside((int)turned[i][0],
                                                     (int)turned[i][1],
                                                     (int)turned[i][2]);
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

/* One colour, which render_paint gives it. */
static void add_quad(const int *x, const int *y)
{
    u32 *pixels = &cel_pixels[cel_count * PIXEL_WORDS];
    CCB *cel;

    if (view_area2(x, y) <= 0)
        return;
    cel = place_cel(x, y, 0, 0);
    /* It may have held a picture in an earlier frame. */
    if (cel == NULL || cel->ccb_SourcePtr == (CelData *)pixels)
        return;
    cel->ccb_SourcePtr = (CelData *)pixels;
    cel->ccb_Flags = flat_flags;
    cel->ccb_PRE0 = flat_pre0;
    cel->ccb_PRE1 = flat_pre1;
    cel->ccb_PIXC = PIXC_AS_IS;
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
        if (v >= 0 && good[v]) { /* the pixel that whole faces use */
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

static void get_corner(ViewPoint *p, int v)
{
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

/* Neighbours with other sizes or slopes step along their shared edge
 * differently, which leaves pinholes. So each piece reaches further at its
 * right and lower edges, under or over the next one: a pixel for the steps,
 * and one for a neighbour that is split where this one isn't. Corners run
 * clockwise, so those are the edges that go mostly down or to the left. */
#define OVERLAP 2

static void widen(int *x, int *y)
{
    int right[4];
    int lower[4];
    int slant[4];
    int i;
    int j;
    int before;
    int dx;
    int dy;

    for (i = 0; i < 4; i++) {
        j = (i + 1) & 3;
        dx = x[j] - x[i];
        dy = y[j] - y[i];
        right[i] = dy > 0 && dy >= dx && dy >= -dx;
        lower[i] = dx < 0 && -dx >= dy && -dx >= -dy;
        /* Below, moving a corner both ways would bring such an edge back
         * towards where it was. */
        slant[i] = right[i] ? 2 * dx > dy : 2 * dy < dx;
    }
    for (i = 0; i < 4; i++) {
        before = (i + 3) & 3;
        if (right[i] || right[before])
            x[i] += OVERLAP;
        if (lower[i] || lower[before])
            y[i] += OVERLAP;
        if (right[before] && lower[i]) {
            if (slant[i])
                x[i]--;
            if (slant[before])
                y[i]--;
        }
    }
}

/* A piece of the picture that starts at column u and row v of its largest
 * size, and is w by h pixels there. */
static void add_picture(int *x, int *y, int u, int v, int w, int h)
{
    const Texture *t = face_texture;
    CCB *cel;
    u32 half;
    int level = 0;
    int stride;
    int wide;
    int high;

    if (view_area2(x, y) <= 0) /* widen could turn a thin one round */
        return;
    /* The smallest picture that isn't stretched much. */
    wide = spread(x[0], x[1], x[2], x[3]);
    high = spread(y[0], y[1], y[2], y[3]);
    while (level < TEXTURE_LEVELS - 1 && w > 8 && h > 8
           && wide <= w * 3 / 4 && high <= h * 3 / 4) {
        level++;
        w >>= 1;
        h >>= 1;
        u >>= 1;
        v >>= 1;
    }
    widen(x, y);
    cel = place_cel(x, y, log2_side(w), log2_side(h));
    if (cel == NULL)
        return;
    if (u & 4)
        level = TEXTURE_MOVED; /* only pieces 4 wide, at the largest size */
    stride = texture_stride(level);
    cel->ccb_SourcePtr = (CelData *)&t->words[texture_start(level)
                                              + v * stride + (u >> 3)];
    cel->ccb_PRE0 = picture_pre0
                    | ((u32)h - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT;
    cel->ccb_PRE1 = picture_pre1
                    | ((u32)stride - PRE1_WOFFSET_PREFETCH)
                          << PRE1_WOFFSET8_SHIFT
                    | ((u32)w - PRE1_TLHPCNT_PREFETCH);
    /* The picture times shade / 8, the same for both of a pixel's modes. */
    half = ((u32)face_shade - 1) << 10 | 0x300;
    cel->ccb_PIXC = half << 16 | half;
    cel->ccb_Flags = picture_flags;
    if (t != palette) { /* the engine keeps the last one that it loaded */
        cel->ccb_Flags |= CCB_LDPLUT;
        cel->ccb_PLUTPtr = (void *)t->colours;
        palette = t;
    }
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
 * near one. The arguments are its corners' z. */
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
    near_z += near_z >> 1; /* the sums above count two edges */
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
    int smallest = SMALLEST;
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
        smallest = 1;
        way = steep_way(a->p.z, b->p.z, c->p.z, d->p.z);
        if (way == 0 || (way == SPLIT_U ? w : h) == smallest)
            way = w > h ? SPLIT_U : SPLIT_V;
    }
    if (w < NARROWEST) { /* on down to single pixels */
        smallest = 1;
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
    if (good && w >= NARROWEST) {
        add_picture(x, y, u, v, w, h);
        return;
    }
    /* A single pixel. */
    memcpy(&in[0], &a->p, sizeof(ViewPoint));
    memcpy(&in[1], &b->p, sizeof(ViewPoint));
    memcpy(&in[2], &c->p, sizeof(ViewPoint));
    memcpy(&in[3], &d->p, sizeof(ViewPoint));
    cel_unpainted = cel_count;
    add_cut_face(in);
    if (cel_count > cel_unpainted) {
        i = texture_pixel(face_texture, 0, u, v);
        render_paint(shade_colour(face_texture->colours[i],
                                  face_shade * (FIX_ONE / 8)));
    }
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
    face_texture = texture;
    face_shade = shade;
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
        c[i].good = good[v];
        c[i].outside = outside[v];
    }
    add_piece(&c[0], &c[1], &c[2], &c[3], 0, 0, TEXTURE_SIZE, TEXTURE_SIZE);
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
