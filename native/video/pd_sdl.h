/* SPDX-License-Identifier: MIT */
#ifndef PD_SDL_H
#define PD_SDL_H
#include <android/native_window.h>

/* The surface came, changed (w not NULL) or goes: then this returns when
 * nothing draws to it any more. Takes its own reference. */
void pd_sdl_window(ANativeWindow *w, int width, int height);
void pd_sdl_quit(void);                /* SDL_QUIT: the place is written, and it leaves */
void pd_sdl_frame_rate(double fps);
#endif
