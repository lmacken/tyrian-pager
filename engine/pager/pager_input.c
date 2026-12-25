// pager_input.c - six buttons for a game that wants a keyboard
//
//   In flight:
//   D-pad          fly
//   Red            fire
//   Green          both sidekicks (those that need no ammunition fire with Red)
//   Power, tapped  the rear gun's other way of firing
//   Power, held    the game's menu; that is the pause as well
//
//   In a menu: the D-pad chooses, Green takes, Red goes back. A name is
//   written with the D-pad: up and down change the letter, right starts the
//   next, left takes one away.
//
// Takes the buttons as events and gives the game SDL's, by the keys that its
// default settings have. A USB keyboard's keys go to the game as they are.
// No hardware in here: the tests press the same buttons.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include <linux/input-event-codes.h>

#include "SDL.h"
#include "config.h"
#include "joystick.h"
#include "pager.h"

#define HOLD_MS   450   // Power held this long is the menu
#define TAP_MS    70    // a key made up here stays down for two of the game's frames
#define REPEAT_MS 400   // a direction held this long in a menu repeats,
#define EVERY_MS  70    // this often

static int down[PB_COUNT];
static int fresh[PB_COUNT];             // pressed since the game last looked
static unsigned since[PB_COUNT], repeat_at[PB_COUNT];
static int flight, was_flight;
static int blocked[PB_COUNT];           // held since before the flight: does nothing in it
static int power_used;
static bool sent[SDL_NUM_SCANCODES];    // keys that are down as far as the game knows
static struct { SDL_Scancode key; unsigned until; } tapped[4];

// ---- events for the game --------------------------------------------------------------------

static SDL_Event queue[64];
static unsigned q_in, q_out;
static Uint16 mods;

static SDL_Event *put(Uint32 type)
{
	static SDL_Event lost;
	SDL_Event *e = q_in - q_out < 64 ? &queue[q_in++ % 64] : &lost;

	memset(e, 0, sizeof(*e));
	e->type = type;
	return e;
}

static void put_key(SDL_Scancode k, int on, int repeat)
{
	SDL_Event *e;

	if (!repeat && sent[k] == on) return;
	sent[k] = on;
	e = put(on ? SDL_KEYDOWN : SDL_KEYUP);
	e->key.repeat = repeat;
	e->key.keysym.scancode = k;
	e->key.keysym.mod = mods;
	e->key.keysym.sym = k >= SDL_SCANCODE_A && k <= SDL_SCANCODE_Z ? 'a' + k - SDL_SCANCODE_A
	                  : k == SDL_SCANCODE_RIGHTBRACKET ? ']' : k | 1 << 30;
}

static void put_text(char c)
{
	put(SDL_TEXTINPUT)->text.text[0] = c;
}

static void tap(SDL_Scancode k, unsigned now)
{
	int i;

	for (i = 0; i < 3 && tapped[i].key && tapped[i].key != k; i++) { }
	tapped[i].key = k;
	tapped[i].until = now + TAP_MS;
	put_key(k, 1, 0);
}

// ---- writing a name ----------------------------------------------------------------------------

static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 .-!";
#define LETTERS (sizeof(letters) - 1)
static int writing;
static char written[32];                // by the D-pad, and still there
static int nwritten;

void SDL_StartTextInput(void) { writing = 1; nwritten = 0; }
void SDL_StopTextInput(void) { writing = 0; }

static void write_letter(int b)
{
	char last = nwritten ? written[nwritten - 1] : 0;
	int i;

	if (b == PB_LEFT || ((b == PB_UP || b == PB_DOWN) && last)) {
		put_key(SDL_SCANCODE_BACKSPACE, 1, 1);
		if (nwritten) nwritten--;
	}
	if (b == PB_LEFT) return;
	if (nwritten == sizeof(written)) nwritten--;
	if (b == PB_RIGHT || !last)
		last = !last || last == ' ' ? 'A' : last >= '0' && last <= '9' ? '0' : 'a';
	else {
		i = (int)(strchr(letters, last) - letters);
		last = letters[(i + (b == PB_UP ? 1 : (int)LETTERS - 1)) % LETTERS];
	}
	written[nwritten++] = last;
	put_text(last);
}

// ---- the buttons ---------------------------------------------------------------------------------

static const SDL_Scancode menu_key[PB_COUNT] = {
	SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
	SDL_SCANCODE_ESCAPE, SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE
};

static void menu_press(int b, int repeat, unsigned now)
{
	repeat_at[b] = now + (repeat ? EVERY_MS : REPEAT_MS);
	if (writing && b <= PB_RIGHT) write_letter(b);
	else if (writing && b == PB_POWER) { }
	else put_key(menu_key[b], 1, repeat);
}

