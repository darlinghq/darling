/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_glue.h"

#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* What a table holds for one trap word: the entry a plain trap word selects, and the range of entries a selector may pick from. The
   dispatcher looks a word up at every call the program makes, and a pass over the whole table is a large part of the cost of a short
   call (an emulated processor runs it); the answer for a word never changes, so it is found once. */
struct word_index {
	int filled;
	int16_t plain;          /* index of the entry, -1 when none */
	uint16_t first, end;    /* the entries with a selector for the word are in [first, end) */
};

enum { LINE_A = 0xA000, LINE_A_WORDS = 0x1000 };

struct table_index {
	const struct classic_glue *table;
	const size_t *count;
	struct word_index words[LINE_A_WORDS];
};

static struct table_index index_main = { classic_glue_table, &classic_glue_count, {{0}} };
static struct table_index index_24 = { classic_glue_table24, &classic_glue_count24, {{0}} };
static pthread_mutex_t index_lock = PTHREAD_MUTEX_INITIALIZER;

static int matches(const struct classic_glue *g, uint16_t trap_word)
{
	return ((trap_word ^ g->word) & g->mask) == 0;
}

/* The index of the trap word in the table, NULL for a word outside the A-line traps (the table is scanned for those) */
static const struct word_index *word_index(struct table_index *t, uint16_t trap_word)
{
	struct word_index *w;
	size_t i, n = *t->count;

	if ((trap_word & 0xF000u) != LINE_A || n > UINT16_MAX)
		return NULL;
	w = &t->words[trap_word - LINE_A];
	if (__atomic_load_n(&w->filled, __ATOMIC_ACQUIRE))
		return w;
	pthread_mutex_lock(&index_lock);
	if (!w->filled) {
		w->plain = -1;
		w->first = w->end = 0;
		for (i = 0; i < n; i++) {
			if (!matches(&t->table[i], trap_word))
				continue;
			if (t->table[i].sel_loc == 0) {
				if (w->plain < 0)
					w->plain = (int16_t) i;
			} else {
				if (w->end == 0)
					w->first = (uint16_t) i;
				w->end = (uint16_t) (i + 1);
			}
		}
		__atomic_store_n(&w->filled, 1, __ATOMIC_RELEASE);
	}
	pthread_mutex_unlock(&index_lock);
	return w;
}

static const struct classic_glue *find_plain(struct table_index *t, uint16_t trap_word)
{
	const struct word_index *w = word_index(t, trap_word);
	size_t i;

	if (w)
		return w->plain >= 0 ? &t->table[w->plain] : NULL;
	for (i = 0; i < *t->count; i++)
		if (t->table[i].sel_loc == 0 && matches(&t->table[i], trap_word))
			return &t->table[i];
	return NULL;
}

const struct classic_glue *classic_glue_find(uint16_t trap_word)
{
	return find_plain(&index_main, trap_word);
}

const struct classic_glue *classic_glue_find_selector(const struct classic_glue_env *env, uint16_t trap_word, uint32_t d0, uint32_t args_at,
	int table24)
{
	struct table_index *x = table24 ? &index_24 : &index_main;
	const struct classic_glue *t = x->table;
	const struct word_index *w = word_index(x, trap_word);
	size_t i = w ? w->first : 0, n = w ? w->end : *x->count;

	for (; i < n; i++) {
		uint32_t sel;

		if (t[i].sel_loc == 0 || !matches(&t[i], trap_word))
			continue;
		if (t[i].sel_loc <= 3)
			sel = d0;
		else if (t[i].sel_loc == 4)
			sel = classic_get16(cg_host(env, args_at));
		else
			sel = classic_get32(cg_host(env, args_at));
		if ((sel & t[i].sel_mask) == t[i].selector)
			return &t[i];
	}
	return NULL;
}

const struct classic_glue *classic_glue_find24(uint16_t trap_word)
{
	return find_plain(&index_24, trap_word);
}

void classic_glue_serve(const struct classic_glue *g, const struct classic_glue_env *env, uint32_t d[8], uint32_t a[8], uint32_t args_at,
	uint32_t *popped)
{
	struct classic_regs r;
	unsigned i;

	memset(&r, 0, sizeof r);
	for (i = 0; i < 8; i++) {
		cg_set_d(&r, i, d[i]);
		cg_set_a(&r, i, a[i]);
	}
	/* the glue pops its return address as RTS does: the stack pointer it sees is the one of a call, with that address on top, which is
	   the word below the parameters */
	cg_set_a(&r, 7, args_at - 4u);
	g->fn(env, &r);
	for (i = 0; i < 8; i++) {
		d[i] = cg_d(&r, i);
		a[i] = i == 7 ? a[7] : cg_a(&r, i);
	}
	*popped = cg_a(&r, 7) - args_at;
}

