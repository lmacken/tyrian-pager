// pager_music.c - Tyrian's music for a buzzer
//
// Tyrian's songs are played by lds_play.c, which writes to the registers of an
// AdLib card's sound chip, an OPL2, 69.5 times a second. What becomes of that
// here are the setups that the Doom port ended up with (i_pagersound.c in
// doomgeneric-pager), where a dozen were compared by ear on a Pager:
//
//   Sound chip     the chip in software: DOSBox's DBOPL, which computes with
//                  integers only, at twice the output rate, because FM makes
//                  overtones that would fold back at half of it. The drums
//                  come from the mixer: noise that fades. The chip's own are
//                  mostly low thumps, which a buzzer cannot play.
//   Beeps          the newest two notes as square waves, two octaves up,
//                  where the buzzer is loud
//   Beeps + drums  and the same drums with them
//
// Which notes are drums the songs say themselves: every instrument has what
// to play in its place on a MIDI synthesizer, and from 128 up that is one of
// General MIDI's drums.
//
// Everything here runs with the mixer's lock held, or with no song playing.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <string.h>

#include "dbopl.h"
#include "opl.h"
#include "pager.h"

const char *const pager_music_names[MUSIC_MODES] = { "Sound chip", "Beeps", "Beeps+drums", "Off" };

static int mode = MUSIC_CHIP;
static Chip chip, chip_at_rest;
static int32_t last_sample;             // of the block before
static uint8_t regs[256];
static int drum_on[9];                  // a drum plays there: the chip does not

int pager_music_mode(void) { return mode; }

// ---- noise that fades: the drums --------------------------------------------------------------

enum { DRUM_NONE, DRUM_TICK, DRUM_CYMBAL, DRUM_TOM, DRUM_SNARE, DRUM_KICK };

// ms, samples per value of the noise (more is duller), percent of the level
static const struct { uint8_t ms, hold, level; } kit[] = {
	[DRUM_TICK] = { 12, 1, 30 }, [DRUM_CYMBAL] = { 45, 1, 30 }, [DRUM_TOM] = { 50, 4, 80 },
	[DRUM_SNARE] = { 60, 2, 85 }, [DRUM_KICK] = { 40, 6, 100 },
};
#define DRUM_PEAK 19000

static struct { int kind, wait, left, total, peak, cnt, cur; } drum;
static int offset;                      // samples into the period, while a song's step runs
static uint32_t lfsr = 0xACE1;

static int drum_kind(int note)
{
	switch (note) {
	case 35: case 36: return DRUM_KICK;
	case 37: case 38: case 39: case 40: return DRUM_SNARE;
	case 41: case 43: case 45: case 47: case 48: case 50: return DRUM_TOM;
	case 46: case 49: case 51: case 52: case 53: case 55: case 57: case 59: return DRUM_CYMBAL;
	}
	return DRUM_TICK;
}

// 0.75 dB a step, as the chip has it: 0 is silence, 63 is 32768
static int amplitude(int volume)
{
	static const uint16_t eighth[8] = { 32768, 30048, 27554, 25268, 23170, 21247, 19484, 17867 };
	int down = 63 - volume;

	return volume <= 0 ? 0 : eighth[down & 7] >> (down >> 3);
}

void pager_opl_drum(int channel, int note, int volume)
{
	int kind;

	drum_on[channel] = 0;
	if (note < 0) return;
	drum_on[channel] = 1;
	if (mode != MUSIC_CHIP && mode != MUSIC_PULSE_DRUMS) return;
	kind = drum_kind(note);
	// one at a time, and a tick does not cut a kick short
	if (drum.left && drum.kind > kind) return;
	drum.kind = kind;
	drum.wait = offset;
	drum.left = drum.total = SND_RATE * kit[kind].ms / 1000;
	// half the steps: what is far softer than the rest is lost on a buzzer
	drum.peak = (DRUM_PEAK * kit[kind].level / 100) * (amplitude((volume + 63) / 2) >> 5) >> 10;
	drum.cnt = 0;
}

