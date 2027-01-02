/* SPDX-License-Identifier: MIT */
/* The video player in the :video process: VideoService runs plorpOS's
 * src/video/ here, on a thread of its own, once in the process's life. What
 * the player asks of its device is answered here (the pad, the sound's
 * place: player.h) and in pd_sdl.c (the screen). In libvideo.so. */
#include <android/native_window_jni.h>
#include <fcntl.h>
#include <jni.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "abswap.h"
#include "plat_tmp.h"
#include "platform.h"
#include "video/player.h"

#include "diatom_port.h"
#include "pd_crash.h"
#include "pd_sdl.h"
#include "pd_shm.h"

#define J(name) Java_com_plorp_android_VideoService_##name

int av_jni_set_java_vm(void *vm, void *log);   /* FFmpeg's, in libmpv.so: for MediaCodec */
/* tools/ffmpeg-mediacodec.patch. Not there in somebody's own libmpv.so: then it is not given up. */
extern int (*plorp_decoder_hook)(int ms) __attribute__((weak));

static JavaVM *vm;
static jclass cls;
static jmethodID focus_id;
static struct pd_input *page;
static char session[512];
static atomic_bool held;
static pthread_key_t detach_key;
static atomic_int result;
static sem_t done;

/* ---- the pad: run/video.shm, written by pd_bridge.c ---- */

static long long now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000ll + t.tv_nsec / 1000000;
}

bool plat_pad_init(void) { return page != NULL; }
void plat_input_flush(void) { if (page) atomic_store(&page->pressed, 0); }

void plat_pad_poll(in_state *st)
{
	static const struct { int bit; in_button b; } map[] = {
		{ DIATOM_BTN_LEFT, IN_LEFT }, { DIATOM_BTN_RIGHT, IN_RIGHT }, { DIATOM_BTN_UP, IN_UP }, { DIATOM_BTN_DOWN, IN_DOWN },
		{ DIATOM_BTN_A, IN_ACCEPT }, { DIATOM_BTN_B, IN_BACK }, { DIATOM_BTN_X, IN_X }, { DIATOM_BTN_Y, IN_Y },
		{ DIATOM_BTN_L1, IN_L1 }, { DIATOM_BTN_R1, IN_R1 }, { DIATOM_BTN_START, IN_START },
	};
	static struct { bool down, spent; long long since; } menu;
	static bool stick[4];                  /* half travel presses, a third lets go */
	static bool stale = true;              /* held since before it had the pad: not for it */
	uint32_t now, taps;
	int x, y, at[4];

	memset(st->pressed, 0, sizeof st->pressed);
	if (!page || !atomic_load(&page->focus)) {
		memset(st->down, 0, sizeof st->down);
		memset(stick, 0, sizeof stick);
		menu.down = false;
		stale = true;
		return;
	}
	now = atomic_load(&page->buttons);
	taps = atomic_exchange(&page->pressed, 0);
	x = atomic_load(&page->lx);
	y = atomic_load(&page->ly);
	at[0] = -x; at[1] = x; at[2] = -y; at[3] = y;
	for (int i = 0; i < 4; i++) stick[i] = at[i] > (stick[i] ? 10923 : 16384);
	if (stale) {
		if (now || stick[0] || stick[1] || stick[2] || stick[3]) return;
		stale = false;
		taps = 0;
	}
	for (size_t i = 0; i < sizeof map / sizeof *map; i++) {
		bool d = (now & DIATOM_BIT(map[i].bit)) || (i < 4 && stick[i]), tap = taps & DIATOM_BIT(map[i].bit);
		in_button b = map[i].b;

		if (b == IN_ACCEPT || b == IN_BACK) b = ab_press(b == IN_BACK, d || tap) ? IN_BACK : IN_ACCEPT;
		if ((d || tap) && !st->down[b]) st->pressed[b] = true;
		st->down[b] = d;
	}
	/* Menu as in menu_filter: on its way up, and not when it was held (the
	 * launcher's switcher, plat_run_video) or another button went with it. */
	{
		bool d = now & DIATOM_BIT(DIATOM_BTN_MENU), tap = taps & DIATOM_BIT(DIATOM_BTN_MENU);
		uint32_t others = now & ~(DIATOM_BIT(DIATOM_BTN_MENU) | DIATOM_BIT(DIATOM_BTN_START) | DIATOM_BIT(DIATOM_BTN_SELECT));

		if (d && !menu.down) { menu.since = now_ms(); menu.spent = false; }
		if (d && others) menu.spent = true;
		if (!d && (menu.down ? !menu.spent && now_ms() - menu.since < SWITCHER_HOLD_MS : tap)) st->pressed[IN_MENU] = true;
		menu.down = d;
	}
}

