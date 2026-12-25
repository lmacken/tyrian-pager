// SDL.h - the little of SDL 2 that OpenTyrian uses, for the WiFi Pineapple Pager
//
// The Pager has no SDL and needs none: a 256-colour picture goes to its panel
// (pager_video.c), its buttons become key presses (pager_input.c), and a mixer
// of its own plays on the buzzer (pager_sound.c). This header and pager_sdl.c
// stand in for the library, so that the game's own source stays as it is
// upstream. Names and values are SDL's.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.
#ifndef PAGER_SDL_H
#define PAGER_SDL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t  Uint8;
typedef int8_t   Sint8;
typedef uint16_t Uint16;
typedef int16_t  Sint16;
typedef uint32_t Uint32;
typedef int32_t  Sint32;
typedef uint64_t Uint64;
typedef int64_t  Sint64;
typedef enum { SDL_FALSE, SDL_TRUE } SDL_bool;

#define SDL_VERSION_ATLEAST(a, b, c) ((a) * 10000 + (b) * 100 + (c) <= 20000)

// ---- byte order: the Pager and what the tests run on are little-endian -----------

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "little-endian only"
#endif
#define SDL_LIL_ENDIAN 1234
#define SDL_BIG_ENDIAN 4321
#define SDL_BYTEORDER  SDL_LIL_ENDIAN
#define SDL_SwapLE16(x) ((Uint16)(x))
#define SDL_SwapLE32(x) ((Uint32)(x))
#define SDL_SwapBE16(x) __builtin_bswap16(x)
#define SDL_SwapBE32(x) __builtin_bswap32(x)

// ---- start, clock, log -------------------------------------------------------------

#define SDL_INIT_VIDEO 0x20u
int SDL_Init(Uint32 flags);
void SDL_Quit(void);
const char *SDL_GetError(void);
Uint32 SDL_GetTicks(void);
void SDL_Delay(Uint32 ms);
char *SDL_GetBasePath(void);
#define SDL_free free
size_t SDL_strlcpy(char *dst, const char *src, size_t size);

#define SDL_PRINTF_FORMAT_STRING
#define SDL_PRINTF_VARARG_FUNC(n) __attribute__((format(printf, n, n + 1)))
enum { SDL_LOG_CATEGORY_APPLICATION };
typedef enum {
	SDL_LOG_PRIORITY_DEBUG = 2, SDL_LOG_PRIORITY_INFO, SDL_LOG_PRIORITY_WARN,
	SDL_LOG_PRIORITY_ERROR, SDL_LOG_PRIORITY_CRITICAL
} SDL_LogPriority;
typedef void (*SDL_LogOutputFunction)(void *userdata, int category, SDL_LogPriority priority, const char *message);
void SDL_LogSetPriority(int category, SDL_LogPriority priority);
void SDL_LogGetOutputFunction(SDL_LogOutputFunction *f, void **userdata);
void SDL_Log(const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(1);
void SDL_LogDebug(int category, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);
void SDL_LogWarn(int category, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);
void SDL_LogError(int category, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);
#define SDL_MESSAGEBOX_ERROR 0x10
#define SDL_ShowSimpleMessageBox(flags, title, text, window) ((void)(window))

// ---- pictures ------------------------------------------------------------------------

typedef struct SDL_Window SDL_Window;
typedef struct SDL_Texture SDL_Texture;
typedef struct { Uint8 r, g, b, a; } SDL_Color;
typedef struct { int x, y, w, h; } SDL_Rect;
typedef struct { Uint8 BitsPerPixel; } SDL_PixelFormat;
typedef struct {
	SDL_PixelFormat *format;
	int w, h, pitch;
	void *pixels;
} SDL_Surface;

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int w, int h, int depth, Uint32 r, Uint32 g, Uint32 b, Uint32 a);
void SDL_FreeSurface(SDL_Surface *s);
int SDL_FillRect(SDL_Surface *s, const SDL_Rect *rect, Uint32 color);
int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *from, SDL_Surface *dst, SDL_Rect *to);
#define SDL_GetNumVideoDisplays() 1

// (the panel's RGB565, whatever the format says)
static inline Uint32 SDL_MapRGB(const SDL_PixelFormat *f, Uint8 r, Uint8 g, Uint8 b)
{
	(void)f;
	return ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3);
}

// ---- keys ----------------------------------------------------------------------------

