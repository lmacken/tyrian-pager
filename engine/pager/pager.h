// pager.h - OpenTyrian on the WiFi Pineapple Pager: who does what
//
//   pager_sdl.c       stands in for SDL: clock, log, key names, conversions
//   pager_video.c     the game's picture -> the panel's
//   pager_input.c     buttons (and a USB keyboard) -> key presses
//   pager_sound.c     effects and music -> what a buzzer can play
//   pager_music.c     the music: a sound chip in software, or square waves
//   and one of two backends:
//   pager_device.c    the Pager's panel, buttons, buzzer and motor
//   pager_headless.c  none of them, and a clock of its own: for the tests
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.
#ifndef PAGER_H
#define PAGER_H

#include <stdint.h>

// The panel is 222x480 in RGB565, and mounted on its side: it is looked at as
// 480x222. A row of it is a column as seen, from the bottom up.
#define PANEL_W 222
#define PANEL_H 480

// The game's 320x200 sit in the middle of that, a pixel for a pixel. COLS
// columns are drawn and sent; what is left and right of them never changes.
#define COLS  320
#define COL0  ((PANEL_H - COLS) / 2)
#define ROW0  ((PANEL_W - 200) / 2)

typedef uint16_t panel_image[COLS][PANEL_W];

enum { PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_RED, PB_GREEN, PB_POWER, PB_COUNT };

// ---- a backend -----------------------------------------------------------------------

int backend_args(int argc, char **argv);        // takes its own options out
void backend_init(void);
void backend_exit(void);                        // also from a signal: system calls only
uint64_t backend_usec(void);
void backend_sleep(unsigned usec);
void backend_poll(void);                        // calls pager_event
panel_image *backend_frame(void);               // to draw into
void backend_present(void);                     // show that
void backend_vibrate(int ms);
int backend_sound_init(void);                   // starts asking for periods
void backend_sound_exit(void);
unsigned long backend_seed(void);

// ---- what it calls --------------------------------------------------------------------

void pager_event(int keyboard, int code, int on);   // Linux's number for a key
const char *pager_state(void);                  // where the game is, for logs and tests

#define SND_RATE   16000        // every sample is an interrupt: no more than needed
#define SND_PERIOD 128          // samples, 8 ms
int pager_sound_period(int16_t *out);           // 0: there is nothing to hear
void pager_sound_wait(void);                    // until there may be again

// ---- what the game calls ----------------------------------------------------------------

void pager_args(int *argc, char **argv);
void pager_flight(int on);                      // buttons fly the ship, or work a menu
int pager_flying(void);
enum { HURT_SHIELD, HURT_ARMOR, HURT_LOST };
void pager_hurt(int what, int damage);

enum { MUSIC_CHIP, MUSIC_PULSE, MUSIC_PULSE_DRUMS, MUSIC_OFF, MUSIC_MODES };
extern const char *const pager_music_names[MUSIC_MODES];
int pager_music_mode(void);
void pager_set_music_mode(int mode);
extern int pager_vibration;

#endif
