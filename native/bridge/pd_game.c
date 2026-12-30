/* SPDX-License-Identifier: MIT */
/* GameService's side of pd_diatom.h. In libdiatom.so. */
#include <android/native_window_jni.h>
#include <jni.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

#include "pd_crash.h"
#include "pd_diatom.h"
#include "pd_pvr.h"

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int strength;            /* the motor, as diatom last set it */
static bool changed;

static void rumble(void *user, uint16_t s)
{
	(void)user;
	pthread_mutex_lock(&mu);
	strength = s;
	changed = true;
	pthread_cond_signal(&cv);
	pthread_mutex_unlock(&mu);
}

/* Either way this process has nothing left to do; the launcher side binds a
 * new one. SIGKILL: the cores' exit handlers must not run. */
static void ended(void *user, bool fresh)
{
	(void)user; (void)fresh;
	kill(getpid(), SIGKILL);
}

#define J(name) Java_com_plorp_android_GameService_##name

/* Blocks until the strength changes. */
JNIEXPORT jint JNICALL J(nativeRumbleWait)(JNIEnv *e, jclass c)
{
	int s;

	(void)e; (void)c;
	pthread_mutex_lock(&mu);
	while (!changed) pthread_cond_wait(&cv, &mu);
	changed = false;
	s = strength;
	pthread_mutex_unlock(&mu);
	return s;
}

/* args: diatom's argv. dirs: input page, log, tmp, userdata. */
JNIEXPORT jboolean JNICALL J(nativeStart)(JNIEnv *e, jclass c, jobjectArray args, jobjectArray dirs)
{
	pd_diatom_config cfg = { .cb = { .rumble = rumble, .ended = ended } };
	const char *argv[32], *d[4];
	int i, n = (*e)->GetArrayLength(e, args);

	(void)c;
	if (n > 31) return JNI_FALSE;
	/* Never released: called once per process. */
	for (i = 0; i < n; i++) argv[i] = (*e)->GetStringUTFChars(e, (*e)->GetObjectArrayElement(e, args, i), NULL);
	argv[n] = NULL;
	for (i = 0; i < 4; i++) d[i] = (*e)->GetStringUTFChars(e, (*e)->GetObjectArrayElement(e, dirs, i), NULL);
	crash_catch();
	pd_pvr_settings();
	setrlimit(RLIMIT_CORE, &(struct rlimit) { 0, 0 });   /* native PICO-8 inherits it: no core file in the player's folder */
	cfg.argc = n;
	cfg.argv = argv;
	cfg.input_shm = d[0];
	cfg.log = d[1];
	cfg.tmp = d[2];
	cfg.userdata = d[3];
	return pd_diatom_start(&cfg);
}

JNIEXPORT void JNICALL J(nativeSurface)(JNIEnv *e, jclass c, jobject surface, jint w, jint h)
{
	ANativeWindow *win = surface ? ANativeWindow_fromSurface(e, surface) : NULL;

	(void)c;
	if (!win) { pd_diatom_surface_clear(); return; }
	pd_diatom_surface_set(win, w, h);
	ANativeWindow_release(win);
}

JNIEXPORT void JNICALL J(nativeBackground)(JNIEnv *e, jclass c, jboolean on)
{
	(void)e; (void)c;
	pd_diatom_background(on);
}

JNIEXPORT void JNICALL J(nativeFocus)(JNIEnv *e, jclass c, jboolean on)
{
	(void)e; (void)c;
	pd_diatom_focus(on);
}
