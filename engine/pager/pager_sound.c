// pager_sound.c - effects and music for the Pager's buzzer (in place of loudness.c)
//
// A piezo buzzer has no bass: next to nothing comes out of it below 1 kHz, and
// it is loud between 2 and 4. So nothing here is played as it is. This is the
// chain that the Doom port found (i_pagersound.c in doomgeneric-pager, with
// its reasons):
//
//   effects  into a clipper, which turns what is too low to hear into
//            harmonics that are not
//   music    without its bass first, which the buzzer cannot play and which
//            would only push the rest about; then into a clipper of its own;
//            then its drums; and softer while an effect plays
//   both     a high-pass at 1 kHz, 12 dB more around 2.7 kHz, and a soft
//            limit at full scale
//
// Integers only, but for a table made at the start: the Pager's processor has
// no floating point.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <assert.h>
#include <math.h>
#include <pthread.h>

#include "file.h"
#include "lds_play.h"
#include "logging.h"
#include "loudness.h"
#include "nortsong.h"
#include "opentyr.h"
#include "opl.h"
#include "sndmast.h"
#include "pager.h"
#include "pager_sound.h"

int audioSampleRate = SND_RATE;
bool music_stopped = true;
unsigned int song_playing = 0;
bool audio_disabled = false, music_disabled = false, samples_disabled = false;

int pager_fx_drive = 650, pager_music_drive = 100, pager_duck = 90, pager_song = -1;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static int ready;

static Uint8 musicVolume = 255, sampleVolume = 255;
static Sint32 volumeFactorTable[256];           // Q12; 30 dB from one end to the other

#define CHANNEL_COUNT 8
#define CHANNEL_VOLUME_LEVELS 8
static struct { const Sint16 *samples; size_t left; int vol, voice; } channels[CHANNEL_COUNT];

// ---- shaping ---------------------------------------------------------------------------------

#define SHIFT    13             // the filters' coefficients are Q13
#define FX_CLIP  28000
#define MUS_CLIP 24000

typedef struct { int32_t b0, b1, b2, a1, a2, x1, x2, y1, y2; } biquad;

// RBJ cookbook filters for 16 kHz, worked out beforehand:
//   high-pass, 1000 Hz, Q 0.7071
//   peaking,   2700 Hz, Q 1.41, +12 dB
#define HIGHPASS { 6202, -12404, 6202, -11913, 4703, 0, 0, 0, 0 }
#define BOOST    { 11470, -6931, 2714, -6931, 5992, 0, 0, 0, 0 }
static biquad highpass = HIGHPASS, boost = BOOST, music_highpass = HIGHPASS;

static inline int32_t run(biquad *q, int32_t x)
{
	int64_t acc = (int64_t)q->b0 * x + (int64_t)q->b1 * q->x1 + (int64_t)q->b2 * q->x2
	            - (int64_t)q->a1 * q->y1 - (int64_t)q->a2 * q->y2;
	int32_t y = (int32_t)(acc >> SHIFT);

	q->x2 = q->x1; q->x1 = x;
	q->y2 = q->y1; q->y1 = y;
	return y;
}

static inline int32_t clip(int32_t y, int32_t most)
{
	return y > most ? most : y < -most ? -most : y;
}

// ---- the mixer --------------------------------------------------------------------------------

// How far each of the 41 songs is turned up (percent) before the clipper. After
// the high-pass they differ by a factor of five, and one setting for all, as
// the Doom port has, would leave some too soft to hear and clip others to a
// rasp. Worked out with that port's model of the buzzer (its tools/
// buzzer-model.sh, from recordings), for the same loudness as its music has.
static const Uint16 song_drive[41] = {
	333, 292, 346, 537, 699, 220, 250, 272, 168, 372,
	899, 248, 574, 178, 368, 349, 286, 175, 151, 321,
	267, 600, 358, 337, 1314, 621, 319, 240, 346, 458,
	1547, 469, 131, 191, 215, 157, 227, 125, 223, 448,
	194,
};

struct pager_sound_stats pager_sound_stats;

static int speaking;                    // one of the effects is a voice

