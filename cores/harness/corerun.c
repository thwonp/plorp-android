/* corerun: run one libretro core without a frontend and time it. Test tool, not shipped.
 *   corerun CORE.so GAME [-n frames] [-w warmup] [-s sysdir] [-d savedir] [-o key=value]... [-p] [-i script] [-S dir] [-e every] [-t]
 * -p  pace to the core's fps after the warm-up (default: as fast as it goes)   -t  save-state round trip at the end
 * -i  buttons as FRAME:BUTTON[+BUTTON]:LENGTH[:EVERY:UNTIL],...; "auto": Start and A tapped in turn, a direction held
 *     between; "drive[A][:N]": through the menus with Start and B (or A), driving from frame N; "none" for attract mode
 * -S  write screenshots (PPM) there, one every -e frames
 * Core options come from SET_VARIABLES defaults, as with a frontend that knows no newer version. */
#include <dlfcn.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "libretro.h"

#define SYM(ret, name, ...) static ret (*p_##name)(__VA_ARGS__)
SYM(void, retro_init, void); SYM(void, retro_deinit, void); SYM(void, retro_run, void); SYM(void, retro_unload_game, void);
SYM(unsigned, retro_api_version, void); SYM(bool, retro_load_game, const struct retro_game_info *);
SYM(void, retro_get_system_info, struct retro_system_info *); SYM(void, retro_get_system_av_info, struct retro_system_av_info *);
SYM(void, retro_set_environment, retro_environment_t); SYM(void, retro_set_video_refresh, retro_video_refresh_t);
SYM(void, retro_set_audio_sample, retro_audio_sample_t); SYM(void, retro_set_audio_sample_batch, retro_audio_sample_batch_t);
SYM(void, retro_set_input_poll, retro_input_poll_t); SYM(void, retro_set_input_state, retro_input_state_t);
SYM(void, retro_set_controller_port_device, unsigned, unsigned);
SYM(size_t, retro_serialize_size, void); SYM(bool, retro_serialize, void *, size_t); SYM(bool, retro_unserialize, const void *, size_t);

static const char *sysdir = "/sdcard/plorp/Bios", *savedir = "/data/local/tmp/pd/save", *shots, *script;
static struct { char k[96], v[160]; } opt[512];
static int nopt, fmt = RETRO_PIXEL_FORMAT_0RGB1555, frame_no, every = 600, shot_due, verbose;
static unsigned vw, vh, uniq; static long samples; static bool hw_on;
static struct retro_hw_render_callback hw;
static EGLDisplay dpy; static EGLSurface surf; static GLuint fbo;

static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static void core_log(enum retro_log_level l, const char *f, ...)
{
	va_list a;
	if (l < RETRO_LOG_WARN && !verbose) return;
	va_start(a, f); fprintf(stderr, "[core %d] ", l); vfprintf(stderr, f, a); va_end(a);
}
static int opt_find(const char *k) { for (int i = 0; i < nopt; i++) if (!strcmp(opt[i].k, k)) return i; return -1; }
static void opt_set(const char *k, const char *v, size_t n, bool force)
{
	int i = opt_find(k);
	if (i >= 0 && !force) return; /* the command line wins */
	if (i < 0) { if (nopt == 512) return; i = nopt++; }
	snprintf(opt[i].k, sizeof opt[i].k, "%s", k); snprintf(opt[i].v, sizeof opt[i].v, "%.*s", (int)n, v);
}
static retro_audio_buffer_status_callback_t buf_status; static int drawn;
static uintptr_t cur_fb(void) { return fbo; }
static retro_proc_address_t gl_proc(const char *s) { return (retro_proc_address_t)eglGetProcAddress(s); }

