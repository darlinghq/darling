// SPDX-License-Identifier: GPL-3.0-only
// dh_menu_proto: the guest's menu for the Mac's menu bar as one table, and the pure check the provider runs on its private copy. The whole menu
// comes at once: it is taken as it is or refused, so there is no half-changed state. Body: dhw_menu_body, count entries, text_len bytes of text,
// zero bytes up to a multiple of 4. All fields are 32 bits wide, so the sizes are the same for a 32-bit guest.
#ifndef DH_MENU_PROTO_H
#define DH_MENU_PROTO_H
#include <stdint.h>
#include "dh_window_proto.h"

#define DHW_MENU_ITEMS 1024u  // in the whole menu, separators included
#define DHW_MENU_DEPTH 6u     // the bar itself is 1
#define DHW_MENU_BAR 32u      // titles in the bar
#define DHW_MENU_TITLE 256u   // bytes of one title
#define DHW_MENU_TEXT 32768u  // bytes of all titles

#define DHW_MK_ITEM DH_MENU_ITEM
#define DHW_MK_SUBMENU DH_MENU_SUBMENU
#define DHW_MK_SEPARATOR DH_MENU_SEPARATOR
#define DHW_MS_ENABLED DH_MENU_ENABLED
#define DHW_MS_CHECKED DH_MENU_CHECKED
#define DHW_MS_MIXED DH_MENU_MIXED // not together with CHECKED
#define DHW_MENU_MODS (DH_MOD_SHIFT | DH_MOD_CTRL | DH_MOD_ALT | DH_MOD_CMD)

typedef struct { uint32_t handle, count, text_len; } dhw_menu_body; // handle: the connection's queue
// number: the guest's name for the item, not 0, unique in the menu. parent: 1 + the index of an EARLIER submenu entry, 0 for the bar. key: 0 or a shortcut.
typedef dh_menu_item dhw_menu_item;
typedef struct { int32_t status; uint32_t serial; } dhw_menu_reply_body;

static inline uint32_t dhw_menu_size(uint32_t count, uint32_t text_len) { // of the body; the caller has checked both limits
	return (uint32_t)sizeof(dhw_menu_body) + count * (uint32_t)sizeof(dhw_menu_item) + ((text_len + 3) & ~3u);
}

// Characters that show nothing or change the direction of the text around them: a title with them could read as something else than it is.
static inline int dhw_char_hidden(uint32_t c) {
	static const uint32_t r[][2] = { { 0xAD, 0xAD }, { 0x34F, 0x34F }, { 0x600, 0x605 }, { 0x61C, 0x61C }, { 0x6DD, 0x6DD }, { 0x70F, 0x70F }, { 0x890, 0x891 }, { 0x8E2, 0x8E2 },
		{ 0x115F, 0x1160 }, { 0x17B4, 0x17B5 }, { 0x180B, 0x180F }, { 0x200B, 0x200F }, { 0x2028, 0x202E }, { 0x2060, 0x206F }, { 0x3164, 0x3164 }, { 0xFE00, 0xFE0F }, { 0xFEFF, 0xFEFF },
		{ 0xFFA0, 0xFFA0 }, { 0xFFF0, 0xFFFB }, { 0x110BD, 0x110BD }, { 0x110CD, 0x110CD }, { 0x13430, 0x1343F }, { 0x1BCA0, 0x1BCA3 }, { 0x1D173, 0x1D17A }, { 0xE0000, 0xE0FFF } };
	for (unsigned i = 0; i < sizeof r / sizeof r[0]; i++) if (c >= r[i][0] && c <= r[i][1]) return 1;
	return 0;
}
static inline int dhw_char_control(uint32_t c) { return c < 0x20 || (c >= 0x7F && c < 0xA0); }

// The next scalar of text that dhw_utf8_ok() accepted; *i moves past it.
static inline uint32_t dhw_utf8_next(const uint8_t *s, uint32_t *i) {
	uint32_t c = s[(*i)++], more = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
	if (more) c &= 0x3Fu >> more;
	while (more--) c = c << 6 | (s[(*i)++] & 0x3Fu);
	return c;
}
// Copies a checked title without hidden characters, at most max bytes of whole characters. Returns the length.
static inline uint32_t dhw_title_clean(const uint8_t *s, uint32_t n, uint8_t *out, uint32_t max) {
	uint32_t i = 0, o = 0;
	while (i < n) {
		uint32_t at = i, c = dhw_utf8_next(s, &i);
		if (dhw_char_hidden(c) || dhw_char_control(c)) continue;
		if (o + (i - at) > max) break;
		while (at < i) out[o++] = s[at++];
	}
	return o;
}

