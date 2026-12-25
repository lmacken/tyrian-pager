// pager_pilot.c - somebody to play the game, for the tests and the pictures
//
// Only in the build without hardware (pager_headless.c). It looks at where the
// shots and the ships will be in a moment, stays out of their way, and gets
// below something that can be shot.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "episodes.h"
#include "player.h"
#include "varz.h"
#include "pager.h"
#include "pager_pilot.h"

static int outfit[10], outfitted;

// What the ship has: front gun, its power, rear gun, its power, ship,
// generator, shield, left and right sidekick, special. 0 leaves it as it is.
void pilot_outfit(const char *list)
{
	char *end;
	int i;

	for (i = 0; i < 10 && *list; i++) {
		outfit[i] = strtol(list, &end, 10);
		list = *end ? end + 1 : end;
	}
	outfitted = 1;
}

static void put(Uint8 *to, int v) { if (v) *to = v; }

void pilot_every_picture(int god)
{
	PlayerItems *it = &player[0].items;

	if (outfitted) {
		put(&it->weapon[FRONT_WEAPON].id, outfit[0]);
		put(&it->weapon[FRONT_WEAPON].power, outfit[1]);
		put(&it->weapon[REAR_WEAPON].id, outfit[2]);
		put(&it->weapon[REAR_WEAPON].power, outfit[3]);
		put(&it->ship, outfit[4]);
		put(&it->generator, outfit[5]);
		put(&it->shield, outfit[6]);
		put(&it->sidekick[LEFT_SIDEKICK], outfit[7]);
		put(&it->sidekick[RIGHT_SIDEKICK], outfit[8]);
		put(&it->special, outfit[9]);
	}
	// (the game's own way of not dying says so all over the picture)
	if (god && player[0].is_alive && player[0].initial_armor) {
		player[0].armor = player[0].initial_armor;
		player[0].shield = player[0].shield_max;
	}
}

void pilot_list(void)
{
	int i;

	for (i = 1; i <= PORT_NUM; i++) printf("gun %d %s\n", i, weaponPort[i].name);
	for (i = 1; i <= SHIP_NUM; i++) printf("ship %d %s\n", i, ships[i].name);
	for (i = 1; i <= POWER_NUM; i++) printf("generator %d %s\n", i, powerSys[i].name);
	for (i = 1; i <= SHIELD_NUM; i++) printf("shield %d %s\n", i, shields[i].name);
	for (i = 1; i <= OPTION_NUM; i++) printf("sidekick %d %s\n", i, options[i].name);
	for (i = 1; i <= SPECIAL_NUM; i++) printf("special %d %s\n", i, special[i].name);
}

static int near(int a, int b, int by) { return abs(a - b) < by; }

// How bad it would be to fly to there from here. 5 pixels a picture is about
// what the ship does.
static int badness(int cx, int cy)
{
	const int x = player[0].x, y = player[0].y;
	const int way = MAX(abs(cx - x), abs(cy - y)) / 5 + 1;
	int cost = abs(cx - x) / 4 + abs(cy - y) / 4 + abs(cy - 122) / 3 + abs(cx - 145) / 12;
	int z, t, prize = 0;

	for (t = 2; t <= 18; t += 2) {
		const int sx = t >= way ? cx : x + (cx - x) * t / way, sy = t >= way ? cy : y + (cy - y) * t / way;

		for (z = 0; z < ENEMY_SHOT_MAX; z++)
			if (!enemyShotAvail[z]
			    && near(enemyShot[z].sx + enemyShot[z].sxm * t, sx, 16)
			    && near(enemyShot[z].sy + enemyShot[z].sym * t, sy, 17))
				cost += 1600 / (t + 4);
		for (z = 0; z < 100; z++)
			if (enemyAvail[z] == 0 && !enemy[z].enemyground && !enemy[z].scoreitem
			    && near(enemy[z].ex + enemy[z].mapoffset + enemy[z].exc * t, sx, 26)
			    && near(enemy[z].ey + enemy[z].eyc * t, sy, 26))
				cost += 1200 / (t + 4);
	}
	for (z = 0; z < 100; z++) {
		const int ex = enemy[z].ex + enemy[z].mapoffset + enemy[z].exc * way, ey = enemy[z].ey;

		if (enemyAvail[z] == 1 || ex < 0 || ex > 290 || ey < -10 || ey > 190) continue;
		if (enemy[z].scoreitem) {
			if (near(ex, cx, 14) && near(ey, cy, 16)) prize += 45;
		} else if (enemyAvail[z] == 0 && enemy[z].armorleft && enemy[z].armorleft < 255 && ey < cy - 12)
			prize = MAX(prize, 60 - 2 * abs(ex - cx) + (ey > 20 ? 10 : 0) + enemy[z].armorleft / 12);
	}
	return cost - prize;
}

// The buttons to hold now, a bit for each
unsigned pilot_fly(unsigned seed)
{
	static int to_x = 145, to_y = 122, since;
	static unsigned rnd;
	unsigned b = 1u << PB_RED;
	int cx, cy, c, best = badness(to_x, to_y) - 12;     // (it does not change its mind for nothing)

	for (cx = 44; cx <= 252; cx += 13)
		for (cy = 60; cy <= 155; cy += 19)
		{
			c = badness(cx, cy);
			if (seed > 1) {         // (another seed, another flight)
				rnd = (rnd ? rnd : seed) * 1103515245u + 12345;
				c += rnd >> 16 & 15;
			}
			if (c < best) {
				best = c;
				to_x = cx;
				to_y = cy;
			}
		}
	if (to_x < player[0].x - 5) b |= 1u << PB_LEFT;
	if (to_x > player[0].x + 5) b |= 1u << PB_RIGHT;
	if (to_y < player[0].y - 5) b |= 1u << PB_UP;
	if (to_y > player[0].y + 5) b |= 1u << PB_DOWN;
	if (++since % 40 < 4) b |= 1u << PB_GREEN;
	return b;
}
