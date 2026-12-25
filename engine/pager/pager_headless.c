// pager_headless.c - Tyrian without a Pager, for the tests
//
// Runs the whole game, the panel's image included, with no hardware and with a
// clock of its own that only moves when the game waits. So a run is the same
// run every time, on any machine, however slow the emulator is. What these
// options count in is pictures that the game shows, the first being 0. (Where it
// waits and shows none, every fifth of a second is one.)
//
//   --frames N          stop after N pictures
//   --seconds N         or when N seconds have passed on its clock
//   --buttons F:BUTTON[:N],..   press one at picture F, for N pictures (default 3)
//   --keys F:CODE[:N],..        the same for a USB keyboard's keys, by Linux's numbers
//   --type "STEP ..."   one after another, whatever the pictures' numbers are:
//                       BUTTON[:N]  when the picture stands still (or long after),
//                                   press it, for N pictures (default 3)
//                       +BUTTON[:N] the same at once
//                       -N          wait N pictures
//                       .NAME       write the picture that is shown, as NAME.ppm
//   --monkey SEED       press buttons at random, the same ones for a seed
//   --after F           but not before picture F
//   --pilot SEED        instead of that, somebody who can fly (pager_pilot.c), and
//                       in a menu takes what is offered; steadiest with 1
//   --skip N            the pilot leaves a level after N pictures, with the game's
//                       own keys for that (F2 F6 F7)
//   --find NAME         and at once when it is not this one
//   --outfit N,N,..     what the ship has, see pager_pilot.c; or: list
//   --refill 1          the pilot's armor and shield are always full
//   --dump F,..         write what the panel is sent as DIR/frame-F.ppm, turned
//                       the way it is looked at
//   --every N           and every Nth
//   --dumpdir DIR       (default .)
//   --hash N            every N pictures, a line with a hash of the image and
//                       the state of the game; -1: a line for each step of --type
//   --sndout FILE       write what the buzzer is sent, as a WAV
//   --vibrate           a line for each time the motor runs
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <linux/input-event-codes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "pager.h"
#include "pager_pilot.h"
#include "pager_sound.h"

// Three images in turn, as on the Pager: the one being drawn still has what
// was shown three pictures ago.
static panel_image images[3] __attribute__((aligned(32)));
static panel_image *panel = &images[0];
static uint64_t vclock;                 // microseconds
static int frames, began;

static int opt_frames = -1, opt_seconds, opt_hash, opt_every, opt_vibrate;
static unsigned opt_monkey;
static int opt_after, opt_pilot, opt_skip, opt_refill, opt_list;
static const char *opt_find;
static const char *opt_dumpdir = ".", *opt_sndout;

static const char *script;              // what is left of --type
static int script_free, still_since;   // the next step is not before; the picture is the same since

static struct event { int at, len, code, keyboard, down; } *events;
static int nevents;
static int *dumps, ndumps;

static const char *buttons[PB_COUNT] = { "up", "down", "left", "right", "red", "green", "power" };
static const int button_codes[PB_COUNT] =
	{ KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, BTN_SOUTH, BTN_EAST, KEY_POWER };

static void die(const char *what, const char *arg)
{
	fprintf(stderr, "tyrian: %s: %s\n", what, arg);
	exit(2);
}

static void add_events(const char *arg, int keyboard)
{
	char *item, *save = NULL, *list = strdup(arg), *all = list;
	int i;

	for (item = strtok_r(list, ",", &save); item; item = strtok_r(NULL, ",", &save)) {
		char name[32];
		struct event e = { 0, 3, 0, keyboard, 0 };

		if (sscanf(item, "%d:%31[^:]:%d", &e.at, name, &e.len) < 2) die("not FRAME:NAME[:FRAMES]", item);
		if (keyboard) e.code = atoi(name);
		else {
			for (i = 0; i < PB_COUNT && strcasecmp(name, buttons[i]); i++) { }
			if (i == PB_COUNT) die("no such button", name);
			e.code = button_codes[i];
		}
		events = realloc(events, (nevents + 1) * sizeof(*events));
		events[nevents++] = e;
	}
	free(all);
}

