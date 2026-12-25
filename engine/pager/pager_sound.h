// pager_sound.h - settings and counters of the mixer (pager_sound.c)
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.
#ifndef PAGER_SOUND_H
#define PAGER_SOUND_H

#include <stdint.h>

extern int pager_fx_drive, pager_music_drive;   // percent, into the clippers
extern int pager_song;                          // play this one whatever the game asks for, or -1
extern int pager_duck;                          // percent of the music left under an effect
void pager_music_setup(int mode);               // as pager_set_music_mode, at any time

struct pager_sound_stats {
	unsigned periods, limited, with_effects, with_music, music_clipped;
	uint64_t music_power;                   // before its clipper
};
extern struct pager_sound_stats pager_sound_stats;

#endif