bool vp_leave_asked(void)
{
	uint32_t b = page && atomic_load(&page->focus) ? atomic_load(&page->buttons) | atomic_load(&page->pressed) : 0;

	return pd_sdl_quit_asked() || b & DIATOM_BIT(ab_swapped() ? DIATOM_BTN_A : DIATOM_BTN_B);
}

int vp_pointer(float *x, float *y)
{
	uint32_t p = page && atomic_load(&page->focus) ? atomic_load(&page->pointer) : 0;

	*x = (float)(p >> 16 & 0x7fff) / 0x7fff;
	*y = (float)(p & 0x7fff) / 0x7fff;
	return p & 0x80000000u ? 1 : p ? 0 : -1;
}

/* ---- the sound: Android's audio focus, and headsets that go ---- */

static pthread_mutex_t snd_mu = PTHREAD_MUTEX_INITIALIZER;
static struct { bool have, lost, told; int losses, unplugs; } snd;

static void detach(void *unused) { (void)unused; (*vm)->DetachCurrentThread(vm); }

static bool focus_take(void)
{
	JNIEnv *e = NULL;
	bool ok;

	if ((*vm)->GetEnv(vm, (void **)&e, JNI_VERSION_1_6) != JNI_OK) {
		if ((*vm)->AttachCurrentThread(vm, &e, NULL) != JNI_OK) return true;
		pthread_setspecific(detach_key, e);
	}
	ok = (*e)->CallStaticBooleanMethod(e, cls, focus_id);
	if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionDescribe(e); (*e)->ExceptionClear(e); return true; }
	return ok;
}

void vp_sink_playing(bool on)
{
	bool ask;

	pthread_mutex_lock(&snd_mu);
	ask = on && !snd.have && (!snd.lost || snd.told);
	if (ask) snd.have = true;              /* a loss from here on is a new one */
	pthread_mutex_unlock(&snd_mu);
	if (!ask) return;
	ask = focus_take();
	pthread_mutex_lock(&snd_mu);
	if (!ask) { snd.have = false; snd.lost = true; snd.told = false; snd.losses++; }   /* in a call, say */
	else if (snd.have) snd.lost = false;
	pthread_mutex_unlock(&snd_mu);
}

bool vp_sink_read(vp_sink *out, char *raw, size_t n)
{
	static int seen;
	bool gone;

	pthread_mutex_lock(&snd_mu);
	gone = snd.unplugs != seen;
	seen = snd.unplugs;
	snd.told = true;
	memset(out, 0, sizeof *out);
	out->none = snd.lost;
	out->named = !gone;
	snprintf(raw, n, "%d %d %d", snd.lost, snd.losses, gone);
	pthread_mutex_unlock(&snd_mu);
	return true;
}

bool vp_sink_parse(const char *line, vp_sink *out) { (void)line; (void)out; return false; }
void vp_sink_now(const char *raw) { (void)raw; }
void vp_sink_forget(void) { }
/* The bar of a level key the launcher took: Android has its own. */
bool vp_level_read(vp_level *out) { (void)out; return false; }

JNIEXPORT void JNICALL J(nativeFocusLost)(JNIEnv *e, jclass c)
{
	(void)e; (void)c;
	pthread_mutex_lock(&snd_mu);
	snd.have = false;
	snd.lost = true;
	snd.told = false;
	snd.losses++;
	pthread_mutex_unlock(&snd_mu);
}

JNIEXPORT void JNICALL J(nativeUnplugged)(JNIEnv *e, jclass c)
{
	(void)e; (void)c;
	pthread_mutex_lock(&snd_mu);
	snd.unplugs++;
	pthread_mutex_unlock(&snd_mu);
}

/* ---- MediaCodec that hangs, as at a damaged place on the T618 ---- */

#define NOWHERE_MS 3000                /* a picture takes 0.03 s, and 0.3 s on the One35 where it struggles */
static atomic_llong dec_since;
static atomic_bool dec_drop;

long long vp_decoder_since(void) { return atomic_load(&dec_since); }
void vp_decoder_drop(void) { atomic_store(&dec_drop, true); }

