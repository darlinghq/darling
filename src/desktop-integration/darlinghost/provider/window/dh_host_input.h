// SPDX-License-Identifier: GPL-3.0-only
// dh_host_input: NSEvent to dh_event, for the window provider. Pure: no window, screen or permission is needed, nothing is posted, and the
// caller supplies the view geometry and the time. The per-window state (held keys and buttons, the scroll remainder) is a dhi_state.
// Positions come out unclamped (saturated) in told pixels with INSIDE decided first; dhq_push clamps them to the told size.
#ifndef DH_HOST_INPUT_H
#define DH_HOST_INPUT_H
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include "dh_evq.h"

#define DHI_OUT_MAX 256u  // room for any call: a key and its text, or the releases of 128 keys, 32 buttons and the modifiers
#define DHI_TEXT_MAX 200u // scalars of one key-down or one dhi_text_insert; more are cut
#define DHI_SCALE_MIN 50u
#define DHI_SCALE_MAX 400u

typedef struct dhi_state {
	uint32_t keys[4];     // kVK codes 0..127 the guest believes down (modifier keys included, Caps Lock while it is on)
	uint32_t buttons;     // buttons 0..31 the guest believes down
	int32_t last_x, last_y; // where the last pointer event was, and its INSIDE flag, for the release of a button
	uint32_t last_fl;
	double acc_x, acc_y;  // scroll lines not yet sent
} dhi_state;

