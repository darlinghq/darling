#include "emu_x11_thunks.h"
#include <stdlib.h>
#include <string.h>

// A capability downgrade: each stub reports its feature absent (0, False or NULL), so the caller skips that feature.
// Arguments are never read.
static int thunk_absent(struct emu_i386_state* st)
{
	st->eax = 0;
	return 0;
}

static const struct emu_dlsym32_thunk g_x11_thunks[] = {
	{ "XOpenIM", thunk_absent },              // -[CGSX11InputMethod xim]: no input method
	{ "XRRQueryExtension", thunk_absent },    // CGSConnectionX11 init and setMode:forScreen:, X11MonitorsCopy: no XRandR
	{ "XSetLocaleModifiers", thunk_absent },  // -[CGSX11InputMethod xim]: NULL modifiers
	{ "XShapeQueryExtension", thunk_absent }, // X11WindowSetIgnoresMouseEvents in X11InputShape.h: no XShape
	{ "XkbLibraryVersion", thunk_absent },    // CGSConnectionX11 init and -_doCreateKeyboardLayout: no Xkb
};

static int cmp_thunk(const void* key, const void* elem)
{
	return strcmp((const char*)key, ((const struct emu_dlsym32_thunk*)elem)->name);
}

const struct emu_dlsym32_thunk* emu_x11_thunks(size_t* count)
{
	if (count) *count = sizeof(g_x11_thunks) / sizeof(g_x11_thunks[0]);
	return g_x11_thunks;
}

emu_dlsym32_thunk_fn emu_x11_thunk_lookup(const char* name)
{
	if (!name || !name[0]) return NULL;
	const struct emu_dlsym32_thunk* hit = bsearch(
		name, g_x11_thunks, sizeof(g_x11_thunks) / sizeof(g_x11_thunks[0]), sizeof(g_x11_thunks[0]), cmp_thunk);
	return hit ? hit->fn : NULL;
}
