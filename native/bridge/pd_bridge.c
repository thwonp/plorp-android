/* SPDX-License-Identifier: MIT */
/* pd_bridge.h over JNI, and the writer of the input page. In libmain.so.
 * com.plorp.android.Bridge is the other side. */
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/keycodes.h>
#include <android/log.h>
#include <fcntl.h>
#include <jni.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <sys/eventfd.h>
#include <time.h>
#include <unistd.h>

#include "diatom_port.h"
#include "pd_bridge.h"
#include "pd_touch.h"
#include "pd_shm.h"

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "plorp", __VA_ARGS__)

static JavaVM *vm;
static jclass cls;
static pthread_key_t detach_key;

static void detach(void *unused) { (void)unused; (*vm)->DetachCurrentThread(vm); }

static JNIEnv *env_get(void)
{
	JNIEnv *e = NULL;

	if (!vm) return NULL;
	if ((*vm)->GetEnv(vm, (void **)&e, JNI_VERSION_1_6) == JNI_OK) return e;
	if ((*vm)->AttachCurrentThread(vm, &e, NULL) != JNI_OK) return NULL;
	pthread_setspecific(detach_key, e);
	return e;
}

JNIEXPORT jint JNI_OnLoad(JavaVM *v, void *unused)
{
	JNIEnv *e;
	jclass c;

	(void)unused;
	vm = v;
	pthread_key_create(&detach_key, detach);
	e = env_get();
	c = e ? (*e)->FindClass(e, "com/plorp/android/Bridge") : NULL;
	if (!c) return JNI_ERR;
	cls = (*e)->NewGlobalRef(e, c);
	return JNI_VERSION_1_6;
}

/* Calls a static Bridge method. Method ids are looked up once per call site. */
static bool fail(JNIEnv *e, const char *name)
{
	if (!(*e)->ExceptionCheck(e)) return false;
	(*e)->ExceptionDescribe(e);
	(*e)->ExceptionClear(e);
	LOGE("Bridge.%s threw", name);
	return true;
}
#define CALL(ret, none, Type, name, sig, ...) do {                             \
	static jmethodID m;                                                    \
	JNIEnv *e = env_get();                                                 \
	ret r;                                                                 \
	if (!e) return none;                                                   \
	if (!m && !(m = (*e)->GetStaticMethodID(e, cls, name, sig))) {         \
		fail(e, name); return none; }                                  \
	r = (ret)(*e)->CallStatic##Type##Method(e, cls, m, ##__VA_ARGS__);     \
	return fail(e, name) ? none : r;                                       \
} while (0)
#define CALLV(name, sig, ...) do {                                             \
	static jmethodID m;                                                    \
	JNIEnv *e = env_get();                                                 \
	if (!e) return;                                                        \
	if (!m && !(m = (*e)->GetStaticMethodID(e, cls, name, sig))) {         \
		fail(e, name); return; }                                       \
	(*e)->CallStaticVoidMethod(e, cls, m, ##__VA_ARGS__);                  \
	fail(e, name);                                                         \
} while (0)

static bool call_str(const char *name, const char *arg)
{
	JNIEnv *e = env_get();
	jmethodID m;
	jstring s;
	bool r;

	if (!e || !arg) return false;
	if (!(m = (*e)->GetStaticMethodID(e, cls, name, "(Ljava/lang/String;)Z"))) { fail(e, name); return false; }
	s = (*e)->NewStringUTF(e, arg);
	r = (*e)->CallStaticBooleanMethod(e, cls, m, s);
	(*e)->DeleteLocalRef(e, s);
	return !fail(e, name) && r;
}

/* ---- input page ---------------------------------------------------------- */

static struct pd_input *in, *vin;      /* the game's page, the video player's */
static uint32_t keys, hat, trig;       /* DIATOM_BTN_* bits by where they came from */
static bool chord;                     /* Start held, then Select: MENU */

static void buttons_write(void)
{
	uint32_t b = keys | hat | trig;

	if (chord) b |= DIATOM_BIT(DIATOM_BTN_MENU);
	if (in && atomic_load(&in->buttons) != b) pd_input_buttons(in, b);
	if (vin && atomic_load(&vin->buttons) != b) pd_input_buttons(vin, b);
}

