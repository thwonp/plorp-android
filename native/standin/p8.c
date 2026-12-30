/* SPDX-License-Identifier: MIT */
/* PD_STANDIN=p8: stands in for the native PICO-8 core, to test the launcher without it. Takes any
 * path, there or not, or none; no save states. Shows a moving bar and the buttons held; O or X
 * sounds. stderr (diatom.log) gets the path and the P8N_ values. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libretro.h"

#define N 128
#define RATE 22050

extern char **environ;

static retro_environment_t env;
static retro_video_refresh_t video;
static retro_audio_sample_batch_t audio;
static retro_input_poll_t poll_in;
static retro_input_state_t input;
static uint32_t px[N * N];
static unsigned frame, phase;

void retro_set_environment(retro_environment_t cb)
{
	bool yes = true;

	env = cb;
	cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &yes);
}
void retro_set_video_refresh(retro_video_refresh_t cb) { video = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { poll_in = cb; }
void retro_set_input_state(retro_input_state_t cb) { input = cb; }
void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port; (void)device; }
void retro_init(void) {}
void retro_deinit(void) {}
unsigned retro_api_version(void) { return RETRO_API_VERSION; }
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }

void retro_get_system_info(struct retro_system_info *i)
{
	memset(i, 0, sizeof *i);
	i->library_name = "PICO-8 (native)";
	i->library_version = "stand-in";
	i->valid_extensions = "p8|png";
	i->need_fullpath = true;
}

void retro_get_system_av_info(struct retro_system_av_info *i)
{
	memset(i, 0, sizeof *i);
	i->geometry = (struct retro_game_geometry) { N, N, N, N, 1.0f };
	i->timing = (struct retro_system_timing) { 60.0, RATE };
}

bool retro_load_game(const struct retro_game_info *g)
{
	enum retro_pixel_format f = RETRO_PIXEL_FORMAT_XRGB8888;

	fprintf(stderr, "p8 stand-in: load %s\n", g && g->path ? g->path : "(none)");
	for (char **e = environ; *e; e++)
		if (!strncmp(*e, "P8N_", 4)) fprintf(stderr, "p8 stand-in: %s\n", *e);
	frame = phase = 0;
	return env(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &f);
}
bool retro_load_game_special(unsigned t, const struct retro_game_info *g, size_t n) { (void)t; (void)g; (void)n; return false; }
void retro_unload_game(void) { fprintf(stderr, "p8 stand-in: unload after %u frames\n", frame); }
void retro_reset(void) { fprintf(stderr, "p8 stand-in: reset\n"); frame = 0; }

static void box(int x, int y, int w, int h, uint32_t c)
{
	for (int j = y; j < y + h; j++)
		for (int i = x; i < x + w; i++) px[j * N + i] = c;
}

void retro_run(void)
{
	/* left right up down O X pause, as PICO-8 numbers them */
	static const struct { uint8_t id, x, y; } b[7] = {
		{ RETRO_DEVICE_ID_JOYPAD_LEFT, 16, 56 }, { RETRO_DEVICE_ID_JOYPAD_RIGHT, 40, 56 },
		{ RETRO_DEVICE_ID_JOYPAD_UP, 28, 44 }, { RETRO_DEVICE_ID_JOYPAD_DOWN, 28, 68 },
		{ RETRO_DEVICE_ID_JOYPAD_B, 80, 62 }, { RETRO_DEVICE_ID_JOYPAD_A, 98, 50 },
		{ RETRO_DEVICE_ID_JOYPAD_START, 58, 90 } };
	int16_t snd[2 * 368];
	int n = frame & 1 ? 368 : 367;
	bool tone = false;

	poll_in();
	box(0, 0, N, N, 0x1d2b53);
	box(0, 0, N, 1, 0xff004d); box(0, N - 1, N, 1, 0xff004d);   /* the edges, to see the scaling */
	box(0, 0, 1, N, 0xff004d); box(N - 1, 0, 1, N, 0xff004d);
	box((int)(frame % (N - 8)), 16, 8, 8, 0xffec27);
	for (int i = 0; i < 7; i++) {
		bool on = input(0, RETRO_DEVICE_JOYPAD, 0, b[i].id);
		box(b[i].x, b[i].y, 10, 10, on ? 0x00e436 : 0x5f574f);
		tone |= on && (i == 4 || i == 5);
	}
	for (int i = 0; i < n; i++, phase++) snd[2 * i] = snd[2 * i + 1] = !tone ? 0 : phase / 25 & 1 ? 3000 : -3000;
	frame++;
	video(px, N, N, N * sizeof *px);
	audio(snd, (size_t)n);
}

size_t retro_serialize_size(void) { return 0; }
bool retro_serialize(void *d, size_t n) { (void)d; (void)n; return false; }
bool retro_unserialize(const void *d, size_t n) { (void)d; (void)n; return false; }
void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned i, bool on, const char *c) { (void)i; (void)on; (void)c; }
void *retro_get_memory_data(unsigned id) { (void)id; return NULL; }
size_t retro_get_memory_size(unsigned id) { (void)id; return 0; }
