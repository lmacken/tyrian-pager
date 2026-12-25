// pager_sdl.c - the functions of SDL that OpenTyrian calls (see sdl/SDL.h)
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <stdarg.h>
#include <strings.h>
#include <unistd.h>

#include "SDL.h"
#include "pager.h"

// ---- start, clock, log -------------------------------------------------------------

int SDL_Init(Uint32 flags) { (void)flags; return 0; }
void SDL_Quit(void) { backend_exit(); }
const char *SDL_GetError(void) { return "error"; }

Uint32 SDL_GetTicks(void) { return (Uint32)(backend_usec() / 1000); }
void SDL_Delay(Uint32 ms) { backend_sleep(ms * 1000); }

// The folder the program is in, with a slash at its end: the game's data is in
// "data" there, and settings and saved games are kept beside it.
char *SDL_GetBasePath(void)
{
	char path[1024], *slash;
	ssize_t n = readlink("/proc/self/exe", path, sizeof(path) - 1);
	const char *home = getenv("TYRIAN_HOME");       // (the tests' own folder)

	if (home) {
		n = snprintf(path, sizeof(path), "%s/", home);
		if (n >= (ssize_t)sizeof(path)) return NULL;
	}
	if (n <= 0) return NULL;
	path[n] = '\0';
	slash = strrchr(path, '/');
	if (!slash) return NULL;
	slash[1] = '\0';
	return strdup(path);
}

size_t SDL_strlcpy(char *dst, const char *src, size_t size)
{
	size_t n = strlen(src);

	if (size) {
		size_t k = n < size - 1 ? n : size - 1;
		memcpy(dst, src, k);
		dst[k] = '\0';
	}
	return n;
}

static SDL_LogPriority least = SDL_LOG_PRIORITY_INFO;

static void log_out(void *userdata, int category, SDL_LogPriority p, const char *message)
{
	size_t n = strlen(message);

	(void)userdata, (void)category;
	fprintf(stderr, "%s%s%s", p >= SDL_LOG_PRIORITY_ERROR ? "error: " : p == SDL_LOG_PRIORITY_WARN ? "warning: " : "",
		message, n && message[n - 1] == '\n' ? "" : "\n");
}

void SDL_LogSetPriority(int category, SDL_LogPriority p) { (void)category; least = p; }

void SDL_LogGetOutputFunction(SDL_LogOutputFunction *f, void **userdata)
{
	*f = log_out;
	*userdata = NULL;
}

static void log_v(SDL_LogPriority p, const char *fmt, va_list ap)
{
	char line[512];

	if (p < least) return;
	vsnprintf(line, sizeof(line), fmt, ap);
	log_out(NULL, 0, p, line);
}

#define LOG(p) va_list ap; va_start(ap, fmt); log_v(p, fmt, ap); va_end(ap)
void SDL_Log(const char *fmt, ...) { LOG(SDL_LOG_PRIORITY_INFO); }
void SDL_LogDebug(int c, const char *fmt, ...) { (void)c; LOG(SDL_LOG_PRIORITY_DEBUG); }
void SDL_LogWarn(int c, const char *fmt, ...) { (void)c; LOG(SDL_LOG_PRIORITY_WARN); }
void SDL_LogError(int c, const char *fmt, ...) { (void)c; LOG(SDL_LOG_PRIORITY_ERROR); }

// ---- pictures: 256 colours, no gaps between rows --------------------------------------

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int w, int h, int depth, Uint32 r, Uint32 g, Uint32 b, Uint32 a)
{
	static SDL_PixelFormat indexed = { 8 };
	SDL_Surface *s = calloc(1, sizeof(*s));

	(void)flags, (void)depth, (void)r, (void)g, (void)b, (void)a;
	// Some of the game's sprites reach past the last row: SDL's own rounding
	// up of the size hides that, and here a row more does.
	if (!s || !(s->pixels = calloc(h + 1, w))) {
		fprintf(stderr, "error: out of memory\n");
		exit(1);
	}
	s->format = &indexed;
	s->w = s->pitch = w;
	s->h = h;
	return s;
}

void SDL_FreeSurface(SDL_Surface *s)
{
	if (s) free(s->pixels);
	free(s);
}

int SDL_FillRect(SDL_Surface *s, const SDL_Rect *rect, Uint32 color)
{
	SDL_Rect all = { 0, 0, s->w, s->h };
	int y;

	if (!rect) rect = &all;
	for (y = 0; y < rect->h; y++)
		memset((Uint8 *)s->pixels + (rect->y + y) * s->pitch + rect->x, color, rect->w);
	return 0;
}

int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *from, SDL_Surface *dst, SDL_Rect *to)
{
	(void)from, (void)to;                   // the game copies whole screens only
	memcpy(dst->pixels, src->pixels, src->pitch * src->h);
	return 0;
}

// ---- key names, as they are in opentyrian.cfg and in the game's own menu ----------------