static int key_bit(int k)
{
	switch (k) {
	case AKEYCODE_DPAD_UP:       return DIATOM_BTN_UP;
	case AKEYCODE_DPAD_DOWN:     return DIATOM_BTN_DOWN;
	case AKEYCODE_DPAD_LEFT:     return DIATOM_BTN_LEFT;
	case AKEYCODE_DPAD_RIGHT:    return DIATOM_BTN_RIGHT;
	case AKEYCODE_BUTTON_A:      return DIATOM_BTN_A;
	case AKEYCODE_BUTTON_B:      return DIATOM_BTN_B;
	case AKEYCODE_BUTTON_X:      return DIATOM_BTN_X;
	case AKEYCODE_BUTTON_Y:      return DIATOM_BTN_Y;
	case AKEYCODE_BUTTON_L1:     return DIATOM_BTN_L1;
	case AKEYCODE_BUTTON_R1:     return DIATOM_BTN_R1;
	case AKEYCODE_BUTTON_L2:     return DIATOM_BTN_L2;
	case AKEYCODE_BUTTON_R2:     return DIATOM_BTN_R2;
	case AKEYCODE_BUTTON_THUMBL: return DIATOM_BTN_L3;
	case AKEYCODE_BUTTON_THUMBR: return DIATOM_BTN_R3;
	case AKEYCODE_BUTTON_SELECT: return DIATOM_BTN_SELECT;
	case AKEYCODE_BUTTON_START:  return DIATOM_BTN_START;
	case AKEYCODE_BUTTON_MODE:
	case AKEYCODE_BACK:          return DIATOM_BTN_MENU;
	}
	return -1;
}

JNIEXPORT void JNICALL Java_com_plorp_android_Bridge_nativeInputOpen(JNIEnv *e, jclass c, jstring path, jboolean video)
{
	const char *p = (*e)->GetStringUTFChars(e, path, NULL);
	struct pd_input **to = video ? &vin : &in;

	(void)c;
	if (!*to && p && !(*to = pd_input_open(p, true))) LOGE("no input page at %s", p);
	if (p) (*e)->ReleaseStringUTFChars(e, path, p);
}

JNIEXPORT jboolean JNICALL Java_com_plorp_android_Bridge_nativeKey(JNIEnv *e, jclass c, jint code, jboolean down)
{
	int b = key_bit(code);

	(void)e; (void)c;
	if (b < 0) return JNI_FALSE;
	if (down) keys |= DIATOM_BIT(b); else keys &= ~DIATOM_BIT(b);
	if (b == DIATOM_BTN_SELECT)
		chord = down && (keys & DIATOM_BIT(DIATOM_BTN_START));
	buttons_write();
	return JNI_TRUE;
}

/* Written by Android's UI thread, read by the launcher's; what does not fit is dropped. */
static char             text[64];
static _Atomic unsigned text_in, text_out;

JNIEXPORT void JNICALL Java_com_plorp_android_Bridge_nativeText(JNIEnv *e, jclass c, jint ch)
{
	unsigned i = text_in;

	(void)e; (void)c;
	if (ch < ' ' || ch > '~' || i - text_out >= sizeof text) return;
	text[i % sizeof text] = (char)ch;
	text_in = i + 1;
}

int pd_text_take(void)
{
	unsigned i = text_out;
	int ch;

	if (i == text_in) return 0;
	ch = text[i % sizeof text];
	text_out = i + 1;
	return ch;
}

static int16_t ax(float v)
{
	return v <= -1.f ? -32768 : v >= 1.f ? 32767 : (int16_t)(v * 32767.f);
}