/* ---- windows in the application's storage ---- */

/* The WindowRecord of Inside Macintosh: Macintosh Toolbox Essentials, "The Window Record": a GrafPort and the fields after it. */
enum { WINDOW_RECORD = 156, DIALOG_RECORD = 170, FIRST_ALIASES = 16, RECORD_PORT_BITS = 2, RECORD_PORT_RECT = 16, RECORD_GRAF_PORT = 108, RECORD_WINDOW_KIND = 108,
	RECORD_DEF_PROC = 126, RECORD_NEXT_WINDOW = 144, RECORD_REF_CON = 152 };

/* kind, def_proc and ref_con are what the storage held when it was last copied from the window: a different value now is the application's write */
/* made_def_proc is windowDefProc as the window was made (the handle of the definition of its window definition ID) */
/* port is the GrafPort part of the storage as it was last copied (portBits is kept in bits) */
/* A dialog's storage is a DialogRecord (Inside Macintosh: Macintosh Toolbox Essentials, Dialog Manager, "The Dialog Record"): the
   WindowRecord, then items, textH, editField, editOpen and aDefItem, which dialog holds as they were last copied. */
static struct alias { void *storage, *window; uint16_t kind; uint32_t def_proc, made_def_proc, ref_con; uint8_t bits[14]; bool held;
	uint8_t port[RECORD_GRAF_PORT]; bool is_dialog; uint8_t dialog[DIALOG_RECORD - WINDOW_RECORD]; } *aliases;
static unsigned alias_capacity;
static const struct classic_alias_ops *alias_ops;
unsigned classic_alias_count;
uint8_t *classic_alias_base;
/* A trap runs the Toolbox with the engine's lock released (classic_run.c), so another thread (a completion callback that runs traps) can
   use the table while one adds to it and moves it: every access takes this lock. Nothing under it calls back into the table, except
   through alias_ops, which are Darling's SetWindowKind and SetWRefCon. */
static pthread_mutex_t alias_lock = PTHREAD_MUTEX_INITIALIZER;

static void *storage_of(const void *window)
{
	unsigned i;

	for (i = 0; i < classic_alias_count; i++)
		if (aliases[i].window == window)
			return aliases[i].storage;
	return NULL;
}

/* The storage of the window that Darling's window says is behind it, so that a program that walks nextWindow meets the pointers it keeps */
static void map_next_window(struct alias *a)
{
	uint8_t *next_at = (uint8_t *)a->storage + RECORD_NEXT_WINDOW;
	void *storage = storage_of(classic_alias_host(classic_get32(next_at)));

	if (storage)
		classic_put32(next_at, classic_alias_guest(storage));
}

static void copy_record(struct alias *a)
{
	uint8_t held[sizeof a->bits];

	if (a->held)
		memcpy(held, (const uint8_t *)a->storage + RECORD_PORT_BITS, sizeof held);
	memcpy(a->storage, a->window, a->is_dialog ? DIALOG_RECORD : WINDOW_RECORD);
	if (a->held)
		memcpy((uint8_t *)a->storage + RECORD_PORT_BITS, held, sizeof held);
	map_next_window(a);
	a->kind = classic_get16((const uint8_t *)a->storage + RECORD_WINDOW_KIND);
	a->def_proc = classic_get32((const uint8_t *)a->storage + RECORD_DEF_PROC);
	a->ref_con = classic_get32((const uint8_t *)a->storage + RECORD_REF_CON);
	if (!a->held)
		memcpy(a->bits, (const uint8_t *)a->storage + RECORD_PORT_BITS, sizeof a->bits);
	memcpy(a->port, a->storage, sizeof a->port);
	if (a->is_dialog)
		memcpy(a->dialog, (const uint8_t *)a->storage + WINDOW_RECORD, sizeof a->dialog);
}

/* The fields of a DialogRecord after its WindowRecord that the program wrote (aDefItem, for one) go into the record that Darling's dialog keeps */
static void take_dialog_fields(struct alias *a)
{
	const uint8_t *now = (const uint8_t *)a->storage + WINDOW_RECORD;
	uint8_t *dialog = (uint8_t *)a->window + WINDOW_RECORD;
	unsigned i;

	if (!a->is_dialog || memcmp(now, a->dialog, sizeof a->dialog) == 0)
		return;
	for (i = 0; i < sizeof a->dialog; i++)
		if (now[i] != a->dialog[i])
			dialog[i] = now[i];
	memcpy(a->dialog, now, sizeof a->dialog);
}