typedef enum {
	SDL_SCANCODE_UNKNOWN = 0,
	SDL_SCANCODE_A = 4, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D, SDL_SCANCODE_E,
	SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_I, SDL_SCANCODE_J,
	SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_M, SDL_SCANCODE_N, SDL_SCANCODE_O,
	SDL_SCANCODE_P, SDL_SCANCODE_Q, SDL_SCANCODE_R, SDL_SCANCODE_S, SDL_SCANCODE_T,
	SDL_SCANCODE_U, SDL_SCANCODE_V, SDL_SCANCODE_W, SDL_SCANCODE_X, SDL_SCANCODE_Y,
	SDL_SCANCODE_Z,
	SDL_SCANCODE_1 = 30, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5,
	SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0,
	SDL_SCANCODE_RETURN = 40, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_TAB,
	SDL_SCANCODE_SPACE, SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS, SDL_SCANCODE_LEFTBRACKET,
	SDL_SCANCODE_RIGHTBRACKET, SDL_SCANCODE_BACKSLASH,
	SDL_SCANCODE_SEMICOLON = 51, SDL_SCANCODE_APOSTROPHE, SDL_SCANCODE_GRAVE,
	SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD, SDL_SCANCODE_SLASH, SDL_SCANCODE_CAPSLOCK,
	SDL_SCANCODE_F1, SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F4, SDL_SCANCODE_F5,
	SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_F10,
	SDL_SCANCODE_F11, SDL_SCANCODE_F12,
	SDL_SCANCODE_SCROLLLOCK = 71,
	SDL_SCANCODE_INSERT = 73, SDL_SCANCODE_HOME, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_DELETE,
	SDL_SCANCODE_END, SDL_SCANCODE_PAGEDOWN, SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT,
	SDL_SCANCODE_DOWN, SDL_SCANCODE_UP, SDL_SCANCODE_NUMLOCKCLEAR,
	SDL_SCANCODE_KP_ENTER = 88, SDL_SCANCODE_KP_1, SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_3,
	SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_5, SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_7,
	SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_9, SDL_SCANCODE_KP_0,
	SDL_SCANCODE_LCTRL = 224, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_LALT, SDL_SCANCODE_LGUI,
	SDL_SCANCODE_RCTRL, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_RALT, SDL_SCANCODE_RGUI,
	SDL_NUM_SCANCODES = 512
} SDL_Scancode;

const char *SDL_GetScancodeName(SDL_Scancode code);
SDL_Scancode SDL_GetScancodeFromName(const char *name);

typedef Sint32 SDL_Keycode;
#define SDLK_RIGHTBRACKET ']'
#define SDLK_d 'd'
#define SDLK_g 'g'
#define SDLK_l 'l'
#define SDLK_o 'o'
#define SDLK_r 'r'
#define SDLK_s 's'

typedef enum {
	KMOD_NONE = 0,
	KMOD_LSHIFT = 0x0001, KMOD_RSHIFT = 0x0002, KMOD_LCTRL = 0x0040, KMOD_RCTRL = 0x0080,
	KMOD_LALT = 0x0100, KMOD_RALT = 0x0200, KMOD_LGUI = 0x0400, KMOD_RGUI = 0x0800,
	KMOD_SHIFT = KMOD_LSHIFT | KMOD_RSHIFT, KMOD_CTRL = KMOD_LCTRL | KMOD_RCTRL,
	KMOD_ALT = KMOD_LALT | KMOD_RALT, KMOD_GUI = KMOD_LGUI | KMOD_RGUI
} SDL_Keymod;

#define SDL_BUTTON(x)     (1u << ((x) - 1))
#define SDL_BUTTON_LEFT   1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT  3
#define SDL_BUTTON_LMASK  SDL_BUTTON(SDL_BUTTON_LEFT)
#define SDL_BUTTON_MMASK  SDL_BUTTON(SDL_BUTTON_MIDDLE)
#define SDL_BUTTON_RMASK  SDL_BUTTON(SDL_BUTTON_RIGHT)

enum {
	SDL_QUIT = 0x100, SDL_WINDOWEVENT = 0x200, SDL_KEYDOWN = 0x300, SDL_KEYUP, SDL_TEXTINPUT = 0x303,
	SDL_MOUSEMOTION = 0x400, SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP
};
enum { SDL_WINDOWEVENT_RESIZED = 5, SDL_WINDOWEVENT_FOCUS_GAINED = 12, SDL_WINDOWEVENT_FOCUS_LOST };

typedef struct { SDL_Scancode scancode; SDL_Keycode sym; Uint16 mod; } SDL_Keysym;
typedef union {
	Uint32 type;
	struct { Uint32 type; Uint8 event; } window;
	struct { Uint32 type; Uint8 repeat; SDL_Keysym keysym; } key;
	struct { Uint32 type; char text[32]; } text;
	struct { Uint32 type; Sint32 x, y, xrel, yrel; } motion;
	struct { Uint32 type; Uint8 button; Sint32 x, y; } button;
} SDL_Event;

int SDL_PollEvent(SDL_Event *ev);
void SDL_StartTextInput(void);
void SDL_StopTextInput(void);
#define SDL_ENABLE  1
#define SDL_DISABLE 0
#define SDL_ShowCursor(on) ((void)(on))
#define SDL_SetRelativeMouseMode(on) ((void)(on))

typedef struct SDL_Joystick SDL_Joystick;

// ---- sounds ----------------------------------------------------------------------------

#define AUDIO_S8     0x8008
#define AUDIO_S16SYS 0x8010
typedef struct { Uint8 *buf; int len, len_cvt, len_mult; int from, to; } SDL_AudioCVT;
int SDL_BuildAudioCVT(SDL_AudioCVT *c, Uint16 from, Uint8 from_channels, int from_rate, Uint16 to, Uint8 to_channels, int to_rate);
int SDL_ConvertAudio(SDL_AudioCVT *c);

#endif