JNIEXPORT void JNICALL Java_com_plorp_android_Bridge_nativeAxes(JNIEnv *e, jclass c,
	jfloat lx, jfloat ly, jfloat rx, jfloat ry, jfloat hx, jfloat hy, jfloat lt, jfloat rt)
{
	(void)e; (void)c;
	hat = (hx < -.5f ? DIATOM_BIT(DIATOM_BTN_LEFT) : 0) | (hx > .5f ? DIATOM_BIT(DIATOM_BTN_RIGHT) : 0) |
	      (hy < -.5f ? DIATOM_BIT(DIATOM_BTN_UP) : 0)   | (hy > .5f ? DIATOM_BIT(DIATOM_BTN_DOWN) : 0);
	trig = (lt > .4f ? DIATOM_BIT(DIATOM_BTN_L2) : 0) | (rt > .4f ? DIATOM_BIT(DIATOM_BTN_R2) : 0);
	if (vin) { atomic_store(&vin->lx, ax(lx)); atomic_store(&vin->ly, ax(ly)); pd_input_commit(vin); }
	if (!in) { buttons_write(); return; }
	atomic_store(&in->lx, ax(lx)); atomic_store(&in->ly, ax(ly));
	atomic_store(&in->rx, ax(rx)); atomic_store(&in->ry, ax(ry));
	pd_input_commit(in);
	buttons_write();
}

JNIEXPORT void JNICALL Java_com_plorp_android_Bridge_nativePointer(JNIEnv *e, jclass c, jboolean down, jfloat x, jfloat y)
{
	int xi = x <= 0 ? 0 : x >= 1 ? 0x7fff : (int)(x * 0x7fff), yi = y <= 0 ? 0 : y >= 1 ? 0x7fff : (int)(y * 0x7fff);

	(void)e; (void)c;
	if (vin && (!down || atomic_load(&vin->focus))) {
		atomic_store(&vin->pointer, PD_POINTER(down, xi, yi));
		pd_input_commit(vin);
		if (down) return;
	}
	if (!in) return;
	atomic_store(&in->pointer, PD_POINTER(down, xi, yi));
	pd_input_commit(in);
}

/* The fingers over a game or a video. */
static _Atomic int touch_got, touch_efd = -1;

int pd_touch_fd(void)
{
	if (atomic_load(&touch_efd) < 0) atomic_store(&touch_efd, eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC));
	return atomic_load(&touch_efd);
}

int pd_touch_take(void)
{
	uint64_t n;

	if (atomic_load(&touch_efd) >= 0) (void)!read(atomic_load(&touch_efd), &n, sizeof n);
	return atomic_exchange(&touch_got, 0);
}

JNIEXPORT void JNICALL Java_com_plorp_android_Bridge_nativeFinger(JNIEnv *e, jclass c, jint what, jint id, jfloat x, jfloat y, jfloat side)
{
	static pd_multi m;             /* the UI thread's */
	struct timespec t;
	pd_touch g;

	(void)e; (void)c;
	clock_gettime(CLOCK_MONOTONIC, &t);
	g = pd_multi_step(&m, (pd_finger)what, id, x, y, side, (unsigned)(t.tv_sec * 1000 + t.tv_nsec / 1000000));
	if (g != PD_TOUCH_TAP3 && g != PD_TOUCH_PINCH) return;   /* spread: the switcher's only */
	atomic_store(&touch_got, g);
	if (atomic_load(&touch_efd) >= 0) { uint64_t one = 1; (void)!write(atomic_load(&touch_efd), &one, sizeof one); }
}

static unsigned touch_ms;        /* the UI thread's */
unsigned pd_touch_time(void) { return touch_ms; }
JNIEXPORT void JNICALL Java_com_plorp_android_Bridge_nativeTouchTime(JNIEnv *e, jclass c, jint ms) { (void)e; (void)c; touch_ms = (unsigned)ms; }

/* The window lost focus: Android sends no key-ups then. */
JNIEXPORT void JNICALL Java_com_plorp_android_Bridge_nativeRelease(JNIEnv *e, jclass c)
{
	(void)e; (void)c;
	keys = hat = trig = 0;
	chord = false;
	if (vin) { atomic_store(&vin->lx, 0); atomic_store(&vin->ly, 0); atomic_store(&vin->pointer, 0); }
	if (!in) { buttons_write(); return; }
	atomic_store(&in->lx, 0); atomic_store(&in->ly, 0);
	atomic_store(&in->rx, 0); atomic_store(&in->ry, 0);
	atomic_store(&in->pointer, 0);
	pd_input_commit(in);
	buttons_write();
}

