/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * oprun: run a 3DO disc image headless in the Opera libretro core.
 *
 * A minimal libretro frontend for tests.
 * It loads the core, boots the image, runs a fixed number of video
 * frames with no window or sound, presses controller buttons on given
 * frames, and saves the screen on given frames. The 3DO program's debug
 * output (printf, through Opera's opera_kprint option) goes to stderr,
 * or to a file with --log; tests use it as their result channel.
 *
 * Usage:
 *   oprun --core CORE.so --system DIR --iso IMAGE --frames N
 *         [--opt KEY=VALUE]... [--press FRAME:LEN:BUTTONS]...
 *         [--shot FRAME:PATH]... [--last-shot PATH]
 *         [--log PATH [--until TEXT]]
 *         [--wall-timeout SECONDS]
 *
 *   --system DIR   libretro system directory (where a BIOS file would be)
 *   --opt          a core option, e.g. --opt opera_bios=panafz1.bin.
 *                  Defaults set here: opera_kprint=enabled,
 *                  opera_random_seed=0x00000000,
 *                  opera_vdlp_pixel_format=XRGB8888; the core's own
 *                  defaults otherwise (opera_bios=opera-boot-internal).
 *   --press        hold BUTTONS from frame FRAME for LEN frames. BUTTONS
 *                  is a comma list of 3DO names: up down left right a b c
 *                  p x l r.
 *   --shot         after frame FRAME is drawn, write the picture to PATH
 *                  as 16-bit big-endian 0RRRRRGGGGGBBBBB values, row by
 *                  row (the 3DO frame buffer format; shot2png.py converts
 *                  it), taking the top 5 bits of each 8-bit
 *                  channel. A frame the core reports as a duplicate saves
 *                  the last picture drawn, which is what the screen shows.
 *                  stdout gets a line for each shot with its size.
 *   --last-shot    when the run ends, however it ends, write the last
 *                  picture to PATH, in --shot's format. For runs that
 *                  end on --until, whose last frame isn't known ahead.
 *   --until        stop once TEXT has appeared in the --log file, which
 *                  is checked every 60 frames; --frames is then the most
 *                  that may run, and the run fails (exit 3) if TEXT has
 *                  not appeared by then. Shots after the stop are not
 *                  taken, and fail the run.
 *   --wall-timeout stop with exit 4 once the run has taken SECONDS of
 *                  real time (to within a second: time() counts whole
 *                  seconds), checked every 60 frames, so a hung 3DO
 *                  program fails fast instead of running to the end of
 *                  --frames. Real time only ever ends a run; it never
 *                  changes what the emulator does.
 *
 * Frames count from 1: frame 1 is the first retro_run. Exit status is 0
 * when every frame ran (or --until's text appeared) and every shot was
 * written; 1 when a shot is missing, 2 for a usage or start-up error,
 * 3 when --until's text never appeared, 4 when --wall-timeout ran out.
 *
 * C89, POSIX dlopen. Built in the pinned image (build.mk).
 */
#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "libretro.h"

#define MAX_ITEMS 256

typedef struct { long frame; long len; unsigned mask; } Press;
typedef struct { long frame; const char *path; int done; } Shot;
typedef struct { const char *key; const char *value; } Opt;

static Press presses[MAX_ITEMS];
static Shot shots[MAX_ITEMS];
static Opt opts[MAX_ITEMS];
static int npresses, nshots, nopts;
static const char *last_shot = NULL;

static const char *system_dir = ".";
static FILE *logf;
static enum retro_pixel_format pixfmt = RETRO_PIXEL_FORMAT_0RGB1555;
static long frame;               /* frame being run, from 1 */
static unsigned held;            /* retro joypad bits held this frame */
static int failed;

/* --until: the text, and a second handle on the log to look for it. */
static const char *until;
static FILE *logr;
static char seen[4096];
static size_t nseen;

/* Read what the log has gained since the last look; return 1 once
   `until` is in it. A match may cross a read boundary, so the last
   strlen(until) - 1 bytes are kept for the next look. */
static int until_seen(void)
{
  size_t keep = strlen(until) - 1, n;

  fflush(stderr);
  clearerr(logr);
  for (;;) {
    n = fread(seen + nseen, 1, sizeof seen - 1 - nseen, logr);
    if (n == 0)
      return 0;
    nseen += n;
    seen[nseen] = '\0';
    /* The log is text; a NUL in it would hide what follows from strstr. */
    {
      size_t i;

      for (i = nseen - n; i < nseen; i++)
        if (seen[i] == '\0')
          seen[i] = ' ';
    }
    if (strstr(seen, until) != NULL)
      return 1;
    if (nseen > keep) {
      memmove(seen, seen + nseen - keep, keep);
      nseen = keep;
    }
  }
}

/* The last picture the core drew. A frame where the core reports a
   duplicate (data == NULL) shows this picture again, so a shot on such a
   frame saves it. */
static unsigned char *last;
static unsigned last_w, last_h;
static size_t last_pitch;

static void die(const char *fmt, ...)
{
  va_list ap;

  va_start(ap, fmt);
  fputs("oprun: ", stderr);
  vfprintf(stderr, fmt, ap);
  fputc('\n', stderr);
  va_end(ap);
  exit(2);
}

/* 3DO button names and the libretro ids Opera reads them from
   (lr_input.c: A = Y, B = B, C = A, X = Select, P = Start). */
static const struct { const char *name; unsigned id; } buttons[] = {
  { "up", RETRO_DEVICE_ID_JOYPAD_UP },
  { "down", RETRO_DEVICE_ID_JOYPAD_DOWN },
  { "left", RETRO_DEVICE_ID_JOYPAD_LEFT },
  { "right", RETRO_DEVICE_ID_JOYPAD_RIGHT },
  { "a", RETRO_DEVICE_ID_JOYPAD_Y },
  { "b", RETRO_DEVICE_ID_JOYPAD_B },
  { "c", RETRO_DEVICE_ID_JOYPAD_A },
  { "x", RETRO_DEVICE_ID_JOYPAD_SELECT },
  { "p", RETRO_DEVICE_ID_JOYPAD_START },
  { "l", RETRO_DEVICE_ID_JOYPAD_L },
  { "r", RETRO_DEVICE_ID_JOYPAD_R }
};

static unsigned parse_buttons(const char *s)
{
  unsigned mask = 0;
  char name[16];
  size_t i, n;

  while (*s) {
    n = strcspn(s, ",");
    if (n == 0 || n >= sizeof(name))
      die("bad button list");
    memcpy(name, s, n);
    name[n] = '\0';
    for (i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++)
      if (strcmp(name, buttons[i].name) == 0)
        break;
    if (i == sizeof(buttons) / sizeof(buttons[0]))
      die("unknown button %s", name);
    mask |= 1u << buttons[i].id;
    s += n;
    if (*s == ',')
      s++;
  }
  return mask;
}

static void log_printf(enum retro_log_level level, const char *fmt, ...)
{
  va_list ap;

  if (level < RETRO_LOG_WARN)
    return;
  va_start(ap, fmt);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
}

static bool environment(unsigned cmd, void *data)
{
  int i;

  switch (cmd) {
  case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
  case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
    *(const char **)data = system_dir;
    return true;
  case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
    pixfmt = *(const enum retro_pixel_format *)data;
    return true;
  case RETRO_ENVIRONMENT_GET_VARIABLE: {
    struct retro_variable *v = (struct retro_variable *)data;

    for (i = nopts - 1; i >= 0; i--)
      if (strcmp(opts[i].key, v->key) == 0) {
        v->value = opts[i].value;
        return true;
      }
    v->value = NULL;
    return false;
  }
  case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
    *(bool *)data = false;
    return true;
  case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
    ((struct retro_log_callback *)data)->log = log_printf;
    return true;
  case RETRO_ENVIRONMENT_GET_CAN_DUPE:
    *(bool *)data = true;
    return true;
  case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
    return true;
  case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
  case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
  case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
  case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
  case RETRO_ENVIRONMENT_SET_VARIABLES:
    return true;
  default:
    return false;
  }
}

static int c5(unsigned v8)
{
  return (int)(v8 >> 3);
}

static void write_shot(const char *path, const void *data, unsigned w,
                       unsigned h, size_t pitch)
{
  FILE *f = fopen(path, "wb");
  unsigned x, y;

  if (f == NULL)
    die("cannot write %s", path);
  for (y = 0; y < h; y++) {
    const unsigned char *row = (const unsigned char *)data + y * pitch;

    for (x = 0; x < w; x++) {
      int r, g, b;
      unsigned v;

      if (pixfmt == RETRO_PIXEL_FORMAT_XRGB8888) {
        const unsigned char *p = row + x * 4;   /* little-endian B G R X */
        r = c5(p[2]);
        g = c5(p[1]);
        b = c5(p[0]);
      } else if (pixfmt == RETRO_PIXEL_FORMAT_RGB565) {
        /* Top 5 of the 6 green bits: the 3DO's own 5. */
        unsigned p = row[x * 2] | (row[x * 2 + 1] << 8);
        r = (int)(p >> 11);
        g = (int)((p >> 6) & 31);
        b = (int)(p & 31);
      } else if (pixfmt == RETRO_PIXEL_FORMAT_0RGB1555) {
        unsigned p = row[x * 2] | (row[x * 2 + 1] << 8);
        r = (int)((p >> 10) & 31);
        g = (int)((p >> 5) & 31);
        b = (int)(p & 31);
      } else {
        die("unknown pixel format %d", (int)pixfmt);
        return;
      }
      v = ((unsigned)r << 10) | ((unsigned)g << 5) | (unsigned)b;
      fputc((int)(v >> 8), f);
      fputc((int)(v & 0xff), f);
    }
  }
  if (fclose(f) != 0)
    die("cannot write %s", path);
  printf("shot %ld %s %ux%u\n", frame, path, w, h);
}

static void video_refresh(const void *data, unsigned w, unsigned h,
                          size_t pitch)
{
  int i;

  if (data != NULL) {
    if (last == NULL || last_pitch * last_h < pitch * h) {
      free(last);
      last = (unsigned char *)malloc(pitch * h);
      if (last == NULL)
        die("out of memory");
    }
    memcpy(last, data, pitch * h);
    last_w = w;
    last_h = h;
    last_pitch = pitch;
  }
  if (last == NULL)
    return;                      /* nothing drawn yet */
  data = last;
  w = last_w;
  h = last_h;
  pitch = last_pitch;
  for (i = 0; i < nshots; i++)
    if (shots[i].frame == frame && !shots[i].done) {
      write_shot(shots[i].path, data, w, h, pitch);
      shots[i].done = 1;
    }
}

static void audio_sample(int16_t l, int16_t r)
{
  (void)l;
  (void)r;
}

static size_t audio_batch(const int16_t *d, size_t n)
{
  (void)d;
  return n;
}

static void input_poll(void)
{
  int i;

  held = 0;
  for (i = 0; i < npresses; i++)
    if (frame >= presses[i].frame && frame < presses[i].frame + presses[i].len)
      held |= presses[i].mask;
}

static int16_t input_state(unsigned port, unsigned device, unsigned index,
                           unsigned id)
{
  (void)index;
  if (port != 0 || device != RETRO_DEVICE_JOYPAD)
    return 0;
  if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
    return (int16_t)held;
  return (int16_t)((held >> id) & 1);
}

/* The 3DO's debug output reaches stderr through Opera (opera_kprint).
   With --log it is sent to a file instead, by pointing stderr there. */
static void redirect_log(const char *path)
{
  logf = freopen(path, "w", stderr);
  if (logf == NULL)
    exit(2);
  setvbuf(stderr, NULL, _IOLBF, 0);
}

static void *sym(void *lib, const char *name)
{
  void *p = dlsym(lib, name);

  if (p == NULL)
    die("core lacks %s", name);
  return p;
}

int main(int argc, char **argv)
{
  const char *core = NULL, *iso = NULL, *log = NULL;
  long frames = -1;
  long wall = 0;                 /* --wall-timeout seconds; 0 for none */
  time_t start = 0;
  int timed_out = 0;
  void *lib;
  struct retro_game_info game;
  int i;

  void (*r_init)(void);
  void (*r_deinit)(void);
  void (*r_set_env)(retro_environment_t);
  void (*r_set_video)(retro_video_refresh_t);
  void (*r_set_audio)(retro_audio_sample_t);
  void (*r_set_audio_batch)(retro_audio_sample_batch_t);
  void (*r_set_poll)(retro_input_poll_t);
  void (*r_set_state)(retro_input_state_t);
  bool (*r_load_game)(const struct retro_game_info *);
  void (*r_unload_game)(void);
  void (*r_run)(void);
  void (*r_set_port)(unsigned, unsigned);

  opts[nopts].key = "opera_kprint";
  opts[nopts++].value = "enabled";
  opts[nopts].key = "opera_random_seed";
  opts[nopts++].value = "0x00000000";
  opts[nopts].key = "opera_vdlp_pixel_format";
  opts[nopts++].value = "XRGB8888";

  for (i = 1; i < argc; i++) {
    const char *a = argv[i];
    const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;

    if (v == NULL)
      die("%s needs a value", a);
    if (strcmp(a, "--core") == 0)
      core = v;
    else if (strcmp(a, "--system") == 0)
      system_dir = v;
    else if (strcmp(a, "--iso") == 0)
      iso = v;
    else if (strcmp(a, "--frames") == 0) {
      char *end;

      frames = strtol(v, &end, 10);
      if (*end != '\0' || frames < 1)
        die("bad --frames %s", v);
    }
    else if (strcmp(a, "--log") == 0)
      log = v;
    else if (strcmp(a, "--wall-timeout") == 0) {
      char *end;

      wall = strtol(v, &end, 10);
      if (*end != '\0' || wall < 1)
        die("bad --wall-timeout %s", v);
    }
    else if (strcmp(a, "--until") == 0) {
      until = v;
      if (strlen(until) == 0 || strlen(until) >= sizeof seen / 2)
        die("bad --until %s", v);
    }
    else if (strcmp(a, "--opt") == 0) {
      const char *eq = strchr(v, '=');
      char *key;

      if (eq == NULL || nopts == MAX_ITEMS)
        die("bad --opt %s", v);
      key = (char *)malloc((size_t)(eq - v) + 1);
      if (key == NULL)
        die("out of memory");
      memcpy(key, v, (size_t)(eq - v));
      key[eq - v] = '\0';
      opts[nopts].key = key;
      opts[nopts++].value = eq + 1;
    } else if (strcmp(a, "--press") == 0) {
      char list[128];

      if (npresses == MAX_ITEMS ||
          sscanf(v, "%ld:%ld:%127s", &presses[npresses].frame,
                 &presses[npresses].len, list) != 3)
        die("bad --press %s", v);
      presses[npresses++].mask = parse_buttons(list);
    } else if (strcmp(a, "--last-shot") == 0) {
      last_shot = v;
    } else if (strcmp(a, "--shot") == 0) {
      const char *colon = strchr(v, ':');

      if (colon == NULL || nshots == MAX_ITEMS)
        die("bad --shot %s", v);
      {
        char *end;

        shots[nshots].frame = strtol(v, &end, 10);
        if (end != colon || shots[nshots].frame < 1)
          die("bad --shot %s", v);
      }
      shots[nshots++].path = colon + 1;
    } else
      die("unknown argument %s", a);
    i++;
  }
  if (core == NULL || iso == NULL || frames < 1)
    die("usage: oprun --core CORE.so --system DIR --iso IMAGE --frames N "
        "[--opt K=V] [--press F:LEN:BUTTONS] [--shot F:PATH] [--last-shot PATH] "
        "[--log PATH [--until TEXT]] [--wall-timeout SECONDS]");
  if (until != NULL && log == NULL)
    die("--until needs --log");
  for (i = 0; i < nshots; i++)
    if (shots[i].frame > frames)
      die("--shot at frame %ld is past --frames %ld", shots[i].frame, frames);
  if (log != NULL)
    redirect_log(log);
  if (until != NULL) {
    logr = fopen(log, "r");
    if (logr == NULL)
      die("cannot read back %s", log);
  }

  lib = dlopen(core, RTLD_NOW | RTLD_LOCAL);
  if (lib == NULL)
    die("dlopen %s: %s", core, dlerror());
  *(void **)&r_init = sym(lib, "retro_init");
  *(void **)&r_deinit = sym(lib, "retro_deinit");
  *(void **)&r_set_env = sym(lib, "retro_set_environment");
  *(void **)&r_set_video = sym(lib, "retro_set_video_refresh");
  *(void **)&r_set_audio = sym(lib, "retro_set_audio_sample");
  *(void **)&r_set_audio_batch = sym(lib, "retro_set_audio_sample_batch");
  *(void **)&r_set_poll = sym(lib, "retro_set_input_poll");
  *(void **)&r_set_state = sym(lib, "retro_set_input_state");
  *(void **)&r_load_game = sym(lib, "retro_load_game");
  *(void **)&r_unload_game = sym(lib, "retro_unload_game");
  *(void **)&r_run = sym(lib, "retro_run");
  *(void **)&r_set_port = sym(lib, "retro_set_controller_port_device");

  r_set_env(environment);
  r_init();
  r_set_video(video_refresh);
  r_set_audio(audio_sample);
  r_set_audio_batch(audio_batch);
  r_set_poll(input_poll);
  r_set_state(input_state);

  memset(&game, 0, sizeof(game));
  game.path = iso;
  if (!r_load_game(&game))
    die("the core could not load %s", iso);
  r_set_port(0, RETRO_DEVICE_JOYPAD);

  start = time(NULL);
  for (frame = 1; frame <= frames; frame++) {
    r_run();
    if (frame % 60 != 0)
      continue;
    if (until != NULL && until_seen())
      break;
    if (wall > 0 && difftime(time(NULL), start) >= (double)wall) {
      timed_out = 1;
      break;
    }
  }
  if (timed_out) {
    printf("oprun: wall timeout: %ld s ran out at frame %ld of %ld\n",
           wall, frame, frames);
    failed = 4;
  } else if (until != NULL) {
    if (frame > frames && !until_seen()) {
      printf("oprun: \"%s\" not seen in %ld frames\n", until,
              frames);
      failed = 3;
    } else
      printf("until %ld\n", frame <= frames ? frame : frames);
  }

  if (last_shot != NULL) {
    if (last == NULL) {
      fprintf(stderr, "oprun: no picture for --last-shot %s\n", last_shot);
      if (!failed)
        failed = 1;
    } else
      write_shot(last_shot, last, last_w, last_h, last_pitch);
  }
  for (i = 0; i < nshots; i++)
    if (!shots[i].done) {
      fprintf(stderr, "oprun: no picture at frame %ld for %s\n",
              shots[i].frame, shots[i].path);
      if (!failed)
        failed = 1;
    }
  fflush(stdout);
  fflush(stderr);
  r_unload_game();
  r_deinit();
  return failed;
}
