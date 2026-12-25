// opl.h - the sound chip that the music player writes to (in place of the
// game's own opl.h): see pager_music.c.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.
#ifndef OPL_H
#define OPL_H

#include <stdint.h>

void pager_opl_init(void);
void pager_opl_write(int reg, int val);
// A drum is about to be struck on this channel: General MIDI's number for it,
// or -1 for any other instrument, and how loud, 0 to 63 in the chip's steps.
void pager_opl_drum(int channel, int note, int volume);

#define opl_init() pager_opl_init()
#define opl_write(reg, val) pager_opl_write(reg, val)

// For the mixer: n samples of music, added to acc. Returns their peak.
int32_t pager_music_render(int32_t *acc, int n);
// Drums that do not go through the music's clipper, added after it.
void pager_music_drums(int32_t *acc, int n);
void pager_music_reset(void);

#endif