static const struct { SDL_Scancode code; const char *name; } names[] = {
	{ SDL_SCANCODE_RETURN, "Return" }, { SDL_SCANCODE_ESCAPE, "Escape" },
	{ SDL_SCANCODE_BACKSPACE, "Backspace" }, { SDL_SCANCODE_TAB, "Tab" },
	{ SDL_SCANCODE_SPACE, "Space" }, { SDL_SCANCODE_MINUS, "-" }, { SDL_SCANCODE_EQUALS, "=" },
	{ SDL_SCANCODE_LEFTBRACKET, "[" }, { SDL_SCANCODE_RIGHTBRACKET, "]" },
	{ SDL_SCANCODE_BACKSLASH, "\\" }, { SDL_SCANCODE_SEMICOLON, ";" },
	{ SDL_SCANCODE_APOSTROPHE, "'" }, { SDL_SCANCODE_GRAVE, "`" }, { SDL_SCANCODE_COMMA, "," },
	{ SDL_SCANCODE_PERIOD, "." }, { SDL_SCANCODE_SLASH, "/" }, { SDL_SCANCODE_CAPSLOCK, "CapsLock" },
	{ SDL_SCANCODE_SCROLLLOCK, "ScrollLock" }, { SDL_SCANCODE_INSERT, "Insert" },
	{ SDL_SCANCODE_HOME, "Home" }, { SDL_SCANCODE_PAGEUP, "PageUp" }, { SDL_SCANCODE_DELETE, "Delete" },
	{ SDL_SCANCODE_END, "End" }, { SDL_SCANCODE_PAGEDOWN, "PageDown" }, { SDL_SCANCODE_RIGHT, "Right" },
	{ SDL_SCANCODE_LEFT, "Left" }, { SDL_SCANCODE_DOWN, "Down" }, { SDL_SCANCODE_UP, "Up" },
	{ SDL_SCANCODE_NUMLOCKCLEAR, "Numlock" }, { SDL_SCANCODE_KP_ENTER, "Keypad Enter" },
	{ SDL_SCANCODE_LCTRL, "Left Ctrl" }, { SDL_SCANCODE_LSHIFT, "Left Shift" },
	{ SDL_SCANCODE_LALT, "Left Alt" }, { SDL_SCANCODE_LGUI, "Left GUI" },
	{ SDL_SCANCODE_RCTRL, "Right Ctrl" }, { SDL_SCANCODE_RSHIFT, "Right Shift" },
	{ SDL_SCANCODE_RALT, "Right Alt" }, { SDL_SCANCODE_RGUI, "Right GUI" },
};

const char *SDL_GetScancodeName(SDL_Scancode code)
{
	static char s[8][12];
	static int turn;
	char *t = s[turn++ & 7];
	size_t i;

	for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
		if (names[i].code == code) return names[i].name;
	if (code >= SDL_SCANCODE_A && code <= SDL_SCANCODE_Z) sprintf(t, "%c", 'A' + code - SDL_SCANCODE_A);
	else if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_0) sprintf(t, "%d", (code - SDL_SCANCODE_1 + 1) % 10);
	else if (code >= SDL_SCANCODE_F1 && code <= SDL_SCANCODE_F12) sprintf(t, "F%d", code - SDL_SCANCODE_F1 + 1);
	else if (code >= SDL_SCANCODE_KP_1 && code <= SDL_SCANCODE_KP_0) sprintf(t, "Keypad %d", (code - SDL_SCANCODE_KP_1 + 1) % 10);
	else return "";
	return t;
}

SDL_Scancode SDL_GetScancodeFromName(const char *name)
{
	int i;

	for (i = 1; i < 256; i++)
		if (!strcasecmp(name, SDL_GetScancodeName(i))) return i;
	return SDL_SCANCODE_UNKNOWN;
}

// ---- sounds: signed bytes at 11025 Hz -> what the mixer plays -----------------------------

int SDL_BuildAudioCVT(SDL_AudioCVT *c, Uint16 from, Uint8 from_channels, int from_rate, Uint16 to, Uint8 to_channels, int to_rate)
{
	(void)from, (void)from_channels, (void)to, (void)to_channels;
	c->from = from_rate;
	c->to = to_rate;
	c->len_mult = 2 * (to_rate / from_rate + 1);
	return 1;
}

int SDL_ConvertAudio(SDL_AudioCVT *c)
{
	const Uint32 step = ((Uint32)c->from << 16) / c->to;
	Sint8 *in = malloc(c->len + 1);
	Sint16 *out = (Sint16 *)c->buf;
	Uint32 pos = 0, n = 0;                  // (sounds are far shorter than 65536)

	if (!in) return -1;
	memcpy(in, c->buf, c->len);
	in[c->len] = 0;
	for (; (int)(pos >> 16) < c->len; pos += step) {
		int a = in[pos >> 16], b = in[(pos >> 16) + 1], f = (pos >> 8) & 255;
		out[n++] = a * 256 + (b - a) * f;
	}
	c->len_cvt = n * 2;
	free(in);
	return 0;
}
