// SPDX-License-Identifier: GPL-3.0-only
// The Process Manager functions of the stub library HIServices that the menu commands of HIToolbox (Hide, Hide Others, Show All) call. There is one process here, ours:
// its serial number is {0, pid}, and kCurrentProcess (2) means it too; kNoProcess (0) starts an enumeration. GetNextProcess after ours is procNotFound (-600), never an
// invented second process. ShowHideProcess cannot hide anything (no window system to ask) and says so with paramErr (-50), never noErr.
typedef short OSErr; typedef unsigned int u32; typedef unsigned char Boolean;
typedef struct { u32 high, low; } PSN;
extern int getpid(void);
enum { kNoProcess = 0, kCurrentProcess = 2 };
static int is_ours(const PSN *p) { return p && p->high == 0 && (p->low == kCurrentProcess || p->low == (u32)getpid()); }
__attribute__((visibility("default"))) OSErr GetCurrentProcess(PSN *p) { if (!p) return -50; p->high = 0; p->low = (u32)getpid(); return 0; }
__attribute__((visibility("default"))) OSErr GetNextProcess(PSN *p)
{
	if (!p) return -50;
	if (p->high == 0 && p->low == kNoProcess) { p->low = (u32)getpid(); return 0; }
	return -600; // after ours (or after a number that is not ours): no more
}
__attribute__((visibility("default"))) OSErr SameProcess(const PSN *a, const PSN *b, Boolean *same)
{
	if (!a || !b || !same) return -50;
	*same = (a->high == b->high && a->low == b->low) || (is_ours(a) && is_ours(b)); return 0;
}
__attribute__((visibility("default"))) Boolean IsProcessVisible(const PSN *p) { return is_ours(p); }
__attribute__((visibility("default"))) OSErr ShowHideProcess(const PSN *p, Boolean visible) { (void)p; (void)visible; return -50; }
