// pager_game.h - what the game's own files take from pager_game.c
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.
#ifndef PAGER_GAME_H
#define PAGER_GAME_H

extern int pager_demo;          // the demo to play and end with, or 0
extern int pager_music_given;   // on the command line: the settings do not change it

// under the line for a name, which the D-pad writes (pager_input.c)
extern const char *const pager_writing_help[2];

#endif
