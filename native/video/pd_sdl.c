/* SPDX-License-Identifier: MIT */
/* What plorpOS's player (src/video/player.c, turn.c) asks of SDL2, answered
 * over EGL and the window VideoService hands on: SDL itself wants an activity
 * in its process. SDL's own headers, none of its library: a call the player
 * begins to make is a link error here.
 *
 * All of it runs on the player's thread but pd_sdl_window and pd_sdl_quit. */
#include <EGL/egl.h>
#include <android/native_window.h>
#include <dlfcn.h>
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <SDL.h>

#include "pd_sdl.h"

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static ANativeWindow *next, *win;      /* handed over; drawn to */
static bool drop;                      /* win is to be let go */
static int nw, nh;                     /* next's size */
static bool over;                      /* the player draws no more */
static atomic_bool quit;

static EGLDisplay dpy = EGL_NO_DISPLAY;
static EGLConfig cfg;
static EGLContext ctx = EGL_NO_CONTEXT;
static EGLSurface surf = EGL_NO_SURFACE, spare = EGL_NO_SURFACE;
static int ww, wh, es = 2;
static char err[80];

static void wait_s(int s)
{
	struct timespec t;

	clock_gettime(CLOCK_REALTIME, &t);
	t.tv_sec += s;
	pthread_cond_timedwait(&cv, &mu, &t);
}

/* ---- from the service ---- */

void pd_sdl_window(ANativeWindow *w, int width, int height)
{
	pthread_mutex_lock(&mu);
	if (next) ANativeWindow_release(next);
	if (w) ANativeWindow_acquire(w);
	next = w;
	nw = width;
	nh = height;
	drop = win != NULL;
	pthread_cond_broadcast(&cv);
	/* The caller's surface goes when this returns. */
	for (int i = 0; !w && win && !over && i < 4; i++) wait_s(1);
	pthread_mutex_unlock(&mu);
}

void pd_sdl_quit(void) { atomic_store(&quit, true); }

void pd_sdl_frame_rate(double fps)
{
	typedef int32_t (*rate_fn)(ANativeWindow *, float, int8_t);
	/* Android 11. 1: FIXED_SOURCE. Only a switch that shows no blink. */
	rate_fn f = (rate_fn)dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate");

	if (!f || !(fps > 0)) return;
	pthread_mutex_lock(&mu);
	if (win) f(win, (float)fps, 1);
	pthread_mutex_unlock(&mu);
}

/* ---- the window ---- */

static void let_go(void)
{
	eglMakeCurrent(dpy, spare, spare, ctx);
	if (surf != EGL_NO_SURFACE) eglDestroySurface(dpy, surf);
	surf = EGL_NO_SURFACE;
	if (win) ANativeWindow_release(win);
	win = NULL;
}

static void window_check(void)
{
	pthread_mutex_lock(&mu);
	if (drop || (next && ctx != EGL_NO_CONTEXT)) {
		let_go();
		drop = false;
		pthread_cond_broadcast(&cv);
	}
	if (next && ctx != EGL_NO_CONTEXT) {
		win = next;
		next = NULL;
		surf = eglCreateWindowSurface(dpy, cfg, win, NULL);
		if (surf == EGL_NO_SURFACE || !eglMakeCurrent(dpy, surf, surf, ctx)) {
			fprintf(stderr, "video: no surface: 0x%x\n", eglGetError());
			let_go();
		} else {
			eglSwapInterval(dpy, 1);
			ww = nw;
			wh = nh;
		}
	}
	pthread_mutex_unlock(&mu);
}

int SDL_Init(Uint32 flags) { (void)flags; return 0; }
void SDL_Quit(void) { }
const char *SDL_GetError(void) { return err; }
SDL_bool SDL_SetHint(const char *name, const char *v) { (void)name; (void)v; return SDL_TRUE; }
int SDL_ShowCursor(int on) { (void)on; return 0; }
int SDL_GetNumTouchFingers(SDL_TouchID t) { (void)t; return 0; }