static bool gl_start(int major)
{
	const EGLint c[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, major >= 3 ? 0x40 : 4, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
		EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE };
	const EGLint s[] = { EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE }, x[] = { EGL_CONTEXT_CLIENT_VERSION, major, EGL_NONE };
	EGLConfig cfg; EGLint n; EGLContext ctx; GLuint tex, rb;
	dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	if (!eglInitialize(dpy, NULL, NULL) || !eglChooseConfig(dpy, c, &cfg, 1, &n) || n < 1) return false;
	surf = eglCreatePbufferSurface(dpy, cfg, s); ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, x);
	if (!ctx || !eglMakeCurrent(dpy, surf, surf, ctx)) return false;
	glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2048, 2048, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
	glGenRenderbuffers(1, &rb); glBindRenderbuffer(GL_RENDERBUFFER, rb);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, 2048, 2048);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rb);
	printf("gl: %s, %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
	return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

static bool env(unsigned cmd, void *data)
{
	switch (cmd & ~RETRO_ENVIRONMENT_EXPERIMENTAL) {
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: fmt = *(const enum retro_pixel_format *)data; return true;
	case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char **)data = sysdir; return true;
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)data = savedir; return true;
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)data)->log = core_log; return true;
	case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)data = true; return true;
	case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *(unsigned *)data = 0; return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)data = false; return true;
	case RETRO_ENVIRONMENT_SET_VARIABLES:
		for (const struct retro_variable *v = data; v && v->key; v++) {
			const char *d = v->value ? strstr(v->value, "; ") : NULL;
			if (d) opt_set(v->key, d + 2, strcspn(d + 2, "|"), false);
		}
		return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE: {
		struct retro_variable *v = data; int i = opt_find(v->key);
		v->value = i < 0 ? NULL : opt[i].v; return i >= 0; }
	case RETRO_ENVIRONMENT_SET_HW_RENDER: {
		struct retro_hw_render_callback *h = data; int major = h->context_type == RETRO_HW_CONTEXT_OPENGLES2 ? 2 : 3;
		printf("hw: context type %d, version %u.%u\n", h->context_type, h->version_major, h->version_minor);
		if (h->context_type != RETRO_HW_CONTEXT_OPENGLES2 && h->context_type != RETRO_HW_CONTEXT_OPENGLES3 &&
		    h->context_type != RETRO_HW_CONTEXT_OPENGLES_VERSION) return false;
		if (!hw_on && !gl_start(major)) return false;
		h->get_current_framebuffer = cur_fb; h->get_proc_address = gl_proc; hw = *h; hw_on = true; return true; }
	case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER: *(unsigned *)data = RETRO_HW_CONTEXT_OPENGLES3; return true;
	case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME: case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
	case RETRO_ENVIRONMENT_SET_GEOMETRY: case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: case RETRO_ENVIRONMENT_SET_MEMORY_MAPS: return true;
	case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS: return true;
	case RETRO_ENVIRONMENT_SET_AUDIO_BUFFER_STATUS_CALLBACK:
		buf_status = data ? ((const struct retro_audio_buffer_status_callback *)data)->callback : NULL; return true;
	case RETRO_ENVIRONMENT_SET_MESSAGE: printf("message: %s\n", ((const struct retro_message *)data)->msg); return true;
	}
	return false;
}