int backend_args(int argc, char **argv)
{
	int i, n = 1;

	for (i = 1; i < argc; i++) {
		char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : "", *s;

		if (!strcmp(a, "--vibrate")) { opt_vibrate = 1; continue; }
		if (!strcmp(a, "--frames")) opt_frames = atoi(v);
		else if (!strcmp(a, "--seconds")) opt_seconds = atoi(v);
		else if (!strcmp(a, "--buttons")) add_events(v, 0);
		else if (!strcmp(a, "--keys")) add_events(v, 1);
		else if (!strcmp(a, "--type")) script = v;
		else if (!strcmp(a, "--monkey")) opt_monkey = atoi(v);
		else if (!strcmp(a, "--pilot")) opt_pilot = atoi(v);
		else if (!strcmp(a, "--find")) opt_find = v;
		else if (!strcmp(a, "--refill")) opt_refill = atoi(v);
		else if (!strcmp(a, "--outfit")) {
			if (!(opt_list = !strcmp(v, "list"))) pilot_outfit(v);
		}
		else if (!strcmp(a, "--skip")) opt_skip = atoi(v);
		else if (!strcmp(a, "--after")) opt_after = atoi(v);
		else if (!strcmp(a, "--hash")) opt_hash = atoi(v);
		else if (!strcmp(a, "--every")) opt_every = atoi(v);
		else if (!strcmp(a, "--dumpdir")) opt_dumpdir = v;
		else if (!strcmp(a, "--sndout")) opt_sndout = v;
		else if (!strcmp(a, "--dump")) {
			for (s = v; s; s = strchr(s, ',') ? strchr(s, ',') + 1 : NULL) {
				dumps = realloc(dumps, (ndumps + 1) * sizeof(int));
				dumps[ndumps++] = atoi(s);
			}
		} else { argv[n++] = a; continue; }
		i++;
	}
	argv[n] = NULL;
	return n;
}

unsigned long backend_seed(void) { return 1; }

// ---- sound -------------------------------------------------------------------------

static FILE *wav;
static uint32_t wav_samples;
static int snd_on;
static uint64_t snd_due;                // in samples * 1000000

static void wav_header(void)
{
	uint32_t bytes = wav_samples * 2, v[11] = {
		0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x00010001,
		SND_RATE, SND_RATE * 2, 0x00100002, 0x61746164, bytes };

	fseek(wav, 0, SEEK_SET);
	fwrite(v, 4, 11, wav);
}

int backend_sound_init(void)
{
	if (opt_sndout && !wav) {
		wav = fopen(opt_sndout, "wb");
		if (!wav) die("cannot write", opt_sndout);
		wav_header();
	}
	snd_on = 1;
	return 0;
}

void backend_sound_exit(void) { snd_on = 0; }

static void sound_advance(unsigned us)
{
	int16_t out[SND_PERIOD];

	if (!snd_on) return;
	snd_due += (uint64_t)us * SND_RATE;
	while (snd_due >= (uint64_t)SND_PERIOD * 1000000) {
		snd_due -= (uint64_t)SND_PERIOD * 1000000;
		pager_sound_period(out);
		if (wav) {
			fwrite(out, 2, SND_PERIOD, wav);
			wav_samples += SND_PERIOD;
		}
	}
}

// ---- the clock -------------------------------------------------------------------------

static unsigned looks;                  // at the clock, since it last moved
static uint64_t shown_at;               // when the last picture was

static void next_frame(void)
{
	shown_at = vclock;
	frames++;
	if (opt_frames >= 0 && frames >= opt_frames) {
		printf("end %d %s\n", frames, pager_state());
		exit(0);
	}
}

