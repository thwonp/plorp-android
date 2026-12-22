/* SPDX-License-Identifier: MIT */
/* The gestures of more than one finger: a tap with three, and two pinched
 * together or spread apart. Android owns the swipes in from the screen's edges. The shelf
 * (plorpOS's touch.c, SDL's fingers) and a game (pd_bridge.c, the activity's)
 * go by this one. Positions in pixels, `side` the screen's short side. */
#ifndef PD_TOUCH_H
#define PD_TOUCH_H
#include <math.h>
#include <stdbool.h>
#include <string.h>

#define PD_TAP_MS     500      /* all three down and up again within this */
#define PD_TAP_SLOP   0.06f    /* of `side`: a finger that went farther was no tap */
#define PD_PINCH_IN   0.15f    /* of `side`: closer by this much ... */
#define PD_PINCH_LEFT 0.70f    /* ... and to this part of where they began */

typedef enum { PD_FINGER_DOWN, PD_FINGER_MOVE, PD_FINGER_UP, PD_FINGER_CANCEL } pd_finger;
typedef enum { PD_TOUCH_NONE, PD_TOUCH_TAP3, PD_TOUCH_PINCH, PD_TOUCH_SPREAD } pd_touch;
typedef struct {
	struct { bool down; long long id; float x0, y0, x, y; } f[5];
	int      n, most;
	unsigned t0;
	float    apart;                /* the two fingers, when the second came down */
	bool     strayed, done;
} pd_multi;

static inline float pd_multi_apart(const pd_multi *m)
{
	int a = -1;

	for (int i = 0; i < 5; i++) {
		if (!m->f[i].down) continue;
		if (a >= 0) return hypotf(m->f[a].x - m->f[i].x, m->f[a].y - m->f[i].y);
		a = i;
	}
	return 0;
}

static inline pd_touch pd_multi_step(pd_multi *m, pd_finger ev, long long id, float x, float y, float side, unsigned now)
{
	int i;

	if (ev == PD_FINGER_CANCEL) { memset(m, 0, sizeof *m); return PD_TOUCH_NONE; }
	for (i = 0; i < 5 && !(m->f[i].down && m->f[i].id == id); i++) { }
	if (ev == PD_FINGER_DOWN) {
		if (i == 5) for (i = 0; i < 5 && m->f[i].down; i++) { }
		if (i == 5) return PD_TOUCH_NONE;
		if (!m->n) { memset(m, 0, sizeof *m); m->t0 = now; }
		if (!m->f[i].down) m->n++;
		m->f[i].down = true;
		m->f[i].id = id;
		m->f[i].x0 = m->f[i].x = x;
		m->f[i].y0 = m->f[i].y = y;
		if (m->n > m->most) m->most = m->n;
		if (m->n == 2) m->apart = pd_multi_apart(m);
		return PD_TOUCH_NONE;
	}
	if (i == 5) return PD_TOUCH_NONE;      /* came down before we looked */
	m->f[i].x = x;
	m->f[i].y = y;
	if (hypotf(x - m->f[i].x0, y - m->f[i].y0) > PD_TAP_SLOP * side) m->strayed = true;
	if (ev == PD_FINGER_MOVE) {
		if (!m->done && m->n == 2 && m->most == 2) {
			float d = pd_multi_apart(m);

			if (m->apart - d >= PD_PINCH_IN * side && d <= PD_PINCH_LEFT * m->apart) { m->done = true; return PD_TOUCH_PINCH; }
			if (d - m->apart >= PD_PINCH_IN * side && m->apart <= PD_PINCH_LEFT * d) { m->done = true; return PD_TOUCH_SPREAD; }
		}
		return PD_TOUCH_NONE;
	}
	m->f[i].down = false;
	if (--m->n > 0 || m->done || m->most != 3 || m->strayed || now - m->t0 > PD_TAP_MS) return PD_TOUCH_NONE;
	m->done = true;
	return PD_TOUCH_TAP3;
}
#endif
