#ifndef CORE_PAD_H
#define CORE_PAD_H

/* The control pad, with no 3DO types, so that game rules can use it on the
 * PC. src/platform/input.c fills it in. */
#define PAD_LEFT  0x001
#define PAD_RIGHT 0x002
#define PAD_UP    0x004
#define PAD_DOWN  0x008
#define PAD_A     0x010
#define PAD_B     0x020
#define PAD_C     0x040
#define PAD_P     0x080 /* play/pause */
#define PAD_X     0x100 /* stop */
#define PAD_L     0x200
#define PAD_R     0x400

typedef struct Pad {
    unsigned int held;    /* down now */
    unsigned int pressed; /* went down since the last update */
    unsigned int ignored; /* see pad_ignore_held */
} Pad;

void pad_init(Pad *pad);

/* Call once a loop with the buttons that are down now. */
void pad_update(Pad *pad, unsigned int down);

/* Leave out the buttons that are down now until each has been let go. Call it
 * when the screen changes hands, so that the A that chose a menu entry
 * doesn't also act inside it. */
void pad_ignore_held(Pad *pad);

/* True once when X is pressed while L and R are held. No experiment may use
 * this combination: it always leads back to the menu. */
int pad_wants_menu(const Pad *pad);

#endif
