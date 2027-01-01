// SPDX-License-Identifier: GPL-3.0-only
// The handler tables of the Apple Event Manager, for the stub library CoreServices: a real table and nothing else. A program may install, look up and remove handlers
// of events and the special handlers of the manager; nothing is ever delivered, because no event can arrive without launchservicesd. Everything that builds or sends
// a descriptor is a loud stub (AECreate*, AESend*, AEGetParam*, ...).
// The answers are those of Darling's AEEvents.c, so that this table and Darling's own behave alike: a lookup that finds nothing is errAEHandlerNotFound (-1717), a NULL
// handler to install is paramErr (-50), a handler that is not the installed one is not removed and the removal still says noErr. The last rule is an observation that a comment in
// Darling's AEEvents.c attributes to macOS Mojave 10.14.4; a small program on macOS 26 gives the same (removal of another handler: 0, the installed one stays, a second removal
// of the right one: -1717), and so for lookup and removal without a handler. One known difference: on macOS 26 installing a NULL handler returns noErr and stores it. The table
// is fixed (no allocator, no lock from libSystem: a spin flag), and a full table is memFullErr (-108), not a silent drop.
typedef unsigned int u32; typedef short OSErr; typedef unsigned char Boolean; typedef long SRefCon; typedef void *AEEventHandlerUPP;
#define noErr 0
#define paramErr (-50)
#define memFullErr (-108)
#define errAEHandlerNotFound (-1717)

static char lk;
static void lock(void) { while (__atomic_test_and_set(&lk, __ATOMIC_ACQUIRE)) __builtin_arm_yield(); }
static void unlock(void) { __atomic_clear(&lk, __ATOMIC_RELEASE); }

typedef struct { u32 cls, id; AEEventHandlerUPP fn; SRefCon ref; Boolean sys; } ev_t;
typedef struct { u32 key; AEEventHandlerUPP fn; Boolean sys; } sp_t;
enum { NEV = 128, NSP = 16 };
static ev_t evs[NEV]; static int nev;
static sp_t sps[NSP]; static int nsp;

static ev_t *find_ev(u32 c, u32 i, Boolean s) { for (int k = 0; k < nev; k++) if (evs[k].cls == c && evs[k].id == i && evs[k].sys == s) return &evs[k]; return 0; }
static sp_t *find_sp(u32 key, Boolean s) { for (int k = 0; k < nsp; k++) if (sps[k].key == key && sps[k].sys == s) return &sps[k]; return 0; }

__attribute__((visibility("default"))) OSErr AEInstallEventHandler(u32 c, u32 i, AEEventHandlerUPP fn, SRefCon ref, Boolean sys)
{
	OSErr r = noErr; if (!fn) return paramErr;
	lock(); ev_t *e = find_ev(c, i, sys);
	if (!e) { if (nev == NEV) r = memFullErr; else { e = &evs[nev++]; e->cls = c; e->id = i; e->sys = sys; } }
	if (e) { e->fn = fn; e->ref = ref; }
	unlock(); return r;
}
__attribute__((visibility("default"))) OSErr AERemoveEventHandler(u32 c, u32 i, AEEventHandlerUPP fn, Boolean sys)
{
	OSErr r = errAEHandlerNotFound; lock(); ev_t *e = find_ev(c, i, sys);
	if (e) { if (!fn || e->fn == fn) *e = evs[--nev]; r = noErr; }
	unlock(); return r;
}
__attribute__((visibility("default"))) OSErr AEGetEventHandler(u32 c, u32 i, AEEventHandlerUPP *fn, SRefCon *ref, Boolean sys)
{
	OSErr r = errAEHandlerNotFound; lock(); ev_t *e = find_ev(c, i, sys);
	if (e) { if (fn) *fn = e->fn; if (ref) *ref = e->ref; r = noErr; }
	unlock(); return r;
}
__attribute__((visibility("default"))) OSErr AEInstallSpecialHandler(u32 key, AEEventHandlerUPP fn, Boolean sys)
{
	OSErr r = noErr; if (!fn) return paramErr;
	lock(); sp_t *e = find_sp(key, sys);
	if (!e) { if (nsp == NSP) r = memFullErr; else { e = &sps[nsp++]; e->key = key; e->sys = sys; } }
	if (e) e->fn = fn;
	unlock(); return r;
}
__attribute__((visibility("default"))) OSErr AERemoveSpecialHandler(u32 key, AEEventHandlerUPP fn, Boolean sys)
{
	OSErr r = errAEHandlerNotFound; lock(); sp_t *e = find_sp(key, sys);
	if (e) { if (!fn || e->fn == fn) *e = sps[--nsp]; r = noErr; }
	unlock(); return r;
}
__attribute__((visibility("default"))) OSErr AEGetSpecialHandler(u32 key, AEEventHandlerUPP *fn, Boolean sys)
{
	OSErr r = errAEHandlerNotFound; lock(); sp_t *e = find_sp(key, sys);
	if (e) { if (fn) *fn = e->fn; r = noErr; }
	if (r && fn) *fn = 0;
	unlock(); return r;
}