void pager_music_drums(int32_t *acc, int n)
{
	int i = drum.wait < n ? drum.wait : n;

	if (!drum.left) return;
	drum.wait -= i;
	for (; i < n && drum.left; i++, drum.left--) {
		if (drum.cnt-- <= 0) {
			lfsr = lfsr >> 1 ^ (-(lfsr & 1) & 0xB400);
			drum.cur = lfsr & 1 ? 1 : -1;
			drum.cnt = kit[drum.kind].hold - 1;
		}
		acc[i] += drum.cur * (drum.peak * drum.left / drum.total);
	}
}

// ---- square waves ------------------------------------------------------------------------------

#define VOICES 2
#define PULSE_PEAK 14000

static struct { int on, releasing, channel, env; unsigned age; uint32_t phase, inc; int level; } voices[VOICES];
static unsigned age;

static void voice_pitch(int v)
{
	static const uint8_t mult[16] = { 1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 20, 24, 24, 30, 30 };  // halves
	static const uint8_t carrier[9] = { 0x03, 0x04, 0x05, 0x0b, 0x0c, 0x0d, 0x13, 0x14, 0x15 };
	int c = voices[v].channel, b = regs[0xb0 + c];
	uint32_t f = regs[0xa0 + c] | (b & 3) << 8;

	// f / 2^20 * 49716 Hz << block, times half of mult, two octaves up: in 1/16 Hz
	f = (uint32_t)((uint64_t)f * 49716 * mult[regs[0x20 + carrier[c]] & 15] * 32 >> (20 - (b >> 2 & 7)));
	if (!f) f = 1;
	while (f < 165 * 16) f <<= 1;
	while (f > 2794 * 16) f >>= 1;
	voices[v].inc = f * (0x10000000u / SND_RATE);
	voices[v].level = PULSE_PEAK * (amplitude(63 - (regs[0x40 + carrier[c]] & 63)) >> 5) >> 10;
}

static void voice_on(int channel)
{
	int i, v = 0;

	for (i = 0; i < VOICES; i++) {
		if (!voices[i].on || voices[i].channel == channel) { v = i; break; }
		if (voices[i].releasing > voices[v].releasing ||
		    (voices[i].releasing == voices[v].releasing && voices[i].age < voices[v].age)) v = i;
	}
	memset(&voices[v], 0, sizeof(voices[v]));
	voices[v].on = 1;
	voices[v].channel = channel;
	voices[v].env = 65536;
	voices[v].age = ++age;
}

// The edge of a square wave rounded off over a sample (PolyBLEP): without
// that, what is above half the rate folds back as a crunch.
static inline int32_t blep(uint32_t t, uint32_t dt, int32_t a)
{
	int32_t x, r;

	if (t < dt) {
		x = (int32_t)(((t >> 10) << 10) / (dt >> 10));
		r = 2 * x - ((x * x) >> 10) - 1024;
	} else if (t > (uint32_t)(0u - dt)) {
		x = -(int32_t)((((0u - t) >> 10) << 10) / (dt >> 10));
		r = ((x * x) >> 10) + 2 * x + 1024;
	} else
		return 0;
	return (a * r) >> 10;
}

static int32_t render_pulse(int32_t *acc, int n)
{
	int32_t peak = 0;
	int v, i;

	for (v = 0; v < VOICES; v++) {
		int32_t a;
		uint32_t phase, inc;

		if (!voices[v].on) continue;
		if (!voices[v].releasing) voice_pitch(v);
		a = (int32_t)((int64_t)voices[v].level * voices[v].env >> 16);
		phase = voices[v].phase;
		inc = voices[v].inc;
		for (i = 0; i < n; i++) {
			int32_t o = phase < 0x80000000u ? a : -a;
			o += blep(phase, inc, a);
			o -= blep(phase - 0x80000000u, inc, a);
			acc[i] += o;
			phase += inc;
		}
		voices[v].phase = phase;
		if (a > peak) peak = a;
	}
	return peak;
}

