#ifndef EXPERIMENTS_EXPERIMENT_H
#define EXPERIMENTS_EXPERIMENT_H

#include "types.h"

#include "core/pad.h"

/* One experiment. To add one: write src/experiments/<name>.c, declare its
 * Experiment below, and add it to the table in src/main.c. */
typedef struct Experiment {
    const char *name; /* at most 33 characters, to fit the menu */

    /* Allocate and set up. On an error, first free what was allocated. */
    Err (*open)(void);

    /* One loop: move things and draw them. main.c reads the pad before it
     * and flips the screens after it. The screen holds an old picture: clear
     * it, or cover it. */
    Err (*frame)(const Pad *pad);

    /* Free everything. main.c logs the bytes that are still missing. An
     * Item (an IOReq, a thread, a sound) may not show there, so check by eye
     * that each one made in open is deleted here. */
    void (*close)(void);
} Experiment;

extern const Experiment moving_square;
extern const Experiment flat_3d;
extern const Experiment textured_3d;
extern const Experiment collision_3d;
extern const Experiment island_3d;
extern const Experiment textured_island;
extern const Experiment overworld; /* in island_3d.c too */

#endif
