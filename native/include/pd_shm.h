/* SPDX-License-Identifier: MIT */
/* The input page: PD_FILES/run/input.shm, one struct pd_input, mapped
 * MAP_SHARED by the main process (the only writer) and by :game (diatom's
 * port, the only reader). run/video.shm is another such page, for :video.
 * docs/architecture.md, "Input".
 *
 * Writer: map with pd_input_open(path, true), store the changed fields, then
 * bump seq (pd_input_commit). `buttons` are DIATOM_BTN_* bits
 * (external/diatom/include/diatom_port.h), the real keys only:
 *   - a d-pad that arrives as HAT axes is UP/DOWN/LEFT/RIGHT;
 *   - do NOT set the stick-direction bits (SUP.., RSUP..): the port derives
 *     them from the axes;
 *   - volume keys are Android's, never here.
 * Sticks: -32768..32767, up and left negative. While focus is 0 the port reads
 * no buttons, centred sticks and no finger, whatever the page says. */
#ifndef PD_SHM_H
#define PD_SHM_H

#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __cplusplus
#include <atomic>
#define PD_ATOMIC(t) std::atomic<t>
extern "C++" {
#else
#include <stdatomic.h>
#define PD_ATOMIC(t) _Atomic t
#endif

#define PD_INPUT_MAGIC   0x4e494450u   /* "PDIN" */
#define PD_INPUT_VERSION 1u

struct pd_input {
	uint32_t magic, version;
	PD_ATOMIC(uint32_t) seq;       /* bumped after each write */
	PD_ATOMIC(uint32_t) buttons;   /* DIATOM_BTN_* bits */
	PD_ATOMIC(int16_t) lx, ly, rx, ry;
	PD_ATOMIC(uint32_t) pointer;   /* bit31 down, bits 16-30 x, 0-14 y; 15 bit, of the game surface.
	                                * 0, for the player: up, and what it began is off */
	PD_ATOMIC(uint32_t) focus;     /* 1 when the game owns input */
	PD_ATOMIC(uint32_t) pressed;   /* every bit that went down since the port last looked: the
	                                * writer ORs them in, the port takes them and clears them, so a
	                                * tap shorter than a frame is not lost */
};

#define PD_POINTER(down, x15, y15) \
	(((down) ? 0x80000000u : 0u) | ((uint32_t)((x15) & 0x7fff) << 16) | (uint32_t)((y15) & 0x7fff))

/* NULL on failure. Either side may come first: the file is made and sized by
 * whoever opens it, and a page without the magic reads as "nothing pressed". */
static inline struct pd_input *pd_input_open(const char *path, bool writer)
{
	int fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
	struct stat st;
	struct pd_input *p;

	if (fd < 0) return NULL;
	if (fstat(fd, &st) != 0 ||
	    (st.st_size < 4096 && ftruncate(fd, 4096) != 0)) { close(fd); return NULL; }
	p = (struct pd_input *)mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if ((void *)p == MAP_FAILED) return NULL;
	if (writer) {
		p->buttons = 0;
		p->lx = 0; p->ly = 0; p->rx = 0; p->ry = 0;
		p->pointer = 0;
		p->focus = 0;
		p->pressed = 0;
		p->version = PD_INPUT_VERSION;
		p->magic = PD_INPUT_MAGIC;
	}
	return p;
}

static inline void pd_input_commit(struct pd_input *p) { p->seq++; }

/* The writer's way to change the buttons. */
static inline void pd_input_buttons(struct pd_input *p, uint32_t b)
{
	p->pressed |= b & ~(uint32_t)p->buttons;
	p->buttons = b;
	pd_input_commit(p);
}

#ifdef __cplusplus
}
#endif
#endif
