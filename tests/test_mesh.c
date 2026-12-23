/* PC tests for src/core/mesh.c and shade.c: every solid is closed, convex and
 * the right way out, or it would show holes. */
#include "check_near.h"
#include "core/fix.h"
#include "core/mesh.h"
#include "core/shade.h"

static int dot(const int *a, const int *b)
{
    return fix_mul(a[0], b[0]) + fix_mul(a[1], b[1]) + fix_mul(a[2], b[2]);
}

static void test_mesh(const Mesh *m)
{
    int edges[MESH_MAX_VERTS][MESH_MAX_VERTS] = { { 0 } };
    int e1[3];
    int e2[3];
    int cross[3];
    const MeshFace *f;
    const int *p;
    int i;
    int j;
    int k;

    CHECK_EQ(m->vert_count <= MESH_MAX_VERTS, 1);
    for (i = 0; i < m->vert_count; i++) {
        p = m->verts[i];
        CHECK_EQ(dot(p, p) <= fix_mul(m->radius, m->radius) + 16, 1);
    }
    for (i = 0; i < m->face_count; i++) {
        f = &m->faces[i];
        for (j = 0; j < 4; j++) {
            CHECK_EQ(f->v[j] < m->vert_count, 1);
            edges[f->v[j]][f->v[(j + 1) % 4]]++;
        }
        CHECK_NEAR(dot(f->normal, f->normal), FIX_ONE, 8);
        for (k = 0; k < 3; k++) {
            e1[k] = m->verts[f->v[1]][k] - m->verts[f->v[0]][k];
            e2[k] = m->verts[f->v[2]][k] - m->verts[f->v[1]][k];
        }
        /* Corners run clockwise from outside, so e1 x e2 points out. */
        for (k = 0; k < 3; k++)
            cross[k] = fix_mul(e1[(k + 1) % 3], e2[(k + 2) % 3])
                       - fix_mul(e1[(k + 2) % 3], e2[(k + 1) % 3]);
        CHECK_EQ(dot(cross, f->normal) > 0, 1);
        for (k = 0; k < 3; k++) /* parallel, so the products match */
            CHECK_NEAR(fix_mul(cross[k], f->normal[(k + 1) % 3]),
                       fix_mul(cross[(k + 1) % 3], f->normal[k]), 64);
        /* Every corner is on the face or behind it. */
        for (j = 0; j < m->vert_count; j++)
            CHECK_EQ(dot(m->verts[j], f->normal)
                     <= dot(m->verts[f->v[0]], f->normal) + 16, 1);
    }
    /* Each edge is used once each way: no holes, and no face turned round. */
    for (i = 0; i < m->vert_count; i++)
        for (j = 0; j < m->vert_count; j++)
            if (i != j) {
                CHECK_EQ(edges[i][j] <= 1, 1);
                CHECK_EQ(edges[i][j], edges[j][i]);
            }
}

static void test_shade(void)
{
    static const int up[3] = { 0, FIX_ONE, 0 };
    static const int down[3] = { 0, -FIX_ONE, 0 };
    static const int side[3] = { FIX_ONE, 0, 0 };

    CHECK_EQ(shade_light(up, up), FIX_ONE);
    CHECK_EQ(shade_light(side, up), SHADE_AMBIENT);
    CHECK_EQ(shade_light(down, up), SHADE_AMBIENT);

    /* Eighths, to the nearest, and never 0. */
    CHECK_EQ(shade_eighths(FIX_ONE), 8);
    CHECK_EQ(shade_eighths(FIX_ONE / 2), 4);
    CHECK_EQ(shade_eighths(FIX_ONE / 2 + FIX_ONE / 16), 5);
    CHECK_EQ(shade_eighths(FIX_ONE / 2 + FIX_ONE / 16 - 1), 4);
    CHECK_EQ(shade_eighths(0), 1);
    CHECK_EQ(shade_eighths(2 * FIX_ONE), 8);
    CHECK_EQ(shade_colour(0x7fff, FIX_ONE), 0x7fff);
    CHECK_EQ(shade_colour(0x7c00, FIX_ONE / 2), 15 << 10);
    CHECK_EQ(shade_colour(31 << 5, FIX_ONE / 2), 15 << 5);
    CHECK_EQ(shade_colour(0x7fff, 0), 0);
}

int main(void)
{
    test_mesh(&mesh_cube);
    test_mesh(&mesh_octahedron);
    test_mesh(&mesh_pyramid);
    test_shade();
    return check_done("test_mesh");
}
