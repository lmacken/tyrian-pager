// pager_video.c - the game's picture -> the panel's image (in place of video.c)
//
// The game draws 320x200 in 256 colours. The panel takes RGB565, a quarter
// turn round: a row of it is a column of the game, read from the bottom up.
// Both backends go through here, so what the tests look at is what the panel
// is sent.
//
// Copyright (C) 2026 Luke Macken
// GNU General Public License version 2 or later; see COPYING.

#include "video.h"
#include "video_scale.h"
#include "palette.h"
#include "pager.h"

SDL_Surface *VGAScreen, *VGAScreenSeg;
SDL_Surface *VGAScreen2;
SDL_Surface *game_screen;

// ---- what is left of windows and scalers -------------------------------------------------

const char *const scaling_mode_names[ScalingMode_MAX] = { "Center", "Integer", "Fit 8:5", "Fit 4:3" };
int fullscreen_display;
ScalingMode scaling_mode = SCALE_CENTER;
SDL_Window *main_window = NULL;
static SDL_PixelFormat rgb565 = { 16 };
SDL_PixelFormat *main_window_tex_format = &rgb565;
uint scaler;
const struct Scalers scalers[] = { { vga_width, vga_height, NULL, NULL, "None" } };
const uint scalers_count = 1;

void set_scaler_by_name(const char *name) { (void)name; }
bool set_scaling_mode_by_name(const char *name) { (void)name; return true; }
bool init_scaler(unsigned int new_scaler) { (void)new_scaler; return true; }
void video_on_win_resize(void) { }
void reinit_fullscreen(int new_display) { fullscreen_display = new_display; }
void toggle_fullscreen(void) { }
void mapScreenPointToWindow(Sint32 *x, Sint32 *y) { (void)x, (void)y; }
void mapWindowPointToScreen(Sint32 *x, Sint32 *y) { (void)x, (void)y; }
void scaleWindowDistanceToScreen(Sint32 *x, Sint32 *y) { (void)x, (void)y; }

// ---- the picture ----------------------------------------------------------------------------

void init_video(void)
{
	VGAScreen = VGAScreenSeg = SDL_CreateRGBSurface(0, vga_width, vga_height, 8, 0, 0, 0, 0);
	VGAScreen2 = SDL_CreateRGBSurface(0, vga_width, vga_height, 8, 0, 0, 0, 0);
	game_screen = SDL_CreateRGBSurface(0, vga_width, vga_height, 8, 0, 0, 0, 0);
	backend_init();
}

void deinit_video(void)
{
	SDL_FreeSurface(VGAScreenSeg);
	SDL_FreeSurface(VGAScreen2);
	SDL_FreeSurface(game_screen);
}

void JE_clr256(SDL_Surface *screen)
{
	SDL_FillRect(screen, NULL, 0);
}

void JE_showVGA(void)
{
	scale_and_render_screen(VGAScreen);
	present_screen();
}

// Eight game columns at a time. A column read top to bottom touches a new
// cache line for every pixel; eight neighbours share them, so this is one miss
// for eight pixels where a column by itself would have one for each.
#define STRIP 8

void scale_and_render_screen(SDL_Surface *src)
{
	const Uint32 *pal = rgb_palette;
	uint16_t *panel = (*backend_frame())[0];
	int x, y, i;

	for (x = 0; x < COLS; x += STRIP) {
		const Uint8 *s = (const Uint8 *)src->pixels + x + (vga_height - 1) * src->pitch;
		uint16_t *d = panel + x * PANEL_W + PANEL_W - ROW0 - vga_height;

		for (y = 0; y < vga_height; y++, s -= src->pitch, d++)
			for (i = 0; i < STRIP; i++)
				d[i * PANEL_W] = pal[s[i]];
	}
}

void present_screen(void)
{
	backend_present();
}
