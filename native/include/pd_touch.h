/* SPDX-License-Identifier: MIT */
/* The gestures over a game, from the activity's fingers: plorpOS's own
 * (fingers.h, the shelf's too) and a tap with three. Android owns the swipes
 * in from the screen's edges. Positions in pixels, `side` the screen's short
 * side. */
#ifndef PD_TOUCH_H
#define PD_TOUCH_H
#include "fingers.h"

typedef enum { PD_FINGER_DOWN, PD_FINGER_MOVE, PD_FINGER_UP, PD_FINGER_CANCEL } pd_finger;
typedef enum { PD_TOUCH_NONE, PD_TOUCH_TAP3, PD_TOUCH_PINCH, PD_TOUCH_SPREAD } pd_touch;
typedef struct { fingers m; unsigned t0; } pd_multi;

static inline pd_touch pd_multi_step(pd_multi *p, pd_finger ev, long long id, float x, float y, float side, unsigned now)
{
	int was = p->m.n;
	fingers_did d;

	if (ev == PD_FINGER_CANCEL) { memset(p, 0, sizeof *p); return PD_TOUCH_NONE; }
	if (ev == PD_FINGER_DOWN && !was) p->t0 = now;
	d = fingers_step(&p->m, ev == PD_FINGER_DOWN ? FINGER_DOWN : ev == PD_FINGER_UP ? FINGER_UP : FINGER_MOVE, id, x, y, side);
	if (d != FINGERS_NONE) return d == FINGERS_IN ? PD_TOUCH_PINCH : PD_TOUCH_SPREAD;
	if (ev != PD_FINGER_UP || was != 1 || p->m.n || p->m.done || p->m.most != 3 || p->m.strayed || now - p->t0 > FINGERS_TAP_MS)
		return PD_TOUCH_NONE;
	p->m.done = true;
	return PD_TOUCH_TAP3;
}
#endif
