/* SPDX-License-Identifier: MIT */
/* Muse in the :muse process: MuseService starts it here, sends it the media
 * session's commands and hears what is playing. */
#include <android/log.h>
#include <jni.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cover.h"
#include "muse_android.h"

#define J(name) Java_com_plorp_android_muse_MuseService_##name

static JavaVM   *g_vm;
static jclass    g_cls;
static jmethodID g_on;
static JNIEnv   *g_env;                 /* Muse's own thread */

/* Tags are somebody else's text: bytes to Java, which decodes them without
 * the abort NewStringUTF has for bad UTF-8. */
static jbyteArray bytes(const char *s)
{
	jsize n = (jsize)strlen(s);
	jbyteArray a = (*g_env)->NewByteArray(g_env, n);

	if (a) (*g_env)->SetByteArrayRegion(g_env, a, 0, n, (const jbyte *)s);
	return a;
}

static void on_change(const muse_info *m)
{
	if ((*g_env)->PushLocalFrame(g_env, 8) < 0) return;
	(*g_env)->CallStaticVoidMethod(g_env, g_cls, g_on, (jint)m->state, bytes(m->path), bytes(m->title),
	                               bytes(m->artist), bytes(m->album), bytes(m->art), (jdouble)m->at, (jdouble)m->len,
	                               (jdouble)m->speed, (jboolean)m->book, (jboolean)m->next);
	if ((*g_env)->ExceptionCheck(g_env)) { (*g_env)->ExceptionDescribe(g_env); (*g_env)->ExceptionClear(g_env); }
	(*g_env)->PopLocalFrame(g_env, NULL);
}

static void *run(void *arg)
{
	(void)arg;
	(*g_vm)->AttachCurrentThread(g_vm, &g_env, NULL);
	muse_main();
	__android_log_print(ANDROID_LOG_ERROR, "muse", "ended");
	(*g_vm)->DetachCurrentThread(g_vm);
	return NULL;
}

/* Muse's log is stderr, which an app has not. */
static void *log_run(void *arg)
{
	FILE *f = fdopen((int)(intptr_t)arg, "r");
	char line[1024];

	while (f && fgets(line, sizeof line, f)) {
		line[strcspn(line, "\n")] = '\0';
		__android_log_write(ANDROID_LOG_INFO, "muse", line);
	}
	return NULL;
}

JNIEXPORT void JNICALL J(nativeStart)(JNIEnv *env, jclass cls, jstring ca)
{
	const char *s = (*env)->GetStringUTFChars(env, ca, NULL);
	pthread_t t;
	int p[2];

	if (s) { setenv("PD_CACERT", s, 1); (*env)->ReleaseStringUTFChars(env, ca, s); }
	(*env)->GetJavaVM(env, &g_vm);
	g_cls = (*env)->NewGlobalRef(env, cls);
	g_on = (*env)->GetStaticMethodID(env, cls, "onNative", "(I[B[B[B[B[BDDDZZ)V");
	if (!g_on) return;
	if (pipe(p) == 0) {
		dup2(p[1], 2);
		close(p[1]);
		setvbuf(stderr, NULL, _IOLBF, 1024);
		pthread_create(&t, NULL, log_run, (void *)(intptr_t)p[0]);
		pthread_detach(t);
	}
	muse_on_change = on_change;
	pthread_create(&t, NULL, run, NULL);
	pthread_detach(t);
}

JNIEXPORT void JNICALL J(nativeCommand)(JNIEnv *env, jclass cls, jstring line)
{
	const char *s = (*env)->GetStringUTFChars(env, line, NULL);

	(void)cls;
	if (s) { muse_ctl(s); (*env)->ReleaseStringUTFChars(env, line, s); }
}

JNIEXPORT void JNICALL J(nativeDuck)(JNIEnv *env, jclass cls, jboolean on)
{
	(void)env; (void)cls;
	pcm_duck(on);
}

/* The picture in a file, written to `base`.jpg or .png; its path, or null. */
JNIEXPORT jstring JNICALL J(nativeCover)(JNIEnv *env, jclass cls, jbyteArray path, jstring base)
{
	char in[1024], out[1024] = "";
	jsize n = (*env)->GetArrayLength(env, path);
	const char *b;

	(void)cls;
	if (n >= (jsize)sizeof in) return NULL;
	(*env)->GetByteArrayRegion(env, path, 0, n, (jbyte *)in);
	in[n] = '\0';
	b = (*env)->GetStringUTFChars(env, base, NULL);
	if (!b) return NULL;
	n = cover_extract(in, b, out, sizeof out);
	(*env)->ReleaseStringUTFChars(env, base, b);
	return n > 0 && out[0] ? (*env)->NewStringUTF(env, out) : NULL;
}