static void ppm(const uint8_t *rgb, unsigned w, unsigned h, bool flip)
{
	char p[512]; FILE *f;
	snprintf(p, sizeof p, "%s/%06d.ppm", shots, frame_no);
	if (!(f = fopen(p, "wb"))) return;
	fprintf(f, "P6\n%u %u\n255\n", w, h);
	for (unsigned y = 0; y < h; y++) fwrite(rgb + 3 * w * (flip ? h - 1 - y : y), 3, w, f);
	fclose(f);
}
static void video(const void *d, unsigned w, unsigned h, size_t pitch)
{
	static uint32_t last; uint32_t sum = 0;
	vw = w; vh = h;
	if (!d) return;
	drawn++;
	if (!shot_due && frame_no % 30) return;
	uint8_t *rgb = malloc(3 * w * h), *o = rgb;
	if (d == RETRO_HW_FRAME_BUFFER_VALID) {
		uint8_t *px = malloc(4 * w * h);
		glBindFramebuffer(GL_FRAMEBUFFER, fbo); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
		for (unsigned i = 0; i < w * h; i++) { *o++ = px[4 * i]; *o++ = px[4 * i + 1]; *o++ = px[4 * i + 2]; }
		free(px);
	} else for (unsigned y = 0; y < h; y++) {
		const uint8_t *r = (const uint8_t *)d + y * pitch;
		for (unsigned x = 0; x < w; x++) {
			if (fmt == RETRO_PIXEL_FORMAT_XRGB8888) { uint32_t c = ((const uint32_t *)r)[x]; *o++ = c >> 16; *o++ = c >> 8; *o++ = c; }
			else { uint16_t c = ((const uint16_t *)r)[x];
				if (fmt == RETRO_PIXEL_FORMAT_RGB565) { *o++ = c >> 11 << 3; *o++ = (c >> 5 & 63) << 2; *o++ = (c & 31) << 3; }
				else { *o++ = (c >> 10 & 31) << 3; *o++ = (c >> 5 & 31) << 3; *o++ = (c & 31) << 3; } }
		}
	}
	for (unsigned i = 0; i < 3 * w * h; i++) sum = sum * 31 + rgb[i];
	if (sum != last) uniq++;
	last = sum;
	if (shot_due && shots) { ppm(rgb, w, h, d == RETRO_HW_FRAME_BUFFER_VALID && hw.bottom_left_origin); shot_due = 0; }
	free(rgb);
}
static void sample(int16_t l, int16_t r) { (void)l; (void)r; samples++; }
static size_t batch(const int16_t *d, size_t n) { (void)d; samples += n; return n; }
static void poll(void) { }
static bool held(int id)
{
	static const char *N[16] = { "B", "Y", "Select", "Start", "Up", "Down", "Left", "Right", "A", "X", "L", "R", "L2", "R2", "L3", "R3" };
	if (!script) return false;
	if (!strcmp(script, "auto")) { /* a second each: Start, A, then right with B */
		int s = frame_no / 60 % 4, t = frame_no % 60 < 6;
		return (id == RETRO_DEVICE_ID_JOYPAD_START && s == 0 && t && frame_no < 2400) || (id == RETRO_DEVICE_ID_JOYPAD_A && s != 0 && t) ||
		       (id == RETRO_DEVICE_ID_JOYPAD_RIGHT && s == 3) || (id == RETRO_DEVICE_ID_JOYPAD_B && s >= 2);
	}
	if (!strncmp(script, "drive", 5)) { /* Start tapped to frame 900, B (or A) to frame N, then held and steering */
		int ok = script[5] == 'A' ? RETRO_DEVICE_ID_JOYPAD_A : RETRO_DEVICE_ID_JOYPAD_B;
		const char *c = strchr(script, ':'); int n = c ? atoi(c + 1) : 3000, t = frame_no % 45 < 5, s = frame_no / 40 % 4;
		if (frame_no < 900) return id == RETRO_DEVICE_ID_JOYPAD_START && t;
		if (frame_no < n) return (int)id == ok && t;
		return (int)id == ok || (id == RETRO_DEVICE_ID_JOYPAD_LEFT && s == 1) || (id == RETRO_DEVICE_ID_JOYPAD_RIGHT && s == 3);
	}
	for (const char *p = script; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) {
		char b[64] = ""; int at = 0, len = 6, each = 0, until = 0, f = frame_no;
		sscanf(p, "%d:%63[^:,]:%d:%d:%d", &at, b, &len, &each, &until);
		if (each > 0 && f >= at && f < until) f = at + (f - at) % each;
		if (f < at || f >= at + len) continue;
		for (char *sv, *t = strtok_r(b, "+", &sv); t; t = strtok_r(NULL, "+", &sv)) if (!strcmp(t, N[id])) return true;
	}
	return false;
}
static int16_t input(unsigned port, unsigned dev, unsigned idx, unsigned id)
{
	int16_t m = 0;
	if (port || idx || (dev & RETRO_DEVICE_MASK) != RETRO_DEVICE_JOYPAD) return 0;
	if (id != RETRO_DEVICE_ID_JOYPAD_MASK) return id < 16 && held(id);
	for (int i = 0; i < 16; i++) if (held(i)) m |= 1 << i;
	return m;
}
static int cmpd(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

int main(int argc, char **argv)
{
	int n = 3600, warm = 300, c, late = 0; bool pace = false, st = false;
	struct retro_system_info si = { 0 }; struct retro_system_av_info av = { 0 }; struct retro_game_info gi = { 0 };
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc < 3) return 2;
	const char *core = argv[1], *game = argv[2]; optind = 3;
	while ((c = getopt(argc, argv, "n:w:s:d:o:pi:S:e:tv")) != -1) switch (c) {
	case 'n': n = atoi(optarg); break; case 'w': warm = atoi(optarg); break; case 's': sysdir = optarg; break; case 'd': savedir = optarg; break;
	case 'o': { char *e = strchr(optarg, '='); if (e) { *e = 0; opt_set(optarg, e + 1, strlen(e + 1), true); } break; }
	case 'p': pace = true; break; case 'i': script = optarg; break; case 'S': shots = optarg; mkdir(optarg, 0755); break;
	case 'e': every = atoi(optarg); break; case 't': st = true; break; case 'v': verbose = 1; break; default: return 2; }
	mkdir(savedir, 0755);
	void *h = dlopen(core, RTLD_NOW | RTLD_LOCAL);
	if (!h) { printf("FAIL dlopen: %s\n", dlerror()); return 1; }
#define L(s) if (!(*(void **)&p_##s = dlsym(h, #s))) { printf("FAIL no " #s "\n"); return 1; }
	L(retro_init) L(retro_deinit) L(retro_run) L(retro_unload_game) L(retro_api_version) L(retro_load_game) L(retro_get_system_info)
	L(retro_get_system_av_info) L(retro_set_environment) L(retro_set_video_refresh) L(retro_set_audio_sample) L(retro_set_audio_sample_batch)
	L(retro_set_input_poll) L(retro_set_input_state) L(retro_set_controller_port_device) L(retro_serialize_size) L(retro_serialize) L(retro_unserialize)
	p_retro_get_system_info(&si); printf("core: %s %s api %u\n", si.library_name, si.library_version, p_retro_api_version());
	p_retro_set_environment(env); p_retro_init();
	p_retro_set_video_refresh(video); p_retro_set_audio_sample(sample); p_retro_set_audio_sample_batch(batch);
	p_retro_set_input_poll(poll); p_retro_set_input_state(input);
	gi.path = game;
	if (!si.need_fullpath) {
		FILE *f = fopen(game, "rb"); if (!f) { printf("FAIL cannot open %s\n", game); return 1; }
		fseek(f, 0, SEEK_END); gi.size = ftell(f); rewind(f);
		void *b = malloc(gi.size); if (fread(b, 1, gi.size, f) != gi.size) return 1; fclose(f); gi.data = b;
	}
	double t0 = now_ms();
	if (!p_retro_load_game(&gi)) { printf("FAIL retro_load_game\n"); return 1; }
	p_retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
	p_retro_get_system_av_info(&av);
	printf("loaded in %.0f ms: %ux%u (max %ux%u) aspect %.3f, %.3f fps, %.0f Hz\n", now_ms() - t0, av.geometry.base_width, av.geometry.base_height,
	       av.geometry.max_width, av.geometry.max_height, av.geometry.aspect_ratio, av.timing.fps, av.timing.sample_rate);
	if (hw_on && hw.context_reset) hw.context_reset();
	GLsync fence = NULL; double paced_from = 0;
	double *ms = malloc(sizeof *ms * (n + 1)), sum = 0, budget = 1000 / av.timing.fps, next = now_ms();
	for (frame_no = 0; frame_no < n + warm; frame_no++) {
		if (shots && every && frame_no % every == every - 1) shot_due = 1; /* stays due until a frame is drawn */
		if (buf_status) { /* what is left of a three-frame audio buffer */
			double debt = pace && frame_no > warm ? now_ms() - next : 0; int left = debt > 0 ? 100 - (int)(debt / budget * 33) : 100;
			buf_status(true, left < 0 ? 0 : left, left < 25);
		}
		if (frame_no == warm) drawn = 0;
		int was_due = shot_due; double a = now_ms(); p_retro_run();
		if (hw_on) { /* as a swap chain: the GPU may lag one frame, not more */
			GLsync f = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); glFlush();
			if (fence) { glClientWaitSync(fence, 0, 1000000000); glDeleteSync(fence); }
			fence = f;
		}
		if (frame_no == warm) paced_from = a;
		double d = now_ms() - a; bool probe = was_due || frame_no % 30 == 0; /* reading a frame back is ours, not the core's */
		if (frame_no >= warm) { ms[frame_no - warm] = probe && frame_no > warm ? ms[frame_no - warm - 1] : d; d = ms[frame_no - warm]; sum += d; if (d > budget) late++; }
		if (pace && frame_no < warm) next = now_ms(); else if (pace) { next += budget; double w = next - now_ms(); if (w > 0) usleep(w * 1000); else if (w < -3 * budget) next = now_ms(); } /* an audio buffer covers three frames */
	}
	shot_due = 0;
	double wall = now_ms() - paced_from;
	qsort(ms, n, sizeof *ms, cmpd);
	printf("frames %d: avg %.2f ms, median %.2f, p99 %.2f, worst %.2f; budget %.2f, over it %d (%.2f%%); speed %.0f%%\n", n, sum / n, ms[n / 2],
	       ms[n * 99 / 100], ms[n - 1], budget, late, 100.0 * late / n, 100 * budget / (sum / n));
	if (pace) printf("paced: %.2f of %.2f fps\n", n * 1000 / wall, av.timing.fps);
	printf("drawn: %d of %d frames\n", drawn, n);
	printf("picture %ux%u, %u of %d sampled frames changed; audio %.1f samples/frame\n", vw, vh, uniq, (n + warm) / 30, (double)samples / (n + warm));
	if (st) {
		size_t z = p_retro_serialize_size(); void *b = malloc(z + 1); bool s1 = z && p_retro_serialize(b, z), s2 = false;
		for (int i = 0; i < 60; i++, frame_no++) p_retro_run();
		if (s1) s2 = p_retro_unserialize(b, z);
		for (int i = 0; i < 60; i++, frame_no++) p_retro_run();
		printf("state: %zu bytes, save %s, load %s\n", z, s1 ? "ok" : "FAIL", s2 ? "ok" : "FAIL");
	}
	p_retro_unload_game(); if (hw_on && hw.context_destroy) hw.context_destroy();
	p_retro_deinit(); printf("DONE\n"); fflush(stdout);
	return 0;
}
