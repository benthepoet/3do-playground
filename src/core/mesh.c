#include "core/mesh.h"

#include "core/fix.h"

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

#define U FIX_ONE
#define C FIX(2)
#define O FIX(3)
#define T 37837 /* 1 / sqrt(3) */
#define A 52429 /* 0.8 */
#define B 39322 /* 0.6 */

static const int cube_verts[][3] = {
    { -C, C, -C }, { C, C, -C }, { C, -C, -C }, { -C, -C, -C },
    { -C, C, C }, { C, C, C }, { C, -C, C }, { -C, -C, C }
};

static const MeshFace cube_faces[] = {
    { { 0, 1, 2, 3 }, { 0, 0, -U } },
    { { 5, 4, 7, 6 }, { 0, 0, U } },
    { { 4, 0, 3, 7 }, { -U, 0, 0 } },
    { { 1, 5, 6, 2 }, { U, 0, 0 } },
    { { 4, 5, 1, 0 }, { 0, U, 0 } },
    { { 3, 2, 6, 7 }, { 0, -U, 0 } }
};

const Mesh mesh_cube = {
    COUNT(cube_verts), COUNT(cube_faces), 227033, /* 2 * sqrt(3) */
    cube_verts, cube_faces
};

static const int octahedron_verts[][3] = {
    { 0, O, 0 }, { 0, -O, 0 },
    { 0, 0, -O }, { O, 0, 0 }, { 0, 0, O }, { -O, 0, 0 }
};

static const MeshFace octahedron_faces[] = {
    { { 0, 3, 2, 2 }, { T, T, -T } },
    { { 0, 4, 3, 3 }, { T, T, T } },
    { { 0, 5, 4, 4 }, { -T, T, T } },
    { { 0, 2, 5, 5 }, { -T, T, -T } },
    { { 1, 2, 3, 3 }, { T, -T, -T } },
    { { 1, 3, 4, 4 }, { T, -T, T } },
    { { 1, 4, 5, 5 }, { -T, -T, T } },
    { { 1, 5, 2, 2 }, { -T, -T, -T } }
};

const Mesh mesh_octahedron = {
    COUNT(octahedron_verts), COUNT(octahedron_faces), O,
    octahedron_verts, octahedron_faces
};

static const int pyramid_verts[][3] = {
    { 0, C, 0 },
    { -O, -C, -O }, { O, -C, -O }, { O, -C, O }, { -O, -C, O }
};

static const MeshFace pyramid_faces[] = {
    { { 0, 2, 1, 1 }, { 0, B, -A } },
    { { 0, 3, 2, 2 }, { A, B, 0 } },
    { { 0, 4, 3, 3 }, { 0, B, A } },
    { { 0, 1, 4, 4 }, { -A, B, 0 } },
    { { 1, 2, 3, 4 }, { 0, -U, 0 } }
};

const Mesh mesh_pyramid = {
    COUNT(pyramid_verts), COUNT(pyramid_faces), 307391, /* sqrt(22) */
    pyramid_verts, pyramid_faces
};
