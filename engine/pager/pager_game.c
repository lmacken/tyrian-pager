// pager_game.c - where the port and the game meet
//
//   --demo N          play that one of the game's five demos at once, and end
//   --music MODE      0 sound chip, 1 beeps, 2 beeps and drums, 3 off
//   --god 1           nothing can harm the ship: for the tests
//   --song N          whatever music the game asks for, play this
//   --fxdrive PCT, --musdrive PCT, --duck PCT    see pager_sound.c
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "demo.h"
#include "episodes.h"
#include "mtrand.h"
#include "player.h"
#include "tyrian2.h"
#include "varz.h"
#include "pager.h"
#include "pager_sound.h"
#include "pager_game.h"

const char *const pager_writing_help[2] = {
	"Up and down: the letter", "Right: the next   Left: erase"
};
int pager_vibration = 1;
int pager_demo;
static int god;

void pager_args(int *argc, char **argv)
{
	static const struct { const char *name; int *to; } opts[] = {
		{ "--demo", &pager_demo }, { "--fxdrive", &pager_fx_drive },
		{ "--musdrive", &pager_music_drive }, { "--duck", &pager_duck }, { "--song", &pager_song }, { "--god", &god },
	};
	enum { NOPTS = sizeof(opts) / sizeof(*opts) };
	int i, j, n = 1;

	*argc = backend_args(*argc, argv);
	for (i = 1; i < *argc; i++) {
		if (!strcmp(argv[i], "--music") && i + 1 < *argc) {
			pager_music_setup(atoi(argv[++i]));
			pager_music_given = 1;
			continue;
		}
		for (j = 0; j < NOPTS && strcmp(argv[i], opts[j].name); j++) { }
		if (j == NOPTS || i + 1 >= *argc) argv[n++] = argv[i];
		else *opts[j].to = atoi(argv[++i]);
	}
	argv[n] = NULL;
	*argc = n;
	mt_srand(backend_seed());
}

int pager_music_given;

const char *pager_state(void)
{
	static char s[200];
	char name[12];
	size_t n = strlen(strncpy(name, levelName, 11));

	name[n < 11 ? n : 11] = '\0';
	while (n && name[n - 1] == ' ') name[--n] = '\0';
	snprintf(s, sizeof(s), "ep %d level %d '%s' at %d ship %d,%d armor %d shield %d cash %lu%s",
		episodeNum, mainLevel, name, curLoc, player[0].x, player[0].y, player[0].armor, player[0].shield,
		(unsigned long)player[0].cash, playDemo ? " demo" : "");
	return s;
}

// The ship was hit: a tap when the shield took it, a buzz when it went through to
// the armor, longer for more damage, and a long one when that was the end of it.
void pager_hurt(int what, int damage)
{
	static uint64_t last;           // tap
	uint64_t now = backend_usec();

	if (god) youAreCheating = true;
	if (!pager_vibration || playDemo || damage <= 0) return;
	if (what == HURT_LOST) backend_vibrate(500);
	else if (what == HURT_ARMOR) backend_vibrate(160 + 15 * (damage < 12 ? damage : 12));
	else if (now - last >= 220000) {        // many shots are still taps, not a hum
		last = now;
		backend_vibrate(90);
	}
}