static void pager_button(int b, int on, unsigned now)
{
	if (down[b] == on) return;
	down[b] = on;
	if (on) {
		since[b] = now;
		fresh[b] = 1;
		blocked[b] = 0;
		if (b == PB_POWER) power_used = 0;
	}
	if (flight) {
		if (b == PB_POWER && !on && !power_used && !blocked[b])
			tap(keySettings[KEY_SETTING_CHANGE_FIRE], now);
	} else if (on)
		menu_press(b, 0, now);
	else
		put_key(menu_key[b], 0, 0);
}

static int held(int b)
{
	int on = !blocked[b] && (down[b] || fresh[b]);  // a press shorter than a frame counts

	fresh[b] = 0;
	return on;
}

static void fly(unsigned now)
{
	int side;

	put_key(keySettings[KEY_SETTING_UP], held(PB_UP), 0);
	put_key(keySettings[KEY_SETTING_DOWN], held(PB_DOWN), 0);
	put_key(keySettings[KEY_SETTING_LEFT], held(PB_LEFT), 0);
	put_key(keySettings[KEY_SETTING_RIGHT], held(PB_RIGHT), 0);
	put_key(keySettings[KEY_SETTING_FIRE], held(PB_RED), 0);
	side = held(PB_GREEN);
	put_key(keySettings[KEY_SETTING_LEFT_SIDEKICK], side, 0);
	put_key(keySettings[KEY_SETTING_RIGHT_SIDEKICK], side, 0);
	if (down[PB_POWER] && !power_used && !blocked[PB_POWER] && now - since[PB_POWER] >= HOLD_MS) {
		power_used = 1;
		tap(SDL_SCANCODE_ESCAPE, now);
	}
}

void pager_flight(int on) { flight = on; }
int pager_flying(void) { return was_flight; }

static void tick(unsigned now)
{
	int i;

	for (i = 0; i < 4; i++)
		if (tapped[i].key && (int)(now - tapped[i].until) >= 0) {
			put_key(tapped[i].key, 0, 0);
			tapped[i].key = 0;
		}
	if (flight) {
		fly(now);
		return;
	}
	for (i = PB_UP; i <= PB_RIGHT; i++)
		if (down[i] && !blocked[i] && (int)(now - repeat_at[i]) >= 0)
			menu_press(i, 1, now);
}

// From a menu into flight or back: no key stays down, and what was held down
// for the one does nothing in the other, but for the D-pad on the way into a
// flight.
static void turn_over(void)
{
	int i;

	for (i = 0; i < SDL_NUM_SCANCODES; i++)
		if (sent[i]) put_key(i, 0, 0);
	memset(tapped, 0, sizeof(tapped));
	memset(fresh, 0, sizeof(fresh));
	for (i = 0; i < PB_COUNT; i++)
		blocked[i] = down[i] && !(flight && i <= PB_RIGHT);
	was_flight = flight;
}

int SDL_PollEvent(SDL_Event *ev)
{
	static int begun;
	unsigned now = SDL_GetTicks();

	if (!begun) {
		begun = 1;
		put(SDL_WINDOWEVENT)->window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
	}
	if (q_in == q_out) {
		// the game asks until there is no more: look at the buttons once for that
		static int asked;
		if (asked) {
			asked = 0;
			return 0;
		}
		asked = 1;
		if (flight != was_flight) turn_over();
		backend_poll();
		tick(now);
		if (q_in == q_out) {
			asked = 0;
			return 0;
		}
	}
	*ev = queue[q_out++ % 64];
	return 1;
}

// ---- what the kernel calls them ---------------------------------------------------------------------

static int button_of(int code)
{
	switch (code) {
	case KEY_UP:    return PB_UP;
	case KEY_DOWN:  return PB_DOWN;
	case KEY_LEFT:  return PB_LEFT;
	case KEY_RIGHT: return PB_RIGHT;
	case BTN_SOUTH: return PB_RED;
	case BTN_EAST:  return PB_GREEN;
	case KEY_POWER: return PB_POWER;
	}
	return -1;
}

