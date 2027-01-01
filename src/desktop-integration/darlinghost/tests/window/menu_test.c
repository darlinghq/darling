// SPDX-License-Identifier: GPL-3.0-only
// Unit tests of dh_menu_proto.h and dh_menu_state.h: every limit at its value and one past it, and the rules for owner, serial and Quit.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dh_menu_proto.h"
#include "dh_menu_state.h"
static int fails;
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); fails++; } } while (0)
static const dhw_ctx Q = { .is_queue = 1, .can_show = 1 };
typedef struct { dhw_menu_item it[DHW_MENU_ITEMS + 1]; uint32_t n, text_len; uint8_t text[DHW_MENU_TEXT + 8]; } menu;
static menu M;
static void reset(void) { memset(&M, 0, sizeof M); }
static uint32_t add(uint32_t parent, uint32_t kind, const char *t) {
	dhw_menu_item *m = &M.it[M.n++]; uint32_t n = (uint32_t)strlen(t);
	*m = (dhw_menu_item){ .number = M.n, .parent = parent, .kind = kind, .state = DHW_MS_ENABLED, .title_off = M.text_len, .title_len = n };
	memcpy(M.text + M.text_len, t, n); M.text_len += n;
	return M.n;
}
static int32_t run_as(const dhw_ctx *c, int32_t extra) { // exactly as many bytes as it says, so that ASan sees a read past the end
	uint32_t size = dhw_menu_size(M.n, M.text_len), got = (uint32_t)((int32_t)size + extra); uint8_t *p = calloc(1, got > size ? got : size);
	dhw_menu_body b = { 7, M.n, M.text_len }; memcpy(p, &b, sizeof b); memcpy(p + sizeof b, M.it, M.n * sizeof M.it[0]); memcpy(p + sizeof b + M.n * sizeof M.it[0], M.text, M.text_len);
	uint8_t *e = malloc(got); memcpy(e, p, got); int32_t r = dhw_check_menu(e, got, c); free(e); free(p);
	return r;
}
static int32_t run(void) { return run_as(&Q, 0); }
static dhw_menu_item *base(void) { reset(); uint32_t f = add(0, DHW_MK_SUBMENU, "File"); add(f, DHW_MK_ITEM, "New"); return &M.it[1]; }
#define BAD(name, change) do { dhw_menu_item *m = base(); (void)m; change; CHECK(name, run() == DH_E_INVAL); } while (0)
#define GOOD(name, change) do { dhw_menu_item *m = base(); (void)m; change; CHECK(name, run() == DH_OK); } while (0)
int main(void) {
	GOOD("a small menu", ); reset(); CHECK("an empty menu", run() == DH_OK);
	dhw_ctx c = Q; base(); c.is_queue = 0; CHECK("a window's handle is refused", run_as(&c, 0) == DH_E_INVAL);
	c = Q; c.offscreen = 1; CHECK("offscreen there is no menu bar", run_as(&c, 0) == DH_E_UNSUPPORTED);
	c = Q; c.can_show = 0; CHECK("without a screen neither", run_as(&c, 0) == DH_E_UNSUPPORTED);
	base(); CHECK("4 bytes too many", run_as(&Q, 4) == DH_E_INVAL); base(); CHECK("4 bytes too few", run_as(&Q, -4) == DH_E_INVAL);
	uint32_t tiny[2] = { 7, 0 }; CHECK("no room for the head", dhw_check_menu(tiny, 8, &Q) == DH_E_INVAL);
	uint32_t huge[3] = { 7, 0x08000000, 0 }; CHECK("a count whose size wraps to nothing", dhw_check_menu(huge, 12, &Q) == DH_E_INVAL);
	uint32_t text[3] = { 7, 0, 0xFFFFFFFD }; CHECK("a text length whose size wraps to nothing", dhw_check_menu(text, 12, &Q) == DH_E_INVAL);
	BAD("number 0", m->number = 0); BAD("a number twice", m->number = 1); GOOD("the largest number", m->number = 0xFFFFFFFF);
	BAD("its own parent", m->parent = 2); BAD("a later parent", m->parent = 3); BAD("a parent far outside", m->parent = 0xFFFFFFFF);
	BAD("a parent that is an item", add(2, DHW_MK_ITEM, "x")); BAD("an item in the bar", add(0, DHW_MK_ITEM, "x"));
	BAD("kind 0", m->kind = 0); BAD("kind 4", m->kind = 4); BAD("an unknown state bit", m->state = 8); BAD("checked and mixed", m->state = DHW_MS_CHECKED | DHW_MS_MIXED); GOOD("mixed", m->state = DHW_MS_MIXED);
	GOOD("Cmd-N", (m->key = 'n', m->mods = DH_MOD_CMD)); BAD("a shortcut without Cmd", (m->key = 'n', m->mods = DH_MOD_SHIFT)); BAD("modifiers without a key", m->mods = DH_MOD_CMD);
	BAD("an unknown modifier", (m->key = 'n', m->mods = DH_MOD_CMD | 0x100)); BAD("a control character as key", (m->key = 1, m->mods = DH_MOD_CMD)); BAD("a surrogate as key", (m->key = 0xD800, m->mods = DH_MOD_CMD));
	BAD("an invisible key", (m->key = 0x200B, m->mods = DH_MOD_CMD)); GOOD("F12", (m->key = 0xF70F, m->mods = DH_MOD_CMD)); BAD("F13", (m->key = 0xF710, m->mods = DH_MOD_CMD)); GOOD("left arrow", (m->key = 0xF702, m->mods = DH_MOD_CMD));
	BAD("a shortcut on a submenu", (M.it[0].key = 'n', M.it[0].mods = DH_MOD_CMD));
	BAD("a title past the end", m->title_len++); BAD("a title that starts past the end", (m->title_off = M.text_len + 1, m->title_len = 0)); BAD("an offset that wraps", (m->title_off = 0xFFFFFFFF, m->title_len = 2));
	GOOD("an empty title at the end", (m->title_off = M.text_len, m->title_len = 0)); BAD("broken UTF-8", M.text[5] = 0xFF); BAD("a new line in a title", M.text[5] = '\n'); BAD("DEL in a title", M.text[5] = 0x7F);
	BAD("a C1 control in a title", (M.text[5] = 0xC2, M.text[6] = 0x85));
	char t[DHW_MENU_TITLE + 2]; memset(t, 'x', sizeof t); t[DHW_MENU_TITLE] = 0; GOOD("the longest title", add(1, DHW_MK_ITEM, t)); t[DHW_MENU_TITLE] = 'x'; t[DHW_MENU_TITLE + 1] = 0; BAD("one byte longer", add(1, DHW_MK_ITEM, t));
	reset(); uint32_t p = 0; for (uint32_t i = 0; i < DHW_MENU_DEPTH; i++) p = add(p, DHW_MK_SUBMENU, "s"); CHECK("the deepest menu", run() == DH_OK); add(p, DHW_MK_ITEM, "s"); CHECK("one deeper", run() == DH_E_INVAL);
	reset(); for (uint32_t i = 0; i < DHW_MENU_BAR; i++) add(0, DHW_MK_SUBMENU, "b"); CHECK("the widest bar", run() == DH_OK); add(0, DHW_MK_SUBMENU, "b"); CHECK("one title more", run() == DH_E_INVAL);
	reset(); add(0, DHW_MK_SUBMENU, "f"); while (M.n < DHW_MENU_ITEMS) add(1, DHW_MK_SEPARATOR, ""); CHECK("the most items", run() == DH_OK);
	for (uint32_t i = 0; i < M.n; i++) M.it[i].number = (i + 1) * 2048; CHECK("numbers that all fall on one place of the table", run() == DH_OK); M.it[1023].number = 2048; CHECK("and the last one is the first again", run() == DH_E_INVAL);
	M.it[1023].number = 5; add(1, DHW_MK_SEPARATOR, ""); CHECK("one item more", run() == DH_E_INVAL);
	base(); M.text_len = DHW_MENU_TEXT; CHECK("the most text", run() == DH_OK); M.text_len++; CHECK("one byte more text", run() == DH_E_INVAL);
	const struct { const char *in, *out; } w[] = { { "Save", "Save" }, { "a\xE2\x80\xAE" "b", "ab" }, { "\xE2\x80\x8B", "" }, { "x\xC2\xADy", "xy" }, { "\xE2\x81\xA6q\xE2\x81\xA9", "q" }, { "\xF3\xA0\x81\xA1z", "z" }, { "\xC3\x84 \xE2\x82\xAC \xF0\x9F\x98\x80", "\xC3\x84 \xE2\x82\xAC \xF0\x9F\x98\x80" } };
	int ok = 1; for (unsigned i = 0; i < sizeof w / sizeof w[0]; i++) { uint8_t o[64]; uint32_t n = dhw_title_clean((const uint8_t *)w[i].in, (uint32_t)strlen(w[i].in), o, 64); ok &= n == strlen(w[i].out) && !memcmp(o, w[i].out, n); } CHECK("hidden and direction characters go, the others stay", ok);
	uint8_t o[4]; CHECK("a cut title ends after a whole character", dhw_title_clean((const uint8_t *)"ab\xE2\x82\xAC", 5, o, 4) == 2);
	CHECK("Cmd-Q and Cmd-H are the provider's", dhw_menu_key_reserved('q', DH_MOD_CMD) && dhw_menu_key_reserved('h', DH_MOD_CMD) && dhw_menu_key_reserved('h', DH_MOD_CMD | DH_MOD_ALT));
	CHECK("their neighbours are not", !dhw_menu_key_reserved('q', DH_MOD_CMD | DH_MOD_SHIFT) && !dhw_menu_key_reserved('Q', DH_MOD_CMD) && !dhw_menu_key_reserved('n', DH_MOD_CMD));

	dhm_state s = { 0 }; int a, b; uint32_t one = dhm_accept(&s, &a), two;
	CHECK("the first menu has a serial", one != 0); CHECK("no choice before it is shown", !dhm_choice_ok(&s)); s.shown = one; CHECK("a choice from the shown menu", dhm_choice_ok(&s));
	CHECK("another connection is refused", dhm_accept(&s, &b) == 0 && dhm_choice_ok(&s)); two = dhm_accept(&s, &a); CHECK("no choice from the old menu while a new one waits", two != one && !dhm_choice_ok(&s));
	CHECK("the end of another connection changes nothing", !dhm_gone(&s, &b) && s.owner == &a); CHECK("the owner's end takes the menu", dhm_gone(&s, &a) && !dhm_choice_ok(&s)); CHECK("then another may have it", dhm_accept(&s, &b) != 0);
	s.newest = 0xFFFFFFFF; CHECK("serials wrap past 0", dhm_accept(&s, &b) == 1);
	CHECK("Quit asks the guest first", dhm_quit(&s, 100) == DHM_TELL_GUEST); CHECK("and waits", dhm_tick(&s, 100 + DHM_QUIT_WAIT_NS - 1) == DHM_NOTHING); CHECK("5 seconds without an answer bring the provider's question", dhm_tick(&s, 100 + DHM_QUIT_WAIT_NS) == DHM_ASK_USER);
	CHECK("another connection cannot answer", !dhm_answer(&s, &a, 1)); CHECK("a guest that asks the user", dhm_answer(&s, &b, 1)); CHECK("has all the time", dhm_tick(&s, 1ull << 62) == DHM_NOTHING);
	CHECK("a second Quit brings the provider's own question", dhm_quit(&s, 200) == DHM_ASK_USER); CHECK("the user said no", dhm_answer(&s, &b, 0) && dhm_tick(&s, 1ull << 62) == DHM_NOTHING);
	CHECK("an answer that nobody asked for", !dhm_answer(&s, &b, 1)); CHECK("the next Quit starts again", dhm_quit(&s, 300) == DHM_TELL_GUEST); CHECK("a second one at once asks the user", dhm_quit(&s, 301) == DHM_ASK_USER);
	dhm_gone(&s, &b); CHECK("a guest that is gone is not waited for", dhm_tick(&s, 1ull << 62) == DHM_NOTHING); CHECK("Quit without a program to tell asks the user", dhm_quit(&s, 1) == DHM_ASK_USER);
	dhm_accept(&s, &a); dhm_quit(&s, 1); dhm_gone(&s, &a); dhm_accept(&s, &b); CHECK("a new owner does not inherit the Quit of the last one", dhm_quit(&s, 2) == DHM_TELL_GUEST);
	return fails != 0;
}