JNIEXPORT jboolean JNICALL Java_com_plorp_android_Bridge_nativeGameFocus(JNIEnv *e, jclass c)
{
	(void)e; (void)c;
	return in && atomic_load(&in->focus) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL Java_com_plorp_android_Bridge_nativeVideoFocus(JNIEnv *e, jclass c)
{
	(void)e; (void)c;
	return vin && atomic_load(&vin->focus) ? JNI_TRUE : JNI_FALSE;
}

/* The Java side's, for a player that ended by itself. */
JNIEXPORT void JNICALL Java_com_plorp_android_Bridge_nativeVideoFocusSet(JNIEnv *e, jclass c, jboolean on)
{
	(void)e; (void)c;
	if (!vin) return;
	atomic_store(&vin->focus, on);
	pd_input_commit(vin);
}

/* stdout and stderr of the main process to a file, truncated, `line` first. */
JNIEXPORT void JNICALL Java_com_plorp_android_Bridge_nativeLogTo(JNIEnv *e, jclass c, jstring path, jstring line)
{
	const char *l;
	const char *p = (*e)->GetStringUTFChars(e, path, NULL);
	int fd = p ? open(p, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | O_CLOEXEC, 0600) : -1;

	(void)c;
	if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); }
	if (p) (*e)->ReleaseStringUTFChars(e, path, p);
	if (!(l = (*e)->GetStringUTFChars(e, line, NULL))) return;
	fprintf(stderr, "%s\n", l);
	(*e)->ReleaseStringUTFChars(e, line, l);
}

/* ---- pd_bridge.h --------------------------------------------------------- */

static void game_show(bool on) { CALLV("gameShow", "(Z)V", (jboolean)on); }

static void focus_set(uint32_t on)
{
	if (!in) return;
	atomic_store(&in->focus, on);
	pd_input_commit(in);
}

void pd_game_show(bool on)
{
	if (on) { game_show(true); focus_set(1); return; }
	focus_set(0);
	/* The menu's frame and the switch must reach the screen together: a frame
	 * whose GPU work is not done is latched after the switch, and the frame
	 * before it (the shelf) flashes. */
	if (eglGetCurrentContext() != EGL_NO_CONTEXT) glFinish();
	game_show(false);
}

void pd_video_show(bool on)
{
	if (!on && eglGetCurrentContext() != EGL_NO_CONTEXT) glFinish();   /* as pd_game_show */
	CALLV("videoShow", "(Z)V", (jboolean)on);
}
bool pd_video_start(const char *session)
{
	if (vin) atomic_store(&vin->pressed, 0);
	return call_str("videoStart", session);
}
bool pd_video_menu_held(void)
{
	uint32_t b = vin ? atomic_load(&vin->buttons) : 0;

	if (chord) b &= ~(DIATOM_BIT(DIATOM_BTN_START) | DIATOM_BIT(DIATOM_BTN_SELECT));
	return b == DIATOM_BIT(DIATOM_BTN_MENU);
}
bool pd_menu_pressed(void)
{
	uint32_t m = DIATOM_BIT(DIATOM_BTN_MENU);

	return vin && atomic_fetch_and(&vin->pressed, ~m) & m;
}
static bool video_there(void)    { CALL(jboolean, JNI_TRUE, Boolean, "videoThere", "()Z"); }
bool pd_video_gone_back(bool swapped)
{
	return vin && atomic_load(&vin->pressed) & DIATOM_BIT(swapped ? DIATOM_BTN_A : DIATOM_BTN_B) && !video_there();
}
void pd_video_stop(void)         { CALLV("videoStop", "()V"); }
static int video_poll(void)      { CALL(jint, 1000, Int, "videoPoll", "()I"); }
pd_video_state pd_video_poll(int *rc)
{
	int r = video_poll();              /* Bridge.videoPoll: 1000 none, 1001 on, or the exit status */

	if (r == 1000) return PD_VIDEO_NONE;
	if (r == 1001) return PD_VIDEO_ON;
	if (rc) *rc = r;
	return PD_VIDEO_OVER;
}
static int video_cap(int i)      { CALL(jint, 0, Int, "videoCap", "(I)I", (jint)i); }
static pd_video_caps video_caps;
static void video_caps_ask(void)
{
	int *v = (int *)&video_caps;

	for (int i = 0; i < (int)(sizeof video_caps / sizeof *v); i++) v[i] = video_cap(i);
}
const pd_video_caps *pd_video_caps_get(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;

	pthread_once(&once, video_caps_ask);
	return &video_caps;
}