// Linux's number for a key of a USB keyboard -> SDL's, and what it writes
static const struct { Uint8 sdl; char plain, shift; } keys[] = {
	[KEY_ESC] = { SDL_SCANCODE_ESCAPE }, [KEY_ENTER] = { SDL_SCANCODE_RETURN },
	[KEY_BACKSPACE] = { SDL_SCANCODE_BACKSPACE }, [KEY_TAB] = { SDL_SCANCODE_TAB },
	[KEY_SPACE] = { SDL_SCANCODE_SPACE, ' ', ' ' }, [KEY_CAPSLOCK] = { SDL_SCANCODE_CAPSLOCK },
	[KEY_1] = { SDL_SCANCODE_1, '1', '!' }, [KEY_2] = { SDL_SCANCODE_2, '2', '@' },
	[KEY_3] = { SDL_SCANCODE_3, '3', '#' }, [KEY_4] = { SDL_SCANCODE_4, '4', '$' },
	[KEY_5] = { SDL_SCANCODE_5, '5', '%' }, [KEY_6] = { SDL_SCANCODE_6, '6', '^' },
	[KEY_7] = { SDL_SCANCODE_7, '7', '&' }, [KEY_8] = { SDL_SCANCODE_8, '8', '*' },
	[KEY_9] = { SDL_SCANCODE_9, '9', '(' }, [KEY_0] = { SDL_SCANCODE_0, '0', ')' },
	[KEY_MINUS] = { SDL_SCANCODE_MINUS, '-', '_' }, [KEY_EQUAL] = { SDL_SCANCODE_EQUALS, '=', '+' },
	[KEY_Q] = { SDL_SCANCODE_Q, 'q', 'Q' }, [KEY_W] = { SDL_SCANCODE_W, 'w', 'W' },
	[KEY_E] = { SDL_SCANCODE_E, 'e', 'E' }, [KEY_R] = { SDL_SCANCODE_R, 'r', 'R' },
	[KEY_T] = { SDL_SCANCODE_T, 't', 'T' }, [KEY_Y] = { SDL_SCANCODE_Y, 'y', 'Y' },
	[KEY_U] = { SDL_SCANCODE_U, 'u', 'U' }, [KEY_I] = { SDL_SCANCODE_I, 'i', 'I' },
	[KEY_O] = { SDL_SCANCODE_O, 'o', 'O' }, [KEY_P] = { SDL_SCANCODE_P, 'p', 'P' },
	[KEY_A] = { SDL_SCANCODE_A, 'a', 'A' }, [KEY_S] = { SDL_SCANCODE_S, 's', 'S' },
	[KEY_D] = { SDL_SCANCODE_D, 'd', 'D' }, [KEY_F] = { SDL_SCANCODE_F, 'f', 'F' },
	[KEY_G] = { SDL_SCANCODE_G, 'g', 'G' }, [KEY_H] = { SDL_SCANCODE_H, 'h', 'H' },
	[KEY_J] = { SDL_SCANCODE_J, 'j', 'J' }, [KEY_K] = { SDL_SCANCODE_K, 'k', 'K' },
	[KEY_L] = { SDL_SCANCODE_L, 'l', 'L' }, [KEY_Z] = { SDL_SCANCODE_Z, 'z', 'Z' },
	[KEY_X] = { SDL_SCANCODE_X, 'x', 'X' }, [KEY_C] = { SDL_SCANCODE_C, 'c', 'C' },
	[KEY_V] = { SDL_SCANCODE_V, 'v', 'V' }, [KEY_B] = { SDL_SCANCODE_B, 'b', 'B' },
	[KEY_N] = { SDL_SCANCODE_N, 'n', 'N' }, [KEY_M] = { SDL_SCANCODE_M, 'm', 'M' },
	[KEY_LEFTBRACE] = { SDL_SCANCODE_LEFTBRACKET, '[', '{' }, [KEY_RIGHTBRACE] = { SDL_SCANCODE_RIGHTBRACKET, ']', '}' },
	[KEY_SEMICOLON] = { SDL_SCANCODE_SEMICOLON, ';', ':' }, [KEY_APOSTROPHE] = { SDL_SCANCODE_APOSTROPHE, '\'', '"' },
	[KEY_GRAVE] = { SDL_SCANCODE_GRAVE, '`', '~' }, [KEY_BACKSLASH] = { SDL_SCANCODE_BACKSLASH, '\\', '|' },
	[KEY_COMMA] = { SDL_SCANCODE_COMMA, ',', '<' }, [KEY_DOT] = { SDL_SCANCODE_PERIOD, '.', '>' },
	[KEY_SLASH] = { SDL_SCANCODE_SLASH, '/', '?' },
	[KEY_LEFTCTRL] = { SDL_SCANCODE_LCTRL }, [KEY_RIGHTCTRL] = { SDL_SCANCODE_RCTRL },
	[KEY_LEFTSHIFT] = { SDL_SCANCODE_LSHIFT }, [KEY_RIGHTSHIFT] = { SDL_SCANCODE_RSHIFT },
	[KEY_LEFTALT] = { SDL_SCANCODE_LALT }, [KEY_RIGHTALT] = { SDL_SCANCODE_RALT },
	[KEY_F1] = { SDL_SCANCODE_F1 }, [KEY_F2] = { SDL_SCANCODE_F2 }, [KEY_F3] = { SDL_SCANCODE_F3 },
	[KEY_F4] = { SDL_SCANCODE_F4 }, [KEY_F5] = { SDL_SCANCODE_F5 }, [KEY_F6] = { SDL_SCANCODE_F6 },
	[KEY_F7] = { SDL_SCANCODE_F7 }, [KEY_F8] = { SDL_SCANCODE_F8 }, [KEY_F9] = { SDL_SCANCODE_F9 },
	[KEY_F10] = { SDL_SCANCODE_F10 }, [KEY_F11] = { SDL_SCANCODE_F11 }, [KEY_F12] = { SDL_SCANCODE_F12 },
	[KEY_NUMLOCK] = { SDL_SCANCODE_NUMLOCKCLEAR }, [KEY_SCROLLLOCK] = { SDL_SCANCODE_SCROLLLOCK },
	[KEY_KPENTER] = { SDL_SCANCODE_KP_ENTER }, [KEY_KP0] = { SDL_SCANCODE_KP_0 },
	[KEY_KP1] = { SDL_SCANCODE_KP_1 }, [KEY_KP2] = { SDL_SCANCODE_KP_2 }, [KEY_KP3] = { SDL_SCANCODE_KP_3 },
	[KEY_KP4] = { SDL_SCANCODE_KP_4 }, [KEY_KP5] = { SDL_SCANCODE_KP_5 }, [KEY_KP6] = { SDL_SCANCODE_KP_6 },
	[KEY_KP7] = { SDL_SCANCODE_KP_7 }, [KEY_KP8] = { SDL_SCANCODE_KP_8 }, [KEY_KP9] = { SDL_SCANCODE_KP_9 },
	[KEY_HOME] = { SDL_SCANCODE_HOME }, [KEY_END] = { SDL_SCANCODE_END },
	[KEY_PAGEUP] = { SDL_SCANCODE_PAGEUP }, [KEY_PAGEDOWN] = { SDL_SCANCODE_PAGEDOWN },
	[KEY_INSERT] = { SDL_SCANCODE_INSERT }, [KEY_DELETE] = { SDL_SCANCODE_DELETE },
	[KEY_UP] = { SDL_SCANCODE_UP }, [KEY_DOWN] = { SDL_SCANCODE_DOWN },
	[KEY_LEFT] = { SDL_SCANCODE_LEFT }, [KEY_RIGHT] = { SDL_SCANCODE_RIGHT },
};