void backend_sleep(unsigned usec)
{
	looks = 0;
	vclock += usec;
	sound_advance(usec);
	// the game waits for a button and shows nothing new: that counts as well
	if (vclock - shown_at > 200000) next_frame();
	if (opt_seconds && vclock >= opt_seconds * 1000000ull) {
		printf("end %d %s\n", frames, pager_state());
		exit(0);
	}
}

uint64_t backend_usec(void)
{
	// a loop that waits for the clock without sleeping has to come to an end
	if (++looks > 100000) backend_sleep(1000);
	return vclock;
}

// ---- the rest ------------------------------------------------------------------------

void backend_init(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	began = 1;
}

void backend_exit(void)
{
	if (wav) {
		wav_header();
		fclose(wav);
		wav = NULL;
		printf("sound %u limited %u effects %u music %u clipped %u rms %.0f\n", pager_sound_stats.periods,
			pager_sound_stats.limited, pager_sound_stats.with_effects, pager_sound_stats.with_music,
			pager_sound_stats.music_clipped, sqrt((double)pager_sound_stats.music_power
				/ (pager_sound_stats.with_music * (double)SND_PERIOD + 1)));
	}
	if (began) fflush(stdout);
}

static unsigned monkey_rand(void)
{
	static unsigned s;

	if (!s) s = opt_monkey * 2654435761u + 1;
	s ^= s << 13; s ^= s >> 17; s ^= s << 5;
	return s;
}

static void monkey(void)
{
	static const unsigned char pick[] = {
		PB_UP, PB_UP, PB_DOWN, PB_DOWN, PB_LEFT, PB_LEFT, PB_RIGHT, PB_RIGHT,
		PB_RED, PB_RED, PB_RED, PB_GREEN, PB_GREEN, PB_GREEN, PB_GREEN, PB_POWER };
	static int until[PB_COUNT];
	int i, b;

	for (i = 0; i < PB_COUNT; i++)
		if (until[i] && frames >= until[i]) {
			until[i] = 0;
			pager_event(0, button_codes[i], 0);
		}
	if (monkey_rand() % 4 == 0) {
		b = pick[monkey_rand() % sizeof(pick)];
		// Red goes back in a menu, and from the title out of the game: seldom
		if (b == PB_RED && !pager_flying() && monkey_rand() % 12) b = PB_GREEN;
		if (!until[b]) {
			until[b] = frames + 1 + monkey_rand() % (b == PB_RED ? 90 : b == PB_POWER ? 25 : 15);
			pager_event(0, button_codes[b], 1);
		}
	}
}

static void pilot(void)
{
	static int since, was;
	unsigned now;
	int i, skip = opt_skip, on = 0;

	if (opt_list && pager_flying()) {
		pilot_list();
		exit(0);
	}
	pilot_every_picture(opt_refill);
	if (opt_find) {
		char name[40];

		snprintf(name, sizeof(name), "'%s'", opt_find);
		if (!strstr(pager_state(), name)) skip = 30;
	}
	if (!pager_flying()) {
		since = frames;
		now = frames % 20 < 3 ? 1u << PB_GREEN : 0;
	} else
		now = pilot_fly(opt_pilot);
	if (skip) {
		on = frames - since > skip && frames - since < skip + 20;
		if (frames - since > skip + 60) since = frames;
	}
	pager_event(1, KEY_F2, on);
	pager_event(1, KEY_F6, on);
	pager_event(1, KEY_F7, on);
	for (i = 0; i < PB_COUNT; i++)
		if ((now ^ was) >> i & 1) pager_event(0, button_codes[i], now >> i & 1);
	was = now;
}

static int type_until[PB_COUNT];
static panel_image *shown = &images[0];
static void dump(const char *as);