bool pd_game_service_start(void) { CALL(jboolean, false, Boolean, "gameServiceStart", "()Z"); }
bool pd_game_service_up(void)    { CALL(jboolean, false, Boolean, "gameServiceUp", "()Z"); }
bool pd_muse_service_start(void) { CALL(jboolean, false, Boolean, "museServiceStart", "()Z"); }
void pd_apps_refresh(void)       { CALLV("appsRefresh", "()V"); }
unsigned pd_apps_generation(void){ CALL(jint, 0, Int, "appsGeneration", "()I"); }
bool pd_app_launch(const char *c){ return call_str("appLaunch", c); }
bool pd_app_info(const char *c)  { return call_str("appInfo", c); }
int  pd_home_event(void)         { CALL(jint, 0, Int, "homeEvent", "()I"); }
bool pd_open_settings(pd_settings_page p) { CALL(jboolean, false, Boolean, "openSettings", "(I)Z", (jint)p); }
bool pd_is_home(void)            { CALL(jboolean, false, Boolean, "isHome", "()Z"); }
bool pd_volumes(void)            { CALL(jboolean, false, Boolean, "volumes", "()Z"); }
bool pd_folder_set(const char *p){ return call_str("folderSet", p); }
bool pd_leave(bool restart)      { CALL(jboolean, false, Boolean, "leave", "(Z)Z", (jboolean)restart); }
/* A call that fails is "damaged", never "fine". */
pd_update pd_update_check(void)  { CALL(jint, PD_UPDATE_DAMAGED, Int, "updateCheck", "()I"); }
bool pd_update_allowed(void)     { CALL(jboolean, false, Boolean, "updateAllowed", "()Z"); }
bool pd_update_open(void)        { CALL(jboolean, false, Boolean, "updateOpen", "()Z"); }
bool pd_update_is_open(void)     { CALL(jboolean, false, Boolean, "updateIsOpen", "()Z"); }
bool pd_has_files_access(void)   { CALL(jboolean, false, Boolean, "hasFilesAccess", "()Z"); }
int  pd_battery_percent(void)    { CALL(jint, -1, Int, "batteryPercent", "()I"); }
bool pd_battery_charging(void)   { CALL(jboolean, false, Boolean, "batteryCharging", "()Z"); }
bool pd_wifi_connected(void)     { CALL(jboolean, false, Boolean, "wifiConnected", "()Z"); }

static int volume(int which)     { CALL(jint, 0, Int, "volume", "(I)I", (jint)which); }
int  pd_volume_get(int *max)     { if (max) *max = volume(1); return volume(0); }
void pd_volume_set(int level)    { CALLV("volumeSet", "(I)V", (jint)level); }
int  pd_brightness_get(void)     { CALL(jint, -1, Int, "brightness", "()I"); }
void pd_brightness_set(int p)    { CALLV("brightnessSet", "(I)V", (jint)p); }
bool pd_face_swap_default(void)  { CALL(jboolean, false, Boolean, "faceSwapDefault", "()Z"); }
bool pd_has_sticks(void)         { CALL(jboolean, false, Boolean, "hasSticks", "()Z"); }
bool pd_menu_hold_is_home(void)  { CALL(jboolean, false, Boolean, "menuHoldIsHome", "()Z"); }
void pd_face_swap(bool on)       { CALLV("setFaceSwap", "(Z)V", (jboolean)on); }
void pd_keep_screen_on(bool on)  { CALLV("keepScreenOn", "(Z)V", (jboolean)on); }
void pd_rumble(unsigned s, unsigned ms) { CALLV("rumble", "(II)V", (jint)s, (jint)ms); }
float pd_refresh_hz(void)        { CALL(jfloat, 60.f, Float, "refreshHz", "()F"); }
