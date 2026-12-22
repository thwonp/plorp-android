/* SPDX-License-Identifier: MIT */
/* GameService's side of pd_diatom.h. In libdiatom.so. */
#include <android/native_window_jni.h>
#include <dlfcn.h>
#include <jni.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>
#include <unwind.h>

#include "pd_diatom.h"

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

/* ---- a crashing core ----
 * Android's own handler would put "plorp has stopped" over the shelf the
 * player is back at already. Ours writes where it was to diatom.log and ends
 * the process. A core's own handler (fast memory access) comes before it. */
static int frames;

static void where(uintptr_t pc)
{
	Dl_info d;
	char b[256];
	int n;

	if (dladdr((void *)pc, &d) && d.dli_fname) {
		const char *f = strrchr(d.dli_fname, '/');
		n = snprintf(b, sizeof b, "crash:   %s +0x%lx %s\n", f ? f + 1 : d.dli_fname,
		             (unsigned long)(pc - (uintptr_t)d.dli_fbase), d.dli_sname ? d.dli_sname : "");
	} else n = snprintf(b, sizeof b, "crash:   0x%lx\n", (unsigned long)pc);
	if (write(2, b, n < (int)sizeof b ? n : (int)sizeof b - 1) < 0) return;
}

static _Unwind_Reason_Code frame(struct _Unwind_Context *c, void *unused)
{
	uintptr_t pc = _Unwind_GetIP(c);

	(void)unused;
	if (pc) where(pc);
	return ++frames < 24 ? _URC_NO_REASON : _URC_END_OF_STACK;
}

static void crashed(int sig, siginfo_t *si, void *uc)
{
	char b[128];
	int n;

	signal(SIGALRM, SIG_DFL);
	alarm(2);               /* the lookups below may hang on a lock the crash holds */
	n = snprintf(b, sizeof b, "crash: signal %d code %d at %p, pc:\n", sig, si->si_code, si->si_addr);
	if (write(2, b, n) > 0) where(((ucontext_t *)uc)->uc_mcontext.pc);
	_Unwind_Backtrace(frame, NULL);
	kill(getpid(), SIGKILL);
}

static void crash_catch(void)
{
	static const int sigs[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT };
	struct sigaction sa = { .sa_sigaction = crashed, .sa_flags = SA_SIGINFO | SA_ONSTACK };
	unsigned i;

	for (i = 0; i < sizeof sigs / sizeof *sigs; i++) sigaction(sigs[i], &sa, NULL);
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