static void type_steps(void)
{
	char word[40];
	int i, n, b, at_once;

	for (i = 0; i < PB_COUNT; i++)
		if (type_until[i] && frames >= type_until[i]) {
			type_until[i] = 0;
			pager_event(0, button_codes[i], 0);
		}
	while (script && frames >= script_free) {
		if (sscanf(script, " %39s%n", word, &n) < 1) {
			printf("typed at %d %s\n", frames, pager_state());
			script = NULL;
			break;
		}
		at_once = word[0] == '+';
		if (!at_once && word[0] != '-' && frames - still_since < 8 && frames < script_free + (pager_flying() ? 50 : 120)) break;
		script += n;
		if (opt_hash < 0) printf("step %d at %.1f s %s still %d %s\n", frames, vclock / 1e6, word, frames - still_since, pager_state());
		if (word[0] == '-') script_free = frames + atoi(word + 1);
		else if (word[0] == '.') dump(word + 1);
		else {
			char *len = strchr(word, ':');

			if (len) *len++ = '\0';
			for (b = 0; b < PB_COUNT && strcmp(word + at_once, buttons[b]); b++) { }
			if (b == PB_COUNT) die("no such button", word);
			type_until[b] = frames + (len ? atoi(len) : 3);
			pager_event(0, button_codes[b], 1);
			if (!at_once) script_free = type_until[b] + 5;
		}
	}
}

void backend_poll(void)
{
	static int done = -1;
	int i;

	type_steps();

	for (i = 0; i < nevents; i++) {
		struct event *e = &events[i];
		int on = frames >= e->at && frames < e->at + e->len;

		if (on == e->down) continue;
		e->down = on;
		pager_event(e->keyboard, e->code, on);
	}
	if (opt_monkey && !script && frames >= opt_after && done != frames) {
		done = frames;
		monkey();
	}
	if (opt_pilot && !script && done != frames) {
		done = frames;
		pilot();
	}
}

panel_image *backend_frame(void) { return panel; }

static uint32_t panel_hash(void)
{
	const uint16_t *p = (const uint16_t *)panel;
	uint32_t h = 2166136261u;
	int i;

	for (i = 0; i < COLS * PANEL_W; i++)
		h = (h ^ p[i]) * 16777619u;
	return h;
}

static int is_black(void)
{
	const uint16_t *p = (const uint16_t *)panel;
	int i;

	for (i = 0; i < COLS * PANEL_W; i++)
		if (p[i]) return 0;
	return 1;
}

static void dump(const char *as)
{
	char name[512];
	static unsigned char row[PANEL_H * 3];
	int x, y;
	FILE *f;

	if (as) snprintf(name, sizeof(name), "%s/%s.ppm", opt_dumpdir, as);
	else snprintf(name, sizeof(name), "%s/frame-%d.ppm", opt_dumpdir, frames);
	f = fopen(name, "wb");
	if (!f) die("cannot write", name);
	fprintf(f, "P6\n%d %d\n255\n", PANEL_H, PANEL_W);
	for (y = 0; y < PANEL_W; y++) {
		for (x = 0; x < PANEL_H; x++) {
			unsigned v = x < COL0 || x >= COL0 + COLS ? 0 : (*shown)[x - COL0][PANEL_W - 1 - y];
			row[x * 3]     = (v >> 11) * 255 / 31;
			row[x * 3 + 1] = ((v >> 5) & 63) * 255 / 63;
			row[x * 3 + 2] = (v & 31) * 255 / 31;
		}
		fwrite(row, 1, sizeof(row), f);
	}
	fclose(f);
}

void backend_present(void)
{
	static int turn;
	int i, want = opt_every && frames % opt_every == 0;

	shown = panel;
	if (opt_hash > 0 && frames % opt_hash == 0)
		printf("hash %d %08x %s\n", frames, panel_hash(), pager_state());
	for (i = 0; i < ndumps; i++)
		want |= dumps[i] == frames;
	if (want) dump(NULL);
	if (script) {
		static uint32_t last;
		uint32_t h = panel_hash();

		if (h != last || is_black()) still_since = frames;  // (black: on the way to somewhere)
		last = h;
	}
	turn = (turn + 1) % 3;
	panel = &images[turn];
	next_frame();
}

void backend_vibrate(int ms)
{
	if (opt_vibrate) printf("vibrate %d %d\n", frames, ms);
}