void pager_event(int keyboard, int code, int on)
{
	int k;

	if (!keyboard) {
		if ((k = button_of(code)) >= 0) pager_button(k, !!on, SDL_GetTicks());
		return;
	}
	if (code < 0 || code >= (int)(sizeof(keys) / sizeof(keys[0])) || !keys[code].sdl) return;
	k = keys[code].sdl;
	{
		Uint16 m = k == SDL_SCANCODE_LSHIFT ? KMOD_LSHIFT : k == SDL_SCANCODE_RSHIFT ? KMOD_RSHIFT
		         : k == SDL_SCANCODE_LCTRL ? KMOD_LCTRL : k == SDL_SCANCODE_RCTRL ? KMOD_RCTRL
		         : k == SDL_SCANCODE_LALT ? KMOD_LALT : k == SDL_SCANCODE_RALT ? KMOD_RALT : 0;
		mods = on ? mods | m : mods & ~m;
	}
	put_key(k, !!on, 0);
	if (on && writing && keys[code].plain)
		put_text(mods & KMOD_SHIFT ? keys[code].shift : keys[code].plain);
}

// ---- there is no joystick (in place of joystick.c) ----------------------------------------------------

int joystick_repeat_delay = 300;
bool joydown = false;
bool ignore_joystick = true;
int joysticks = 0;
Joystick *joystick = NULL;

int joystick_axis_reduce(int j, int value) { (void)j; return value; }
bool joystick_analog_angle(int j, float *angle) { (void)j, (void)angle; return false; }
void poll_joystick(int j) { (void)j; }
void poll_joysticks(void) { }
void push_joysticks_as_keyboard(void) { }
void init_joysticks(void) { }
void deinit_joysticks(void) { }
void reset_joystick_assignments(int j) { (void)j; }
void joystick_assignments_to_string(char *s, size_t n, const Joystick_assignment *a) { (void)a; if (n) *s = '\0'; }
bool detect_joystick_assignment(int j, Joystick_assignment *a) { (void)j, (void)a; return false; }
bool joystick_assignment_cmp(const Joystick_assignment *a, const Joystick_assignment *b) { (void)a, (void)b; return false; }
