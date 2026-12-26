/* SPDX-License-Identifier: MIT */
/* libdiatom.so, as GameService (:game) sees it. All calls are thread-safe and
 * may come from any thread; none needs the JVM. */
#ifndef PD_DIATOM_H
#define PD_DIATOM_H

#include <stdbool.h>
#include <stdint.h>
#include <android/native_window.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct pd_diatom_callbacks {
	void *user;
	/* The motor's strength, 0 (off) .. 65535, on each change. Called on
	 * diatom's own thread (not attached to the JVM) inside a frame: hand it on
	 * and return at once. NULL: diatom reports no motor. */
	void (*rumble)(void *user, uint16_t strength);
	/* diatom's loop is over and its socket closed. fresh = true after a game
	 * that drew with the GPU (N64, Dreamcast, PSP), whose core cannot run a
	 * second time in one process, and after a SIGTERM: the service should end
	 * this process and be bound again, as after a crash. false: it was told to
	 * QUIT. The last thing diatom's thread does. */
	void (*ended)(void *user, bool fresh);
} pd_diatom_callbacks;

typedef struct pd_diatom_config {
	/* As launch.sh passes them, argv[0] included:
	 *   diatom --socket PD_FILES/run/diatom.sock --cores PD_FILES/cores
	 *          --system <card>/Bios --save <card>/Saves --host-menu
	 * Copied. */
	int argc;
	const char *const *argv;
	const char *input_shm;   /* PD_FILES/run/input.shm */
	const char *log;         /* stdout and stderr of :game are appended here; NULL: left alone */
	const char *tmp;         /* PD_FILES/run, becomes TMPDIR */
	const char *userdata;    /* PD_FILES/userdata, becomes USERDATA_PATH and HOME (cores' shader and code caches) */
	pd_diatom_callbacks cb;
} pd_diatom_config;

/* Runs diatom's main loop on its own thread. Once per process; false if it
 * runs already or a thread could not be made. */
bool pd_diatom_start(const pd_diatom_config *cfg);

/* The game's surface came, changed size, or came back. Takes its own reference
 * on `win`; the caller releases its own as usual. w and h are the surface's
 * size in pixels, landscape. The first call may come before or after start. */
void pd_diatom_surface_set(ANativeWindow *win, int w, int h);

/* The surface is about to go (surfaceDestroyed): returns when nothing here
 * draws to it any more, usually within one frame, after 1 s at the latest.
 * The game, its GL context and the socket live on without one. */
void pd_diatom_surface_clear(void);

/* The app went to the background (Activity.onStop) or came back (onStart).
 * true: a running game is paused as if the launcher had sent PAUSE (PREVIEW,
 * then PAUSED for=background), its save RAM and its exit state are written -
 * so a process killed later loses nothing - and the audio stream is let go.
 * A game already paused in the menu is saved the same way. Returns at once;
 * SAVED path=<exit state> on the socket says the state is on disk. false: only
 * noted; the launcher sends RESUME when it wants the game to go on. */
void pd_diatom_background(bool background);

/* The app's window lost the focus or has it back. false: a running game's save
 * RAM, exit state and picture are written while it plays on, at most every 5 s
 * (sooner, and the request waits until then or until the focus is back); one
 * paused in the menu is saved as pd_diatom_background does. */
void pd_diatom_focus(bool focus);

#ifdef __cplusplus
}
#endif
#endif