// once a period: a struck note that fades to a level, and fast once let go
static void envelopes(void)
{
	int v;

	for (v = 0; v < VOICES; v++) {
		if (!voices[v].on) continue;
		if (voices[v].releasing) {
			voices[v].env -= voices[v].env >> 1;
			if (voices[v].env < 1500) voices[v].on = 0;
		} else
			voices[v].env -= (voices[v].env - 36000) >> 4;
	}
}

// ---- the chip ----------------------------------------------------------------------------------------

void pager_opl_init(void)
{
	static int ready;

	// The tables take floating point, which the Pager's processor does not
	// have: once is enough.
	if (!ready) {
		DBOPL_InitTables();
		Chip__Chip(&chip_at_rest);
		Chip__Setup(&chip_at_rest, SND_RATE * 2);
		ready = 1;
	}
	chip = chip_at_rest;
	last_sample = 0;
	memset(regs, 0, sizeof(regs));
	memset(drum_on, 0, sizeof(drum_on));
	memset(voices, 0, sizeof(voices));
	drum.left = 0;
}

void pager_opl_write(int reg, int val)
{
	int c = reg - 0xb0;

	if (c >= 0 && c < 9) {
		if (drum_on[c]) val &= ~0x20;           // the mixer plays that one
		if (mode != MUSIC_CHIP && (val ^ regs[reg]) & 0x20) {
			if (val & 0x20) voice_on(c);
			else {
				int v;
				for (v = 0; v < VOICES; v++)
					if (voices[v].on && voices[v].channel == c) voices[v].releasing = 1;
			}
		}
	}
	regs[reg & 255] = val;
	if (mode == MUSIC_CHIP)
		Chip__WriteReg(&chip, reg, val);
}

void pager_music_reset(void)
{
	last_sample = 0;
	drum.left = 0;
}

void pager_set_music_mode(int m)
{
	int i;

	if (m < 0 || m >= MUSIC_MODES || m == mode) return;
	mode = m;
	if (m == MUSIC_CHIP) {                  // it has missed what was written until now
		chip = chip_at_rest;
		for (i = 1; i < 256; i++)
			if (i < 0xb0 || i > 0xb8) Chip__WriteReg(&chip, i, regs[i]);
	}
	for (i = 0; i < 9; i++) regs[0xb0 + i] &= ~0x20;
	memset(voices, 0, sizeof(voices));
	pager_music_reset();
}

// A loud passage of the chip's comes out just under full scale at this
#define CHIP_GAIN 4

static int32_t render_chip(int32_t *acc, int n)
{
	static int32_t buf[SND_PERIOD * 2];
	int32_t prev = last_sample, peak = 0;
	int i;

	Chip__GenerateBlock2(&chip, n * 2, buf);
	for (i = 0; i < n; i++) {
		// [1 2 1] / 4: nothing at the chip's half rate, -3 dB at ours
		int32_t s = (prev + 2 * buf[2 * i] + buf[2 * i + 1]) >> 2, m = s < 0 ? -s : s;

		prev = buf[2 * i + 1];
		if (m > peak) peak = m;
		acc[i] += s * CHIP_GAIN;
	}
	last_sample = prev;
	return peak;
}

// ---- the song's steps ---------------------------------------------------------------------------------

int lds_update(void);

// 69.5 steps a second: 230 samples and 30/139 of one
#define STEP      (2 * SND_RATE / 139)
#define STEP_REST (2 * SND_RATE % 139)

int32_t pager_music_render(int32_t *acc, int n)
{
	static int until, rest;
	int32_t peak = 0;
	int done = 0;

	while (done < n) {
		int k;
		int32_t p;

		if (until == 0) {
			offset = done;
			lds_update();
			offset = 0;
			until = STEP;
			rest += STEP_REST;
			if (rest >= 139) {
				rest -= 139;
				until++;
			}
		}
		k = until < n - done ? until : n - done;
		p = mode == MUSIC_CHIP ? render_chip(acc + done, k) : render_pulse(acc + done, k);
		if (p > peak) peak = p;
		done += k;
		until -= k;
	}
	if (mode != MUSIC_CHIP) envelopes();
	return peak;
}