static int decoder(int ms);
#ifdef PD_DEBUG
/* run/debug-decoder: "l" it gets nowhere, "c" a call into it does not come back. */
static bool frozen(void)
{
	static const char file[] = PLAT_TMP "/debug-decoder";
	FILE *f = fopen(file, "re");
	int how = f ? fgetc(f) : 0;

	if (f) fclose(f);
	for (int ms = 1; how == 'c' || how == 'l'; ms += 10) {
		usleep(10000);
		if (how == 'l' && decoder(ms)) { unlink(file); return true; }
	}
	return false;
}
#else
static bool frozen(void) { return false; }
#endif

/* From the decoder's thread, which mpv waits for. */
static int decoder(int ms)
{
	struct timespec t;

	if (ms > 0) return ms >= NOWHERE_MS || atomic_load(&dec_drop);
	clock_gettime(CLOCK_BOOTTIME, &t);
	atomic_store(&dec_since, ms ? 0 : t.tv_sec * 1000ll + t.tv_nsec / 1000000);
	atomic_store(&dec_drop, false);
	return ms ? 0 : frozen();
}

/* ---- its life ---- */

bool vp_held(void) { return atomic_load(&held); }
void vp_frame_rate(double fps) { pd_sdl_frame_rate(fps); }

void vp_exit(int rc)
{
	atomic_store(&result, rc);
	sem_post(&done);
	for (;;) pause();                      /* the service ends the process */
}

static void *player(void *unused)
{
	char *argv[] = { "plorpos-video", session, NULL };

	(void)unused;
	vp_exit(vp_main(2, argv));
}

JNIEXPORT jint JNI_OnLoad(JavaVM *v, void *unused)
{
	JNIEnv *e;
	jclass c;

	(void)unused;
	vm = v;
	if ((*vm)->GetEnv(vm, (void **)&e, JNI_VERSION_1_6) != JNI_OK) return JNI_ERR;
	c = (*e)->FindClass(e, "com/plorp/android/VideoService");
	if (!c || !(focus_id = (*e)->GetStaticMethodID(e, c, "focusTake", "()Z"))) return JNI_ERR;
	cls = (*e)->NewGlobalRef(e, c);
	pthread_key_create(&detach_key, detach);
	av_jni_set_java_vm(vm, NULL);
	if (&plorp_decoder_hook) plorp_decoder_hook = decoder;
	return JNI_VERSION_1_6;
}

static void copy(JNIEnv *e, jstring s, char *out, size_t n)
{
	const char *p = (*e)->GetStringUTFChars(e, s, NULL);

	snprintf(out, n, "%s", p ? p : "");
	if (p) (*e)->ReleaseStringUTFChars(e, s, p);
}

/* The player from its start to its end: its exit status. */
JNIEXPORT jint JNICALL J(nativeRun)(JNIEnv *e, jclass c, jstring path, jstring input, jstring fonts, jstring log)
{
	pthread_attr_t a;
	pthread_t t;
	char s[512];
	int fd;

	(void)c;
	copy(e, log, s, sizeof s);
	if ((fd = open(s, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600)) >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); }
	setvbuf(stderr, NULL, _IOLBF, 1024);
	crash_catch();
	copy(e, input, s, sizeof s);
	page = pd_input_open(s, false);
	copy(e, fonts, s, sizeof s);
	setenv("VIDEO_FONTS", s, 1);
	copy(e, path, session, sizeof session);
	sem_init(&done, 0, 0);
	pthread_attr_init(&a);
	pthread_attr_setstacksize(&a, 4 << 20);
	if (pthread_create(&t, &a, player, NULL) != 0) return 1;
	while (sem_wait(&done) != 0) { }
	return atomic_load(&result);
}

JNIEXPORT void JNICALL J(nativeSurface)(JNIEnv *e, jclass c, jobject surface, jint w, jint h)
{
	ANativeWindow *win = surface ? ANativeWindow_fromSurface(e, surface) : NULL;

	(void)c;
	pd_sdl_window(win, w, h);
	if (win) ANativeWindow_release(win);
}

JNIEXPORT void JNICALL J(nativeHold)(JNIEnv *e, jclass c, jboolean on) { (void)e; (void)c; atomic_store(&held, on); }
JNIEXPORT void JNICALL J(nativeStop)(JNIEnv *e, jclass c) { (void)e; (void)c; pd_sdl_quit(); }