static int mix_effects(int32_t *acc)
{
	Sint32 factor = volumeFactorTable[sampleVolume];
	int32_t peak = 0;
	int c, i, any = 0;

	speaking = 0;
	if (samples_disabled) return 0;
	for (c = 0; c < CHANNEL_COUNT; c++) {
		const Sint16 *s = channels[c].samples;
		int n = channels[c].left < SND_PERIOD ? (int)channels[c].left : SND_PERIOD;
		int32_t f = factor * (channels[c].vol + 1) / CHANNEL_VOLUME_LEVELS;

		if (!n) continue;
		channels[c].samples += n;
		channels[c].left -= n;
		if (!sampleVolume) continue;
		any = 1;
		speaking |= channels[c].voice;
		for (i = 0; i < n; i++)
			acc[i] += s[i] * f >> 12;
	}
	if (!any) return 0;
	for (i = 0; i < SND_PERIOD; i++) {
		int32_t y = clip(acc[i] * (pager_fx_drive * 64 / 100) >> 6, FX_CLIP), m = y < 0 ? -y : y;

		acc[i] = y;
		if (m > peak) peak = m;
	}
	return peak ? peak : 1;
}

#define DUCK_FROM 1500          // effects quieter than this do not make the music softer

static int mix_music(int32_t *acc, int32_t effects)
{
	static int32_t mus[SND_PERIOD];
	static int32_t gain = 4096;
	static int quiet;
	int32_t want, step, level, drive;
	int i;

	// Music that is off costs nothing, and the song waits where it is.
	if (music_disabled || music_stopped || !musicVolume || pager_music_mode() == MUSIC_OFF)
		return 0;

	memset(mus, 0, sizeof(mus));
	if (pager_music_render(mus, SND_PERIOD) || playing) quiet = 0;
	else if (quiet < SND_RATE) quiet += SND_PERIOD;
	if (quiet >= SND_RATE) return 0;        // the song is over, and has rung out

	drive = song_drive[song_playing % 41] * pager_music_drive * 4 / 25 / 100;
	if (pager_music_mode() == MUSIC_CHIP)
		for (i = 0; i < SND_PERIOD; i++) {
			int32_t y = run(&music_highpass, mus[i]);

			pager_sound_stats.music_power += (uint64_t)((int64_t)y * y);
			y = y * drive >> 4;
			mus[i] = clip(y, MUS_CLIP);
			pager_sound_stats.music_clipped += mus[i] != y;
		}
	pager_music_drums(mus, SND_PERIOD);

	// Out of an effect's way at once, and back over a tenth of a second. Not
	// far: the ship fires most of the time. But a voice has something to say.
	want = effects > DUCK_FROM ? 4096 * (speaking ? pager_duck / 2 : pager_duck) / 100 : 4096;
	step = (want < gain ? (want - gain) / 2 : (want - gain + 15) / 16);
	level = volumeFactorTable[musicVolume];
	for (i = 0; i < SND_PERIOD; i++)
		acc[i] += (mus[i] * ((gain + step * i / SND_PERIOD) >> 2) >> 10) * (level >> 2) >> 10;
	gain += step;
	return 1;
}

int pager_sound_period(int16_t *out)
{
	static int32_t acc[SND_PERIOD];
	static int tail;                // periods until the filters have rung out
	struct pager_sound_stats *st = &pager_sound_stats;
	int32_t effects;
	int i, music;

	memset(acc, 0, sizeof(acc));
	pthread_mutex_lock(&lock);
	effects = mix_effects(acc);
	music = mix_music(acc, effects);
	pthread_mutex_unlock(&lock);

	if (effects || music) tail = 3;
	else if (tail) tail--;
	if (!tail) {
		memset(out, 0, SND_PERIOD * 2);
		return 0;
	}
	for (i = 0; i < SND_PERIOD; i++) {
		int32_t y = run(&boost, run(&highpass, acc[i]));

		if (y > 23000) {
			y = 23000 + (y - 23000) / 4;
			if (y > 32767) y = 32767;
			st->limited++;
		} else if (y < -23000) {
			y = -23000 + (y + 23000) / 4;
			if (y < -32767) y = -32767;
			st->limited++;
		}
		out[i] = y;
	}
	st->periods++;
	st->with_effects += effects > DUCK_FROM;
	st->with_music += music;
	return 1;
}

void pager_sound_wait(void)
{
	pthread_mutex_lock(&lock);
	pthread_cond_wait(&wake, &lock);
	pthread_mutex_unlock(&lock);
}