static inline uint64_t dhi_now_ns(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static inline int dhi_key_held(const dhi_state *s, uint32_t c) { return c < 128 && (s->keys[c >> 5] >> (c & 31)) & 1; }
static inline void dhi_key_set(dhi_state *s, uint32_t c, int on) {
	if (c >= 128) return;
	if (on) s->keys[c >> 5] |= 1u << (c & 31); else s->keys[c >> 5] &= ~(1u << (c & 31));
}

static inline uint32_t dhi_mods(NSEventModifierFlags f) {
	return (f & NSEventModifierFlagShift ? DH_MOD_SHIFT : 0) | (f & NSEventModifierFlagControl ? DH_MOD_CTRL : 0) |
	       (f & NSEventModifierFlagOption ? DH_MOD_ALT : 0) | (f & NSEventModifierFlagCommand ? DH_MOD_CMD : 0) |
	       (f & NSEventModifierFlagCapsLock ? DH_MOD_CAPS : 0);
}

// One row per modifier key. dev: its device-dependent bit; devs: the bits of both keys of the class (0 for none).
typedef struct dhi_modkey { uint16_t code; NSEventModifierFlags cls; uint32_t dev, devs, mod; } dhi_modkey;
static const dhi_modkey dhi_modkeys[] = {
	{ 56, NSEventModifierFlagShift, 0x2, 0x6, DH_MOD_SHIFT }, { 60, NSEventModifierFlagShift, 0x4, 0x6, DH_MOD_SHIFT },
	{ 59, NSEventModifierFlagControl, 0x1, 0x2001, DH_MOD_CTRL }, { 62, NSEventModifierFlagControl, 0x2000, 0x2001, DH_MOD_CTRL },
	{ 58, NSEventModifierFlagOption, 0x20, 0x60, DH_MOD_ALT }, { 61, NSEventModifierFlagOption, 0x40, 0x60, DH_MOD_ALT },
	{ 55, NSEventModifierFlagCommand, 0x8, 0x18, DH_MOD_CMD }, { 54, NSEventModifierFlagCommand, 0x10, 0x18, DH_MOD_CMD },
	{ 57, NSEventModifierFlagCapsLock, 0, 0, DH_MOD_CAPS }, { 63, NSEventModifierFlagFunction, 0, 0, 0 },
};
enum { DHI_N_MODKEYS = sizeof dhi_modkeys / sizeof *dhi_modkeys, DHI_CAPS = 57 };
static inline const dhi_modkey *dhi_modkey_of(uint32_t code) {
	for (unsigned i = 0; i < DHI_N_MODKEYS; i++) if (dhi_modkeys[i].code == code) return &dhi_modkeys[i];
	return 0;
}
// The levels the guest sees, from the keys it believes down.
static inline uint32_t dhi_level(const dhi_state *s) {
	uint32_t m = 0;
	for (unsigned i = 0; i < DHI_N_MODKEYS; i++) if (dhi_key_held(s, dhi_modkeys[i].code)) m |= dhi_modkeys[i].mod;
	return m;
}

static inline dh_event *dhi_put(dh_event *o, uint32_t type, uint32_t flags, int32_t x, int32_t y, uint32_t code, uint32_t mods, uint64_t ns) {
	o->type = type; o->flags = flags; o->x = x; o->y = y; o->code = code; o->mods = mods; o->time_lo = (uint32_t)ns; o->time_hi = (uint32_t)(ns >> 32);
	return o + 1;
}

static inline int32_t dhi_sat(double v) { return v < -1e9 ? -1000000000 : v > 1e9 ? 1000000000 : (int32_t)floor(v); }
// pt: view points, origin bottom-left; as AppKit counts, the top pixel row is y = height and the bottom edge y = 0 is outside. Result in told pixels, origin top-left, not clamped. 0: unusable geometry.
static inline int dhi_point(NSPoint pt, CGSize view, uint32_t scale_pct, int32_t *x, int32_t *y, uint32_t *flags) {
	if (!(view.width > 0) || !(view.height > 0) || !scale_pct || !isfinite(pt.x) || !isfinite(pt.y) || !isfinite(view.width) || !isfinite(view.height)) return 0;
	*flags = pt.x >= 0 && pt.x < view.width && pt.y > 0 && pt.y <= view.height ? DH_EVF_INSIDE : 0;
	*x = dhi_sat(pt.x * scale_pct / 100.0);
	*y = dhi_sat((view.height - pt.y) * scale_pct / 100.0);
	return 1;
}

// Scroll amounts in whole lines. NSEvent deltaX and deltaY are lines for a wheel and lines derived from pixels for a trackpad, so
// both are used as they are. The fraction stays in the state per axis, so slow scrolling is sent once it adds up to a line; it is
// dropped when the direction reverses, when a gesture begins and when the window loses the key.
static inline int32_t dhi_lines(double *acc, double d) {
	if (!isfinite(d)) return 0;
	if (d * *acc < 0) *acc = 0;
	double t = *acc + d, w = trunc(t);
	if (w > 32767.0) { w = 32767.0; *acc = 0; } else if (w < -32768.0) { w = -32768.0; *acc = 0; } else *acc = t - w;
	return (int32_t)w;
}

// The scalars of a string (lone surrogates skipped), at most max; returns how many there were in all.
static inline unsigned dhi_scalars(NSString *s, uint32_t *v, unsigned max) {
	unsigned n = 0;
	for (NSUInteger i = 0; i < s.length;) {
		uint32_t c = [s characterAtIndex:i++];
		if (c >= 0xD800 && c < 0xDC00) {
			uint32_t lo = i < s.length ? [s characterAtIndex:i] : 0;
			if (lo < 0xDC00 || lo > 0xDFFF) continue;
			i++;
			c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
		} else if (c >= 0xDC00 && c <= 0xDFFF) continue;
		if (n < max) v[n] = c;
		n++;
	}
	return n;
}
// Keys that give no character, whatever the string says: arrows, Help, Home, End, Page Up and Down, Forward Delete, keypad Clear, F1 to F20.
static inline int dhi_no_char(uint32_t code) {
	static const uint8_t k[] = { 114, 115, 116, 117, 119, 121, 123, 124, 125, 126, 122, 120, 99, 118, 96, 97, 98, 100, 101, 109, 103, 111, 105, 107, 113, 106, 64, 79, 80, 90, 71 };
	for (unsigned i = 0; i < sizeof k; i++) if (k[i] == code) return 1;
	return 0;
}
// x of a key: the one scalar a string holds, else 0 (none, several, U+0000 of Control with Space or @, or AppKit function-key values U+F700 to U+F7FF).
static inline uint32_t dhi_char(NSString *s, uint32_t code) {
	uint32_t v[2];
	if (dhi_no_char(code) || dhi_scalars(s, v, 2) != 1 || v[0] == 0 || (v[0] >= 0xF700 && v[0] <= 0xF7FF)) return 0;
	return v[0];
}

// What the window code does with a key-down that went through the text input system (DHI_KEY_*), decided by dhi_key_mode from what the
// view observed and from the kind of the current keyboard input source, never from the return value of [NSTextInputContext handleEvent:]
// (it is YES for plain typing, Return and arrows too, measured).
//   PLAIN          send KEY_DOWN as usual, x the character. The inserted text, if any, is the key's own character, already in x.
//   USED           an input method took the key (keys of a composition, a candidate pick, Return that commits, Escape that cancels) and
//                  did not hand it back as a command: send neither DOWN nor UP; the text it inserted goes out alone as TEXT.
//   TEXT_FOLLOWS   the key completed a dead key or inserted text other than its own character: KEY_DOWN with x 0 and y, then the text as
//                  TEXT (dhi_text_insert), never also in x.
//   DEAD           a dead key itself (marked text appears on a keyboard layout): KEY_DOWN with x 0 and y, no text. Its UP goes out too.
//   TEXT_THEN_KEY  the text system inserted text and handed the key back as a command (doCommandBySelector:, for Return, Tab, Escape,
//                  Delete, arrows ...: a dead key's accent, or the syllable a Korean method commits): the text goes out as TEXT first, then
//                  the key itself as a KEY_DOWN whose x is the key's own scalar (the last one of characters, which also holds the text).
// A command always decides first: a key that was handed back is never USED, so it is not lost.
// layout: the current keyboard input source is a keyboard layout (dhi_input_source_is_layout); then only dead keys can compose. On an
// input method, or when the type cannot be read (layout 0), any marked text means an input method.
// W5's view does, for every key-down in the key window (not for keys with Command: offer those to the menu, not to the text system;
// after a dead key Command A would give x 0 and a text):
//   1. layout = dhi_input_source_is_layout() (main thread); marked_before = [view hasMarkedText]; dhi_im im = {0}; the view's
//      insertText:replacementRange: calls dhi_im_insert(&im, str, event) and keeps a COPY of str (AppKit may pass its own marked string, which the view then clears), doCommandBySelector: calls dhi_im_command(&im);
//   2. [[view inputContext] handleEvent:event], ignoring its result;
//   3. mode = dhi_key_mode(marked_before, [view hasMarkedText], &im, layout); for TEXT_THEN_KEY the kept text goes out as TEXT before the
//      KEY_DOWN; dhi_event(..., mode, ...) gives the KEY_DOWN (nothing for USED); for TEXT_FOLLOWS and USED the kept text goes out as
//      TEXT (dhi_text_insert), after the KEY_DOWN; for PLAIN and DEAD no text goes out. Each dhi_text_insert needs its own output buffer
//      of DHI_TEXT_MAX events (two inserts of 200 scalars do not fit in one DHI_OUT_MAX).
//   4. insertText: outside a key-down (emoji panel, dictation, a click on a candidate): send dhi_text_insert(str, 0, 0, ns, ...) at once.
//   5. Focus and input source. Focus lost: [inputContext deactivate] first, so that the method can commit; what arrives through
//      insertText: or unmarkText in that moment goes out as TEXT (rule 4) BEFORE FOCUS 0 (dhi_focus_lost); then, if the view still has
//      marked text, [inputContext discardMarkedText] and clear it, or the next key starts with "marked before" (discardMarkedText first
//      would lose the syllable a user has just typed). FOCUS 1: [inputContext activate] again; after deactivate the context makes NO
//      callback at all, so a missing activate leaves an input method dead [measured]. Change of the input source while the window stays
//      key: the notice comes after the change, so at the notice do the same at once: deactivate, take the text, discard what is left,
//      activate. Text that arrives after FOCUS 0 (a method that answers late) is sent as TEXT to the same window, never dropped; a focus
//      that goes and comes back at once loses and doubles nothing, the text comes after FOCUS 1. Deactivate with a dead key pending: the
//      system cancels it with an empty setMarkedText (not unmarkText), no insertText [measured]; with an input method: it commits through
//      insertText: or unmarkText [reasoning, W5 must measure it]. unmarkText with marked text present leaves that text as if inserted
//      (Apple, as NSTextView does): it goes out as TEXT once, and an empty setMarkedText: is the cancel. replacementRange is ignored:
//      text already sent stays sent.
//   6. A window closes or hides (reason: Cocotron, draft 3104, gives keys and text for a hidden or gone window to the KEY window, so late
//      text would land in the wrong one, worse than a lost syllable; measured: after a close with a composition pending the closed
//      window's view gets its callback only when the next window becomes active).
//      - The user closes it: step 5 first (deactivate, send that TEXT, discard what is left), then CLOSE_REQUEST. The program may refuse
//        the close, so the window still gets text after CLOSE_REQUEST; if it stays key, activate again. Text stops only when the program
//        destroys the window; what arrives after that is dropped.
//      - The program hides or destroys the window (the provider learns it afterwards): deactivate and DROP late text.
//      - The user minimises it, or the whole app is hidden on the host: focus is lost, step 5 as it is; the guest still takes the window
//        as visible, so the text lands right.
//      - A change of the input source while the window is not key needs nothing: its context is not active.
//      unmarkText followed by insertText of the SAME text doubles it, as NSTextView does (with a replacementRange over the old text
//      NSTextView keeps one and we send two: ranges are ignored).
// KNOWN LIMITS for W5's first real method: a method that answers after handleEvent returned is not seen by step 2: with nothing
// composing the key goes out as PLAIN and its text follows, so the guest has both; while composing the key is USED and a
// doCommandBySelector: that comes later has no rule, the key is lost. Simulated only.
// The press-and-hold accent menu is not covered by the two source types: W5 must settle it (probably switched off for our view).
// KNOWN LIMIT: W5 must measure one real input method (Pinyin or Japanese) in a real window: the input-method rows are reasoning. The
// keyboard-layout rows are measured (input_test.m, one child process per sequence): events made with CGEventCreateKeyboardEvent, turned
// into NSEvents and given to [NSTextInputContext handleEvent:] in this process do make marked text, with nothing posted and no window
// shown. Those rows need a layout where Option E is a dead key (US, ABC, US International) and are skipped, visibly, otherwise.
// Table (mb: marked before, ma: marked after, ins: scalars inserted, own: inserted text is the key's own characters, cmd: a command seen),
// [measured] = run on US International PC, macOS 26.1; [reasoning] = not seen:
//   any:     (cmd, ins>0, not the key's own alone) TEXT_THEN_KEY [measured: dead key then Return, Tab, Escape, Delete, arrows, keypad
//            Enter; reasoning: a Korean method]; (cmd, otherwise) PLAIN [measured].
//   layout:  (0,0,1,own,0) plain typing PLAIN [measured]; (0,0,0,0,0) PLAIN [measured for events made with keyEventWithType:; a real
//            Option E is DEAD]; (0,1,0,0,0) dead key DEAD [measured]; (1,0,ins>0,0,0) e, Space, X after a dead key TEXT_FOLLOWS
//            [measured]; (1,1,ins>0,0,0) another dead key after a dead key TEXT_FOLLOWS [measured]; (1,0,0,0,0) a key after a dead key
//            that inserts nothing PLAIN [reasoning: Escape and Backspace do insert the accent, see cmd]; (1,1,0,0,0) DEAD [reasoning];
//            (0,0,ins>0,not own,0) TEXT_FOLLOWS [reasoning].
//   other:   (mb or ma, cmd 0) USED [reasoning]; (0,0,1,own,0) PLAIN; (0,0,ins>0,not own,0) USED, full-width punctuation [reasoning].
enum { DHI_KEY_PLAIN = 0, DHI_KEY_USED = 1, DHI_KEY_TEXT_FOLLOWS = 2, DHI_KEY_DEAD = 3, DHI_KEY_TEXT_THEN_KEY = 4 };
static inline int dhi_key_mode_of(int mb, int ma, unsigned ins, int own, int cmd, int layout) {
	// A command means the text system handed the key back: it is not used. Its text, if any, first, then the key itself.
	if (cmd) return ins > 0 && !(own && !mb && ins == 1) ? DHI_KEY_TEXT_THEN_KEY : DHI_KEY_PLAIN;
	if (!mb && !ma) {                                                     // no composition
		if (ins == 0) return DHI_KEY_PLAIN;
		if (ins == 1 && own) return DHI_KEY_PLAIN;                        // plain typing
		return layout ? DHI_KEY_TEXT_FOLLOWS : DHI_KEY_USED;              // other text: a dead key's result, or an input method's
	}
	if (!layout) return DHI_KEY_USED;                                     // an input method works on it, its text goes out alone
	if (!mb) return ins > 0 ? DHI_KEY_TEXT_FOLLOWS : DHI_KEY_DEAD;        // a dead key starts (with text: one was already pending)
	if (ma) return ins > 0 ? DHI_KEY_TEXT_FOLLOWS : DHI_KEY_DEAD;         // a dead key after a dead key
	if (!ins) return DHI_KEY_PLAIN;                                       // a pending dead key ended with nothing inserted
	return DHI_KEY_TEXT_FOLLOWS;                                          // the completing key
}
// The current keyboard input source is a keyboard layout (not an input method or input mode). Main thread only. 0 if it cannot be read.
static inline int dhi_type_is_layout(CFStringRef t) { return t && CFEqual(t, kTISTypeKeyboardLayout); }
static inline int dhi_input_source_is_layout(void) {
	TISInputSourceRef src = TISCopyCurrentKeyboardInputSource();
	CFStringRef t = src ? (CFStringRef)TISGetInputSourceProperty(src, kTISPropertyInputSourceType) : NULL;
	int r = dhi_type_is_layout(t);
	if (src) CFRelease(src);
	return r;
}
// What the view saw during handleEvent:.
typedef struct dhi_im { unsigned inserted; int own, cmd; } dhi_im;
static inline void dhi_im_insert(dhi_im *im, NSString *str, NSEvent *key) {
	uint32_t v[DHI_TEXT_MAX];
	unsigned n = dhi_scalars(str, v, DHI_TEXT_MAX);
	im->own = im->inserted == 0 && key && [str isEqualToString:key.characters];
	im->inserted += n;
}
static inline void dhi_im_command(dhi_im *im) { im->cmd = 1; }
static inline int dhi_key_mode(int marked_before, int marked_after, const dhi_im *im, int layout) {
	return dhi_key_mode_of(marked_before, marked_after, im->inserted, im->own, im->cmd, layout);
}

// The last Unicode scalar of a string (0 for an empty one), whatever its length.
static inline uint32_t dhi_last_scalar(NSString *s) {
	NSUInteger n = s.length; if (n == 0) return 0;
	uint32_t c = [s characterAtIndex:n - 1];
	if (c >= 0xDC00 && c <= 0xDFFF && n >= 2) { uint32_t h = [s characterAtIndex:n - 2]; if (h >= 0xD800 && h <= 0xDBFF) return 0x10000 + ((h - 0xD800) << 10) + (c - 0xDC00); }
	return c >= 0xD800 && c <= 0xDFFF ? 0 : c;
}

// A key-down: KEY_DOWN with x the character produced and y the one without modifiers but Shift (0 for none). Several characters are TEXT
// events after a KEY_DOWN whose x is 0; never both, and none with Control or Command held. held: the guest already has this key down; if
// not, a REPEAT flag is cleared (the key came back over a focus change), so the guest sees a first press. xmode: DHI_X_CHAR as above;
// DHI_X_ZERO: x is 0 and no TEXT is made here, the caller sends it (dhi_text_insert); DHI_X_LAST: x is the last scalar of the characters
// (they start with a dead key's text, already sent) and no TEXT is made here.
enum { DHI_X_CHAR = 0, DHI_X_ZERO = 1, DHI_X_LAST = 2 };
static inline int dhi_keydown(NSEvent *e, uint64_t ns, int held, int xmode, dh_event *out) {
	uint32_t code = e.keyCode, v[DHI_TEXT_MAX], mods = dhi_mods(e.modifierFlags), fl = e.isARepeat && held ? DH_EVF_REPEAT : 0;
	NSString *chars = e.characters;
	uint32_t x = code == 76 ? 3 : dhi_char(chars, code), y = code == 76 ? 3 : dhi_char(e.charactersIgnoringModifiers, code);
	unsigned total = dhi_no_char(code) || xmode ? 0 : dhi_scalars(chars, v, DHI_TEXT_MAX), n = 0;
	if (xmode == DHI_X_LAST && code != 76) { // after a dead key's text: characters holds that text first, the key's own scalar is the last
		uint32_t l = dhi_no_char(code) ? 0 : dhi_last_scalar(chars);
		x = l != 0 && !(l >= 0xF700 && l <= 0xF7FF) ? l : 0;
		if (x == 9 && y == 25) x = 25; // Shift Tab: the characters hold a TAB after the text, as the contract says 25 for x and y
	}
	if (code != 76 && total > 1 && !(e.modifierFlags & (NSEventModifierFlagControl | NSEventModifierFlagCommand))) {
		dh_event *o = out + 1;
		for (unsigned i = 0; i < total && i < DHI_TEXT_MAX; i++) {
			if (v[i] < 0x20 || v[i] == 0x7F || (v[i] >= 0xF700 && v[i] <= 0xF7FF)) continue;
			o = dhi_put(o, DH_EV_TEXT, fl, 0, 0, v[i], mods, ns); n++;
		}
	}
	dhi_put(out, DH_EV_KEY_DOWN, fl, xmode == DHI_X_ZERO ? 0 : (int32_t)x, (int32_t)y, code, mods, ns);
	return 1 + (int)n;
}

// TEXT for text that is not one key and one character: what an input method inserts, from insertText:replacementRange: (see above).
// repeat: the key being handled repeats; mods: its flags, or 0. TAB, LF and CR are text (pasted or dictated text holds them, sent as they are);
// NUL, the other control characters, DEL and U+F700 to U+F7FF are not text. Cut at
// DHI_TEXT_MAX scalars; *truncated (may be NULL) says so. Returns the number of events written.
static inline int dhi_text_insert(NSString *str, int repeat, NSEventModifierFlags mods, uint64_t ns, int *truncated, dh_event *out) {
	uint32_t v[DHI_TEXT_MAX]; unsigned total = dhi_scalars(str, v, DHI_TEXT_MAX), n = 0;
	if (truncated) *truncated = total > DHI_TEXT_MAX;
	for (unsigned i = 0; i < total && i < DHI_TEXT_MAX; i++) {
		if ((v[i] < 0x20 && v[i] != 9 && v[i] != 10 && v[i] != 13) || v[i] == 0x7F || (v[i] >= 0xF700 && v[i] <= 0xF7FF)) continue;
		dhi_put(&out[n++], DH_EV_TEXT, repeat ? DH_EVF_REPEAT : 0, 0, 0, v[i], dhi_mods(mods), ns);
	}
	return (int)n;
}

static inline int dhi_flags_changed(dhi_state *st, NSEvent *e, uint64_t ns, dh_event *out) {
	const dhi_modkey *k = dhi_modkey_of(e.keyCode);
	if (!k) return 0;
	NSEventModifierFlags f = e.modifierFlags;
	int down;
	if (!(f & k->cls)) down = 0;
	else if (k->code == DHI_CAPS) down = 1;
	else if (f & k->devs) down = (f & k->dev) != 0;
	else down = !dhi_key_held(st, k->code);
	if (down == dhi_key_held(st, k->code)) return 0;
	dhi_key_set(st, k->code, down);
	dhi_put(out, down ? DH_EV_KEY_DOWN : DH_EV_KEY_UP, 0, 0, 0, k->code, dhi_mods(f), ns);
	return 1;
}

// Converts one NSEvent; writes at most DHI_TEXT_MAX + 1 events, returns how many (0 for an event that is not input). pt is in view points.
// mode: DHI_KEY_* for a key-down, from dhi_key_mode (see above); USED sends nothing. Down and up stay a pair: a KEY_UP goes out
// only for a key whose KEY_DOWN was sent, whatever happens in between, and a MOUSE_UP or MOUSE_DRAG only for a button that is held.
// Modifier keys are always reported. Key codes from 128 and buttons from 32 are not input.
static inline int dhi_event(dhi_state *st, NSEvent *e, NSPoint pt, CGSize view, uint32_t scale_pct, uint64_t ns, int mode, dh_event *out) {
	uint32_t type = 0, code = 0, mods = dhi_mods(e.modifierFlags), fl = 0;
	int32_t x = 0, y = 0;
	switch (e.type) {
	case NSEventTypeMouseMoved: type = DH_EV_MOUSE_MOVE; break;
	case NSEventTypeLeftMouseDown: type = DH_EV_MOUSE_DOWN; break;
	case NSEventTypeRightMouseDown: type = DH_EV_MOUSE_DOWN; code = 1; break;
	case NSEventTypeOtherMouseDown: type = DH_EV_MOUSE_DOWN; code = (uint32_t)e.buttonNumber; break;
	case NSEventTypeLeftMouseUp: type = DH_EV_MOUSE_UP; break;
	case NSEventTypeRightMouseUp: type = DH_EV_MOUSE_UP; code = 1; break;
	case NSEventTypeOtherMouseUp: type = DH_EV_MOUSE_UP; code = (uint32_t)e.buttonNumber; break;
	case NSEventTypeLeftMouseDragged: type = DH_EV_MOUSE_DRAG; break;
	case NSEventTypeRightMouseDragged: type = DH_EV_MOUSE_DRAG; code = 1; break;
	case NSEventTypeOtherMouseDragged: type = DH_EV_MOUSE_DRAG; code = (uint32_t)e.buttonNumber; break;
	case NSEventTypeScrollWheel: type = DH_EV_SCROLL; break;
	case NSEventTypeKeyDown:
	case NSEventTypeKeyUp: {
		uint32_t kc = e.keyCode; int held = dhi_key_held(st, kc);
		if (kc >= 128) return 0;
		if (e.type == NSEventTypeKeyDown) {
			if (mode == DHI_KEY_USED) return 0;
			dhi_key_set(st, kc, 1);
			return dhi_keydown(e, ns, held, mode == DHI_KEY_TEXT_FOLLOWS || mode == DHI_KEY_DEAD ? DHI_X_ZERO : mode == DHI_KEY_TEXT_THEN_KEY ? DHI_X_LAST : DHI_X_CHAR, out);
		}
		if (!held) return 0;
		dhi_key_set(st, kc, 0);
		dhi_put(out, DH_EV_KEY_UP, 0, 0, 0, kc, mods, ns);
		return 1;
	}
	case NSEventTypeFlagsChanged: return dhi_flags_changed(st, e, ns, out);
	default: return 0;
	}
	int button = type == DH_EV_MOUSE_DOWN || type == DH_EV_MOUSE_UP || type == DH_EV_MOUSE_DRAG;
	if (button && (code >= 32 || (type != DH_EV_MOUSE_DOWN && !(st->buttons >> code & 1)))) return 0;
	if (!dhi_point(pt, view, scale_pct, &x, &y, &fl)) {
		if (type != DH_EV_MOUSE_UP) return 0; // the release of a held button is never lost: it goes out where the pointer was
		st->buttons &= ~(1u << code);
		dhi_put(out, type, st->last_fl, st->last_x, st->last_y, code, mods, ns);
		return 1;
	}
	st->last_x = x; st->last_y = y; st->last_fl = fl;
	if (type == DH_EV_SCROLL) {
		if (e.phase & (NSEventPhaseBegan | NSEventPhaseMayBegin)) st->acc_x = st->acc_y = 0;
		int32_t dx = dhi_lines(&st->acc_x, e.deltaX), dy = dhi_lines(&st->acc_y, e.deltaY);
		if (dx == 0 && dy == 0) return 0;
		code = DH_SCROLL_CODE(dx, dy);
	} else if (type == DH_EV_MOUSE_DOWN) st->buttons |= 1u << code;
	else if (type == DH_EV_MOUSE_UP) st->buttons &= ~(1u << code);
	dhi_put(out, type, fl, x, y, code, mods, ns);
	return 1;
}

// The window stops being key: release everything still held (keys, buttons, then modifier keys, each with the levels left), then FOCUS 0.
// Caps Lock is a state, not a held key: it stays, and dhi_focus_gained settles it.
static inline int dhi_focus_lost(dhi_state *st, uint64_t ns, dh_event *out) {
	dh_event *o = out;
	for (uint32_t c = 0; c < 128; c++)
		if (dhi_key_held(st, c) && !dhi_modkey_of(c)) { dhi_key_set(st, c, 0); o = dhi_put(o, DH_EV_KEY_UP, 0, 0, 0, c, dhi_level(st), ns); }
	for (uint32_t b = 0; b < 32; b++)
		if (st->buttons >> b & 1) { st->buttons &= ~(1u << b); o = dhi_put(o, DH_EV_MOUSE_UP, st->last_fl, st->last_x, st->last_y, b, dhi_level(st), ns); }
	for (unsigned i = 0; i < DHI_N_MODKEYS; i++) {
		uint32_t c = dhi_modkeys[i].code;
		if (c != DHI_CAPS && dhi_key_held(st, c)) { dhi_key_set(st, c, 0); o = dhi_put(o, DH_EV_KEY_UP, 0, 0, 0, c, dhi_level(st), ns); }
	}
	st->acc_x = st->acc_y = 0;
	o = dhi_put(o, DH_EV_FOCUS, 0, 0, 0, 0, dhi_level(st), ns);
	return (int)(o - out);
}

// The window becomes key: FOCUS 1, then the modifiers that are down now and the guest does not have (flags: the keyboard's state now).
// Without device bits only the left key of a class can be told. Caps Lock that went off meanwhile is released.
static inline int dhi_focus_gained(dhi_state *st, NSEventModifierFlags flags, uint64_t ns, dh_event *out) {
	dh_event *o = dhi_put(out, DH_EV_FOCUS, 0, 0, 0, 1, dhi_mods(flags), ns);
	for (unsigned i = 0; i < DHI_N_MODKEYS; i++) {
		const dhi_modkey *k = &dhi_modkeys[i];
		int want = (flags & k->cls) && (!k->devs || ((flags & k->devs) ? (flags & k->dev) != 0 : i % 2 == 0));
		if (want == dhi_key_held(st, k->code)) continue;
		dhi_key_set(st, k->code, want);
		o = dhi_put(o, want ? DH_EV_KEY_DOWN : DH_EV_KEY_UP, 0, 0, 0, k->code, dhi_mods(flags), ns);
	}
	return (int)(o - out);
}

static inline void dhi_close(uint64_t ns, dh_event *o) { dhi_put(o, DH_EV_CLOSE_REQUEST, 0, 0, 0, 0, 0, ns); }

// AppKit does not give a key-up to the view while Command is held (the key equivalent took it), so a guest would see Command C go down and C never
// come up. The local monitor for key-up events in dhs_main() asks this: hand the event to the key window's view (it is ours), and pass it on. A second
// delivery does no harm: dhi_event sends a KEY_UP only for a key whose KEY_DOWN was sent, and only once. Nothing is logged about which key.
static inline int dhi_forward_keyup(int is_key_up, uint64_t modifier_flags, int key_window_is_ours) {
	return is_key_up && (modifier_flags & NSEventModifierFlagCommand) && key_window_is_ours;
}

// A key-down goes through NSTextInputContext only when active, accepting text, and without Command held (rule above).
static inline int dhi_use_text_input(int active, int drop_text, uint64_t modifier_flags) {
	return active && !drop_text && !(modifier_flags & NSEventModifierFlagCommand);
}

// Backing pixel size and backingScaleFactor to a RESIZE, clamped to the window's maximum and to 50..400 per cent. 0: unusable.
static inline int dhi_resize(CGSize backing_px, CGFloat backing_scale, uint32_t max_w, uint32_t max_h, uint64_t ns, dh_event *o) {
	double dw = (double)backing_px.width, dh = (double)backing_px.height, ds = (double)backing_scale * 100.0;
	if (!o || !max_w || !max_h || !isfinite(dw) || !isfinite(dh) || !isfinite(ds) || dw < 1.0 || dh < 1.0 || backing_scale <= 0.0) return 0;
	long w = dw >= (double)max_w ? (long)max_w : lround(dw), h = dh >= (double)max_h ? (long)max_h : lround(dh);
	long s = ds >= (double)DHI_SCALE_MAX ? (long)DHI_SCALE_MAX : ds <= (double)DHI_SCALE_MIN ? (long)DHI_SCALE_MIN : lround(ds);
	dhi_put(o, DH_EV_RESIZE, 0, (int32_t)(w < 1 ? 1 : w), (int32_t)(h < 1 ? 1 : h), (uint32_t)s, 0, ns);
	return 1;
}
#endif