/* The GrafPort at the start of the storage is the window's port (Inside Macintosh: Imaging With QuickDraw, "GrafPort"; Macintosh Toolbox
   Essentials, "The Window Record"): a field of it that the program wrote since the last copy (thePort^.grafProcs, a pen location, a
   region handle, the port rectangle) is written into Darling's window record, where QuickDraw reads it. portBits is not among them: a
   BitMap stored there is SetPortBits (below). Returns whether the port rectangle changed, with the rectangle it was in old_rect. */
static bool take_port_fields(struct alias *a, uint8_t old_rect[8])
{
	const uint8_t *now = a->storage;
	uint8_t *window = a->window;
	bool rect = false;
	unsigned i;

	memcpy(old_rect, a->port + RECORD_PORT_RECT, 8);
	/* this runs at every trap for every window in the program's storage, and almost always nothing changed */
	if (memcmp(now, a->port, RECORD_GRAF_PORT) == 0)
		return false;
	for (i = 0; i < RECORD_GRAF_PORT; i++) {
		if (i >= RECORD_PORT_BITS && i < RECORD_PORT_BITS + sizeof a->bits)
			continue;
		if (now[i] != a->port[i]) {
			window[i] = now[i];
			if (i >= RECORD_PORT_RECT && i < RECORD_PORT_RECT + 8)
				rect = true;
		}
	}
	memcpy(a->port, now, sizeof a->port);
	return rect;
}

void classic_alias_set_ops(const struct classic_alias_ops *ops)
{
	alias_ops = ops;
}

/* An entry is stale when the application gives its storage a new window (it reused the storage), or when its window address is made
   again (the window was disposed of without a call that forgets it): the old entry would map the storage, or the window, to the wrong one. */
static void drop_stale(void *storage, void *window)
{
	unsigned i = 0;

	while (i < classic_alias_count) {
		if (aliases[i].storage == storage || aliases[i].window == window)
			aliases[i] = aliases[--classic_alias_count];
		else
			i++;
	}
}

static void *add_alias(void *storage, void *window, bool is_dialog)
{
	if (!storage || !window)
		return window;
	pthread_mutex_lock(&alias_lock);
	drop_stale(storage, window);
	if (classic_alias_count == alias_capacity) {
		unsigned capacity = alias_capacity ? alias_capacity * 2 : FIRST_ALIASES;
		struct alias *grown = realloc(aliases, capacity * sizeof *grown);

		if (!grown) {
			pthread_mutex_unlock(&alias_lock);
			return NULL;
		}
		aliases = grown;
		alias_capacity = capacity;
	}
	aliases[classic_alias_count].storage = storage;
	aliases[classic_alias_count].window = window;
	aliases[classic_alias_count].held = false;
	aliases[classic_alias_count].is_dialog = is_dialog;
	copy_record(&aliases[classic_alias_count]);
	aliases[classic_alias_count].made_def_proc = aliases[classic_alias_count].def_proc;
	classic_alias_count++;
	pthread_mutex_unlock(&alias_lock);
	return storage;
}

void *classic_alias_add(void *storage, void *window)
{
	return add_alias(storage, window, false);
}

void *classic_alias_add_dialog(void *storage, void *dialog)
{
	return add_alias(storage, dialog, true);
}

void classic_alias_remove(void *window)
{
	unsigned i;

	pthread_mutex_lock(&alias_lock);
	for (i = 0; i < classic_alias_count; i++) {
		if (aliases[i].window == window) {
			aliases[i] = aliases[--classic_alias_count];
			break;
		}
	}
	pthread_mutex_unlock(&alias_lock);
}

void *classic_alias_window(const void *storage)
{
	void *window = NULL;
	unsigned i;

	pthread_mutex_lock(&alias_lock);
	for (i = 0; i < classic_alias_count; i++)
		if (aliases[i].storage == storage) {
			window = aliases[i].window;
			break;
		}
	pthread_mutex_unlock(&alias_lock);
	return window;
}

/* The storage of a window is the window for every call that takes a pointer, and so is the portBits field in it: a program names the BitMap of
   its window's port as w^.portBits (Inside Macintosh: Imaging With QuickDraw, "CopyBits": the destination of a copy into the current port is
   its portBits), and Darling's QuickDraw knows the port by the portBits of Darling's window record. Without that a copy into the window was
   one into a plain BitMap: not clipped to the port's regions, not through the port's bits procedure, not recorded into an open picture.
   A BitMap that the program stored into the field and the window has not taken (held) is the program's own and stays as it is. */
void *classic_alias_pointer(const void *host)
{
	void *found = NULL;
	unsigned i;

	pthread_mutex_lock(&alias_lock);
	for (i = 0; i < classic_alias_count; i++) {
		if (aliases[i].storage == host) {
			found = aliases[i].window;
			break;
		}
		if ((const uint8_t *)aliases[i].storage + RECORD_PORT_BITS == (const uint8_t *)host) {
			if (!aliases[i].held)
				found = (uint8_t *)aliases[i].window + RECORD_PORT_BITS;
			break;
		}
	}
	pthread_mutex_unlock(&alias_lock);
	return found;
}