// ---- what the game calls ------------------------------------------------------------------------

#define LOCK   pthread_mutex_lock(&lock)
#define UNLOCK pthread_cond_signal(&wake); pthread_mutex_unlock(&lock)

bool init_audio(void)
{
	int i;

	if (audio_disabled)
		return false;
	for (i = 1; i < 256; i++)
		volumeFactorTable[i] = (Sint32)(powf(10, (255 - i) * (-30.0f / (20.0f * 255))) * 4096);
	opl_init();
	if (!ready && backend_sound_init() < 0) {
		audio_disabled = true;
		return false;
	}
	ready = 1;
	return true;
}

void deinit_audio(void)
{
	if (audio_disabled || !ready)
		return;
	backend_sound_exit();
	ready = 0;
	memset(channels, 0, sizeof(channels));
	lds_free();
}

static void load_song(unsigned int song_num)  // FKA NortSong.loadSong
{
	static Uint32 *positions;
	static Uint16 count;
	const char *filename = "music.mus";
	File file = dataFileOpen(filename, "rb");
	size_t size;
	void *data;
	int i;

	if (file.error) {
		logFatal("Failed to open file '%s': %s", filename, fileGetError(&file));
		exit(EXIT_FAILURE);
	}
	if (!positions) {
		count = fileReadU16(&file);
		positions = malloc(sizeof(*positions) * (count + 1));
		for (i = 0; i < count; i++)
			positions[i] = fileReadU32(&file);
		positions[count] = fileGetLength(&file);
	}
	if (song_num >= count) {
		logError("Attempted to load song %u, which does not exist.", song_num);
		fileClose(&file);
		return;
	}
	size = positions[song_num + 1] > positions[song_num] ? positions[song_num + 1] - positions[song_num] : 0;
	fileSetPosition(&file, positions[song_num]);
	data = malloc(size);
	fileReadExactly(&file, data, size);
	if (file.error)
		logError("Failed to read from file '%s': %s", filename, fileGetError(&file));
	fileClose(&file);
	if (!lds_load(data, size))
		logError("Failed to load song %u.", song_num);
	free(data);
}

void play_song(unsigned int song_num)  // FKA NortSong.playSong
{
	if (pager_song >= 0)
		song_num = pager_song;
	if (audio_disabled)
		return;
	if (song_num != song_playing) {
		LOCK;
		music_stopped = true;
		UNLOCK;
		load_song(song_num);            // (nothing plays: no lock for that long)
		song_playing = song_num;
	}
	LOCK;
	music_stopped = false;
	UNLOCK;
}

void restart_song(void)  // FKA Player.selectSong(1)
{
	if (audio_disabled)
		return;
	LOCK;
	lds_rewind();
	music_stopped = false;
	UNLOCK;
}

void stop_song(void)  // FKA Player.selectSong(0)
{
	if (audio_disabled)
		return;
	LOCK;
	music_stopped = true;
	pager_music_reset();
	UNLOCK;
}

void fade_song(void)  // FKA Player.selectSong($C001)
{
	if (audio_disabled)
		return;
	LOCK;
	lds_fade(1);
	UNLOCK;
}

void set_volume(Uint8 musicVolume_, Uint8 sampleVolume_)  // FKA NortSong.setVol and Player.setVol
{
	if (audio_disabled)
		return;
	LOCK;
	musicVolume = musicVolume_;
	sampleVolume = sampleVolume_;
	UNLOCK;
}

void multiSamplePlay(const Sint16 *samples, size_t sampleCount, Uint8 chan, Uint8 vol)  // FKA Player.multiSamplePlay
{
	int i;

	assert(chan < CHANNEL_COUNT);
	assert(vol < CHANNEL_VOLUME_LEVELS);

	if (audio_disabled || samples_disabled)
		return;
	LOCK;
	channels[chan].samples = samples;
	channels[chan].left = sampleCount;
	channels[chan].vol = vol;
	channels[chan].voice = 0;
	for (i = SFX_COUNT; i < SOUND_COUNT; i++)
		channels[chan].voice |= samples && samples == soundSamples[i];
	UNLOCK;
}

void pager_music_setup(int mode)
{
	LOCK;
	pager_set_music_mode(mode);
	UNLOCK;
}
