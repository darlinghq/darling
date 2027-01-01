// SPDX-License-Identifier: GPL-3.0-only
// dh_menu_state: who owns the one menu of this provider, which menu a choice belongs to, and what Quit does. Pure: no AppKit, no locks, the
// caller serialises and gives the time.
#ifndef DH_MENU_STATE_H
#define DH_MENU_STATE_H
#include <stdint.h>
#include "darlinghost.h"

#define DHM_QUIT_WAIT_NS 5000000000ull // for a guest that does not answer the request to quit at all
typedef struct {
	const void *owner;        // the connection queue that set a menu first; it keeps the menu until it ends
	uint32_t newest, shown;   // serials: of the newest accepted menu, and of the one the Mac shows
	int asked, asking;        // the guest was told to quit; it answered that it asks the user
	uint64_t deadline;
} dhm_state;
typedef enum { DHM_NOTHING, DHM_TELL_GUEST, DHM_ASK_USER } dhm_action; // nothing here ends a program by itself: only the user's word does

// An accepted menu of who. 0: another connection owns the menu. Otherwise its serial, never 0 and not the one before.
static inline uint32_t dhm_accept(dhm_state *s, const void *who) {
	if (s->owner && s->owner != who) return 0;
	s->owner = who;
	if (++s->newest == 0) s->newest = 1;
	return s->newest;
}
static inline int dhm_gone(dhm_state *s, const void *who) { // 1: the menu goes with it
	if (!who || s->owner != who) return 0;
	s->owner = 0; s->shown = 0; s->asked = s->asking = 0;
	return 1;
}
// Whether a choice from the shown menu may go to the guest: not while a newer menu waits to be shown.
static inline int dhm_choice_ok(const dhm_state *s) { return s->owner && s->shown == s->newest; }

static inline dhm_action dhm_quit(dhm_state *s, uint64_t now) { // Quit was chosen
	if (!s->owner) return DHM_ASK_USER; // the program cannot be told
	if (s->asked) return DHM_ASK_USER;
	s->asked = 1; s->asking = 0; s->deadline = now + DHM_QUIT_WAIT_NS;
	return DHM_TELL_GUEST;
}
// The guest's answer: it asks the user and may take its time, or the user said no and the next Quit starts again. 0: nobody asked it.
static inline int dhm_answer(dhm_state *s, const void *who, int still_asking) {
	if (s->owner != who || !s->asked) return 0;
	s->asking = still_asking; s->asked = still_asking;
	return 1;
}
static inline dhm_action dhm_tick(const dhm_state *s, uint64_t now) { return s->owner && s->asked && !s->asking && now >= s->deadline ? DHM_ASK_USER : DHM_NOTHING; }
#endif
