#ifndef CORE_SCREEN_H
#define CORE_SCREEN_H

#define SCREEN_W 320
#define SCREEN_H 240

/* CRTs hide the picture's edges. Keep anything the player must see inside. */
#define SAFE_LEFT   16
#define SAFE_TOP    12
#define SAFE_RIGHT  296 /* one past the last safe column */
#define SAFE_BOTTOM 224 /* one past the last safe row */

#endif