// A printable character, or one of AppKit's numbers for the keys without one.
static inline int dhw_menu_key_ok(uint32_t k) {
	if (k == 0x08 || k == 0x09 || k == 0x0D || k == 0x1B || k == 0x7F) return 1; // backspace, tab, return, escape, delete
	if (k >= 0xF700 && k <= 0xF70F) return 1;                                    // arrows, F1 to F12
	if (k == 0xF728 || k == 0xF729 || k == 0xF72B || k == 0xF72C || k == 0xF72D) return 1; // forward delete, home, end, page up, page down
	return dhw_scalar_ok(k) && !dhw_char_control(k) && !dhw_char_hidden(k) && !(k >= 0xE000 && k <= 0xF8FF);
}
// A letter's case says nothing that Shift does not say: A with Cmd is a with Shift and Cmd.
static inline void dhw_menu_key_plain(uint32_t *key, uint32_t *mods) { if (*key >= 'A' && *key <= 'Z') { *key += 'a' - 'A'; *mods |= DH_MOD_SHIFT; } }
// Quit, Hide and Hide Others are the provider's.
static inline int dhw_menu_key_reserved(uint32_t key, uint32_t mods) {
	dhw_menu_key_plain(&key, &mods);
	return (key == 'q' && mods == DH_MOD_CMD) || (key == 'h' && (mods == DH_MOD_CMD || mods == (DH_MOD_CMD | DH_MOD_ALT)));
}

// body: a private, 4-byte aligned copy of size bytes. c->is_queue: the handle is the connection's queue.
static inline int32_t dhw_check_menu(const void *body, uint32_t size, const dhw_ctx *c) {
	const dhw_menu_body *b = (const dhw_menu_body *)body;
	uint8_t depth[DHW_MENU_ITEMS], seen[DHW_MENU_ITEMS * 2];
	uint32_t slot[DHW_MENU_ITEMS * 2], bar = 0;
	if (size < sizeof *b) return DH_E_INVAL;
	if (c->offscreen || !c->can_show) return DH_E_UNSUPPORTED;
	if (!c->is_queue) return DH_E_INVAL;
	if (b->count > DHW_MENU_ITEMS) return DH_E_INVAL;
	if (b->text_len > DHW_MENU_TEXT) return DH_E_INVAL;
	if (size != dhw_menu_size(b->count, b->text_len)) return DH_E_INVAL;
	const dhw_menu_item *it = (const dhw_menu_item *)(b + 1);
	const uint8_t *text = (const uint8_t *)(it + b->count);
	__builtin_memset(seen, 0, sizeof seen);
	for (uint32_t i = 0; i < b->count; i++) {
		const dhw_menu_item *m = &it[i];
		if (m->number == 0) return DH_E_INVAL;
		uint32_t h = m->number * 2654435761u % (DHW_MENU_ITEMS * 2); // a table twice as large as the menu always has a free place
		for (; seen[h]; h = (h + 1) % (DHW_MENU_ITEMS * 2)) if (slot[h] == m->number) return DH_E_INVAL;
		seen[h] = 1; slot[h] = m->number;
		if (m->parent > i) return DH_E_INVAL; // earlier entries only: no loops
		if (m->parent && it[m->parent - 1].kind != DHW_MK_SUBMENU) return DH_E_INVAL;
		if (!m->parent && ++bar > DHW_MENU_BAR) return DH_E_INVAL;
		if (!m->parent && m->kind != DHW_MK_SUBMENU) return DH_E_INVAL; // the Mac's bar shows menus only
		depth[i] = m->parent ? depth[m->parent - 1] + 1 : 1;
		if (depth[i] > DHW_MENU_DEPTH) return DH_E_INVAL;
		if (m->kind < DHW_MK_ITEM || m->kind > DHW_MK_SEPARATOR) return DH_E_INVAL;
		if (m->state & ~(DHW_MS_ENABLED | DHW_MS_CHECKED | DHW_MS_MIXED)) return DH_E_INVAL;
		if ((m->state & DHW_MS_CHECKED) && (m->state & DHW_MS_MIXED)) return DH_E_INVAL;
		if (m->mods & ~DHW_MENU_MODS) return DH_E_INVAL;
		if (m->key ? (m->kind != DHW_MK_ITEM || !(m->mods & DH_MOD_CMD) || !dhw_menu_key_ok(m->key)) : m->mods != 0) return DH_E_INVAL;
		if (m->title_len > DHW_MENU_TITLE) return DH_E_INVAL;
		if (m->title_off > b->text_len || m->title_len > b->text_len - m->title_off) return DH_E_INVAL;
		if (!dhw_utf8_ok(text + m->title_off, m->title_len)) return DH_E_INVAL;
		for (uint32_t k = 0; k < m->title_len; ) if (dhw_char_control(dhw_utf8_next(text + m->title_off, &k))) return DH_E_INVAL;
	}
	return DH_OK;
}
DH_STATIC_ASSERT(sizeof(mach_msg_header_t) + sizeof(dhw_menu_body) == DHW_MENU_MIN && DHW_MENU_MIN + DHW_MENU_ITEMS * 32 + DHW_MENU_TEXT >= DHW_MENU_MSG, menu_message);
DH_STATIC_ASSERT(sizeof(dhw_menu_body) == 12 && sizeof(dhw_menu_item) == 32 && sizeof(dhw_menu_reply_body) == 8, menu_sizes);
#endif