int SDL_GetDesktopDisplayMode(int display, SDL_DisplayMode *m)
{
	bool there;

	(void)display;
	pthread_mutex_lock(&mu);
	for (int i = 0; !next && i < 5; i++) wait_s(1);
	there = next != NULL;
	*m = (SDL_DisplayMode){ .w = nw, .h = nh };
	pthread_mutex_unlock(&mu);
	if (!there) snprintf(err, sizeof err, "no surface came");
	return there ? 0 : -1;
}

static int the_window;                 /* there is one; its address is its handle */

SDL_Window *SDL_CreateWindow(const char *t, int x, int y, int w, int h, Uint32 flags)
{
	(void)t; (void)x; (void)y; (void)w; (void)h; (void)flags;
	return (SDL_Window *)&the_window;
}

int SDL_GL_SetAttribute(SDL_GLattr a, int v)
{
	if (a == SDL_GL_CONTEXT_MAJOR_VERSION) es = v;
	return 0;
}

SDL_GLContext SDL_GL_CreateContext(SDL_Window *w)
{
	/* No alpha: what is under the video would show through. */
	const EGLint want[] = { EGL_RENDERABLE_TYPE, es >= 3 ? 0x40 : EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT | EGL_PBUFFER_BIT,
	                        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE };
	const EGLint ver[] = { EGL_CONTEXT_CLIENT_VERSION, es, EGL_NONE }, one[] = { EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE };
	EGLConfig c[64];
	EGLint n = 0, v;

	(void)w;
	dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	if (!eglInitialize(dpy, NULL, NULL) || !eglChooseConfig(dpy, want, c, 64, &n) || n < 1) goto bad;
	cfg = c[0];
	for (int i = n - 1; i >= 0; i--)
		if (eglGetConfigAttrib(dpy, c[i], EGL_RED_SIZE, &v) && v == 8 && eglGetConfigAttrib(dpy, c[i], EGL_ALPHA_SIZE, &v) && v == 0) cfg = c[i];
	if ((ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ver)) == EGL_NO_CONTEXT) goto bad;
	spare = eglCreatePbufferSurface(dpy, cfg, one);
	window_check();
	if (surf != EGL_NO_SURFACE) return ctx;
bad:
	snprintf(err, sizeof err, "EGL 0x%x", eglGetError());
	if (ctx != EGL_NO_CONTEXT) eglDestroyContext(dpy, ctx);
	ctx = EGL_NO_CONTEXT;
	return NULL;
}

int SDL_GL_SetSwapInterval(int n) { (void)n; return 0; }          /* window_check's, for each surface */
void *SDL_GL_GetProcAddress(const char *name) { return (void *)eglGetProcAddress(name); }

SDL_bool SDL_GL_ExtensionSupported(const char *name)
{
	const char *(*get)(unsigned) = (const char *(*)(unsigned))eglGetProcAddress("glGetString");
	const char *all = get ? get(0x1F03 /* GL_EXTENSIONS */) : NULL;
	size_t n = strlen(name);

	for (const char *p = all; p && (p = strstr(p, name)); p += n)
		if ((p == all || p[-1] == ' ') && (p[n] == ' ' || !p[n])) return SDL_TRUE;
	return SDL_FALSE;
}

void SDL_GL_GetDrawableSize(SDL_Window *w, int *x, int *y) { (void)w; *x = ww; *y = wh; }

void SDL_GL_SwapWindow(SDL_Window *w)
{
	(void)w;
	if (surf == EGL_NO_SURFACE || eglSwapBuffers(dpy, surf)) return;
	fprintf(stderr, "video: a picture was not taken: 0x%x\n", eglGetError());
	pthread_mutex_lock(&mu);
	let_go();                      /* the app sends another */
	pthread_mutex_unlock(&mu);
}

/* Asked each time round, held or not: where a surface comes and goes. */
int SDL_PollEvent(SDL_Event *e)
{
	window_check();
	if (!atomic_exchange(&quit, false)) return 0;
	e->type = SDL_QUIT;
	return 1;
}

void SDL_GL_DeleteContext(SDL_GLContext c)
{
	(void)c;
	pthread_mutex_lock(&mu);
	let_go();
	over = true;
	pthread_cond_broadcast(&cv);
	pthread_mutex_unlock(&mu);
	eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	eglDestroyContext(dpy, ctx);
	ctx = EGL_NO_CONTEXT;
}

void SDL_DestroyWindow(SDL_Window *w) { (void)w; }