void *classic_alias_storage(const void *window)
{
	void *storage;

	pthread_mutex_lock(&alias_lock);
	storage = storage_of(window);
	pthread_mutex_unlock(&alias_lock);
	return storage;
}

void classic_alias_sync(void)
{
	unsigned i;

	pthread_mutex_lock(&alias_lock);
	for (i = 0; i < classic_alias_count; i++)
		copy_record(&aliases[i]);
	pthread_mutex_unlock(&alias_lock);
}

void classic_alias_before(void)
{
	/* the windows whose port rectangle the application wrote: told after the lock is released, as resizing a window can call back into the
	   table (the window list observer names windows by their storage) */
	struct { void *window; int16_t was[4], now[4]; } moved[FIRST_ALIASES];
	unsigned i, nmoved = 0;
	/* and the windows whose windowDefProc it wrote: the definition that is stored is called, which makes traps of its own */
	struct { void *window; uint32_t field; bool own; } defined[FIRST_ALIASES];
	unsigned ndefined = 0;

	pthread_mutex_lock(&alias_lock);
	for (i = 0; alias_ops && i < classic_alias_count; i++) {
		struct alias *a = &aliases[i];
		uint8_t old_rect[8];
		uint16_t kind = classic_get16((const uint8_t *)a->storage + RECORD_WINDOW_KIND);
		uint32_t def_proc = classic_get32((const uint8_t *)a->storage + RECORD_DEF_PROC);
		uint32_t ref_con = classic_get32((const uint8_t *)a->storage + RECORD_REF_CON);

		if (kind != a->kind)
			alias_ops->set_window_kind(a->window, (int16_t)kind);
		if (ref_con != a->ref_con)
			alias_ops->set_ref_con(a->window, (int32_t)ref_con);
		/* windowDefProc: the application's handle is read back from Darling's record, and the function it holds is the window's */
		if (def_proc != a->def_proc) {
			if (alias_ops->set_own_definition && ndefined == FIRST_ALIASES) {
				/* (the rest at the next trap) */
				def_proc = a->def_proc;
			} else {
				classic_put32((uint8_t *)a->window + RECORD_DEF_PROC, def_proc);
				if (alias_ops->set_own_definition) {
					defined[ndefined].window = a->window;
					defined[ndefined].field = def_proc;
					defined[ndefined].own = def_proc != a->made_def_proc;
					ndefined++;
				}
			}
		}
		a->kind = kind;
		a->def_proc = def_proc;
		a->ref_con = ref_con;
		take_dialog_fields(a);
		if (take_port_fields(a, old_rect) && alias_ops->port_rect_changed && nmoved < FIRST_ALIASES) {
			const uint8_t *r = (const uint8_t *)a->storage + RECORD_PORT_RECT;
			unsigned k;

			moved[nmoved].window = a->window;
			for (k = 0; k < 4; k++) {
				moved[nmoved].was[k] = (int16_t)classic_get16(old_rect + 2 * k);
				moved[nmoved].now[k] = (int16_t)classic_get16(r + 2 * k);
			}
			nmoved++;
		}
		/* portBits is where the window's port draws: a BitMap that the program stores there (a program that draws a glyph or a shape off screen
		   does, with no call) is what SetPortBits makes, and the window's own BitMap stored back is the window's again (Inside Macintosh:
		   Imaging With QuickDraw, GrafPort, SetPortBits) */
		if (alias_ops->set_port_bits && memcmp(a->bits, (const uint8_t *)a->storage + RECORD_PORT_BITS, sizeof a->bits) != 0) {
			const uint8_t *bm = (const uint8_t *)a->storage + RECORD_PORT_BITS;
			int16_t bounds[4] = { (int16_t)classic_get16(bm + 6), (int16_t)classic_get16(bm + 8), (int16_t)classic_get16(bm + 10), (int16_t)classic_get16(bm + 12) };

			/* a BitMap that is not complete yet (the program stores its fields one at a time, and SetRect is a call that stores the
			   bounds) is not taken: the program's bytes stay in the record, and the next call tries them again */
			a->held = !alias_ops->set_port_bits(a->window, classic_get32(bm), classic_get16(bm + 4), bounds);
			if (!a->held)
				memcpy(a->bits, bm, sizeof a->bits);
		}
	}
	pthread_mutex_unlock(&alias_lock);
	for (i = 0; i < ndefined; i++)
		alias_ops->set_own_definition(defined[i].window, defined[i].own, defined[i].field);
	for (i = 0; i < nmoved; i++)
		alias_ops->port_rect_changed(moved[i].window, moved[i].was, moved[i].now);
}
