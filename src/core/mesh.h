#ifndef CORE_MESH_H
#define CORE_MESH_H

#define MESH_MAX_VERTS 8

/* Four corners, clockwise as seen from outside. A triangle repeats its last
 * corner. */
typedef struct MeshFace {
    unsigned char v[4];
    int normal[3]; /* 16.16, one unit long, pointing out */
} MeshFace;

/* A closed convex solid around its origin: with back faces dropped, its
 * faces never hide each other, so they need no sorting. */
typedef struct Mesh {
    int vert_count;
    int face_count;
    int radius; /* 16.16, at least the farthest vertex's distance */
    const int (*verts)[3]; /* 16.16 */
    const MeshFace *faces;
} Mesh;

extern const Mesh mesh_cube;       /* 4 on a side */
extern const Mesh mesh_octahedron; /* corners 3 from the centre */
extern const Mesh mesh_pyramid;    /* base 6 by 6, 4 high */

#endif
