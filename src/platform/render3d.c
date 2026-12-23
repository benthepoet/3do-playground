#include "platform/render3d.h"

#include "celutils.h"
#include "graphics.h"
#include "mem.h"
#include "operamath.h"
#include "operror.h"
#include "string.h"

#include "core/fix.h"
#include "core/view.h"
#include "platform/display.h"
#include "platform/log.h"

#define PIXEL_WORDS 2 /* a cel's row is never shorter */

static CCB *cels;
static u32 *cel_pixels; /* PIXEL_WORDS for each cel */
static int cel_max;
static int cel_count;
static int cel_dropped;
static int cel_unpainted; /* the first one of the last face */

static int eye_pos[3];
static int eye_axes[3][3];
static mat33f16 view; /* v * view turns the world to view space */

/* The points of the last render_points. */
static vec3f16 placed[RENDER_MAX_POINTS];    /* before turning */
static vec3f16 projected[RENDER_MAX_POINTS]; /* x and y in pixels, 16.16 */
static vec3f16 turned[RENDER_MAX_POINTS];    /* only when some aren't good */
static int screen_x[RENDER_MAX_POINTS];
static int screen_y[RENDER_MAX_POINTS];
static unsigned char good[RENDER_MAX_POINTS]; /* in front, near the screen */
static unsigned char outside[RENDER_MAX_POINTS]; /* OUT_ bits */
static int all_good;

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
    Err err;
    int i;

    err = OpenMathFolio();
    if (err < 0)
        return err;
    cel_max = max_cels;
    cels = (CCB *)AllocMem(cels_size(), MEMTYPE_CEL);
    cel_pixels = (u32 *)AllocMem(pixels_size(), MEMTYPE_CEL);
    first = CreateCel(1, 1, 16, CREATECEL_UNCODED, NULL);
    if (cels == NULL || cel_pixels == NULL || first == NULL) {
        if (first != NULL)
            DeleteCel(first);
        render_close();
        return NOMEM;
    }
    for (i = 0; i < max_cels; i++) {
        memcpy(&cels[i], first, sizeof(CCB));
        cels[i].ccb_SourcePtr = (CelData *)&cel_pixels[i * PIXEL_WORDS];
        /* BGND: a face shaded down to black is drawn, not see-through.
         * render_face culls, so the engine needn't. */
        cels[i].ccb_Flags |= CCB_BGND | CCB_SPABS | CCB_NPABS;
        cels[i].ccb_Flags &= ~CCB_LAST;
        cels[i].ccb_NextPtr = i + 1 < max_cels ? &cels[i + 1] : NULL;
        cel_pixels[i * PIXEL_WORDS + 1] = 0;
    }
    DeleteCel(first);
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

void render_points(const int (*points)[3], int count, const int pos[3],
                   int axes[3][3])
{
    mmv3m33d job;
    mat33f16 object;
    mat33f16 turn;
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
    MulManyVec3Mat33_F16(turned, placed, *job.mat, count);
    for (i = 0; i < count; i++)
        if (!good[i])
            outside[i] = (unsigned char)view_outside((int)turned[i][0],
                                                     (int)turned[i][1],
                                                     (int)turned[i][2]);
}

/* Corners in pixels, each within the guard. */
static void add_quad(const int *x, const int *y)
{
    CCB *cel;

    if (view_area2(x, y) <= 0)
        return;
    if (cel_count == cel_max) {
        cel_dropped++;
        return;
    }
    /* What FastMapCel does, without its general case: for a 1x1 cel the
     * edges are the steps. H is 12.20, and V and the position 16.16. */
    cel = &cels[cel_count];
    cel->ccb_XPos = (s32)x[0] << 16;
    cel->ccb_YPos = (s32)y[0] << 16;
    cel->ccb_HDX = ((s32)x[1] - x[0]) << 20;
    cel->ccb_HDY = ((s32)y[1] - y[0]) << 20;
    cel->ccb_VDX = ((s32)x[3] - x[0]) << 16;
    cel->ccb_VDY = ((s32)y[3] - y[0]) << 16;
    /* The bottom edge less the top one. The sum can pass 12.20, but adding
     * it to HDX gives the bottom edge again. */
    cel->ccb_HDDX = ((s32)x[2] - x[3] - x[1] + x[0]) << 20;
    cel->ccb_HDDY = ((s32)y[2] - y[3] - y[1] + y[0]) << 20;
    cel_count++;
}

static void add_cut_face(const unsigned char corners[4])
{
    ViewPoint in[4];
    ViewPoint out[CLIP_MAX];
    int px[CLIP_MAX];
    int py[CLIP_MAX];
    int x[4];
    int y[4];
    int n;
    int i;
    int v;

    for (i = 0; i < 4; i++) {
        v = corners[i];
        in[i].x = (int)turned[v][0];
        in[i].y = (int)turned[v][1];
        in[i].z = (int)turned[v][2];
        in[i].tag = v;
    }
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

int render_face(const unsigned char corners[4])
{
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
        add_cut_face(corners);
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
