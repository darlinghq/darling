/* SPDX-License-Identifier: GPL-3.0-only */
/* The 68k run loop (classic_run.c) on the real engine: hand-encoded 68k routines run from the entry point of an image of the
   classic image builder, and each case checks how the run ends (the status classic_run returns and what it says on its error
   stream) and what the routine left behind. The cases are run for a 68000 (24-bit addresses, the 68000's exception frames) and
   a 68030. The Toolbox side is the mock Carbon of this file, behind the generated glue: SysBeep stands in for a Toolbox function
   that calls a 68k routine back (classic_glue_env.call68k), the way a thunk of classic_callback.c does.

   Sources: Inside Macintosh: Processes, Segment Manager (ch. 7: the entry point returns to the Segment Loader, which exits;
   _ExitToShell), Operating System Utilities, Trap Manager (the A-line instruction, the dispatcher) and the 68000 Family
   Programmer's Reference Manual (STOP, MOVE from SR, the exception stack frames). */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <pthread.h>
#include <spawn.h>
#include <sys/mman.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

#include "classic_engine_test.h"
#include "classic_gestalt.h"
#include "classic_glue.h"
#include "classic_launch.h"
#include "classic_mm.h"
#include "classic_run.h"
#include "classic_vbl.h"
#include "classic_callable.h"
#include "classic_callback.h"
#include "classic_tmgr.h"
#include "classic_notify.h"
#include <sys/wait.h>
#include "events_mock.h"

#define APP(s) (REGS(s) + 0x1000)
#define CB_A(s) (APP(s) + 0x100)
#define CB_B(s) (APP(s) + 0x180)
#define OUT(s) (REGS(s) + 0x800)

struct sc {
	struct eng e;
	struct classic_launch l;
	struct classic_mem mem;
	struct classic_seg seg;  /* CODE 3, whose code is the work region from APP */
	char *msg;
	size_t msglen;
	int failed_before;
};

static struct sc *current;
extern int classic_test_depth;
/* classic_test_depth at the last SysBeep of each number */
static int beep_depth[32];
static unsigned beeps;
static uint32_t cb_a_result, cb_b_result;
static const char *cb_why;

static int16_t c_mem_error(void *ctx) { (void)ctx; return 0; }
static void c_set_err(void *ctx, int16_t e) { (void)ctx; (void)e; }
static int16_t c_cur_res_file(void *ctx) { (void)ctx; return 0; }
static void c_use_res_file(void *ctx, int16_t r) { (void)ctx; (void)r; }
static int c_res_load(void *ctx) { (void)ctx; return 1; }
static void c_set_res_load(void *ctx, int l) { (void)ctx; (void)l; }

static const struct classic_carbon mock_carbon = {
	.mem_error = c_mem_error, .set_mem_error = c_set_err, .res_error = c_mem_error, .set_res_error = c_set_err,
	.cur_res_file = c_cur_res_file, .use_res_file = c_use_res_file, .res_load = c_res_load, .set_res_load = c_set_res_load,
};

/* The one function the cases need from the application's own side of the process: LaunchCFMApp's classic_glue_import finds Darling's
   functions by name, and the cases serve only traps whose functions are linked in. */
static struct {
	unsigned register_calls, background_calls;
	void *window;
	int16_t brush;
	unsigned char update;
	int32_t status;  /* what both answer */
} appearance;

/* The engine lock: Darling's function runs without it (host_leave) so that a thread that Darling waits for can call a 68k routine back. While one of the
   mocks runs, a thread of its own calls the routine at CB_B (result = parameter + 1) through env.call68k; it can only finish if the engine thread let go
   of the lock, so a mock that waits for it in vain (3 seconds) says the lock was held. The thread is detached: a call that is still waiting then
   ends with the process. */
static struct {
	int armed;
	unsigned calls, finished;
	uint32_t arg, result;
	volatile int done;
} lock_probe;

static void *lock_probe_thread(void *p)
{
	struct classic_launch *l = &current->l;

	(void)p;
	if (l->env.call68k(l->env.call_ctx, CB_B(current), 0xA0, &lock_probe.arg, NULL, 0, &lock_probe.result) == NULL)
		lock_probe.done = 1;
	return NULL;
}

static void *work_thread(void *p)
{
	uint32_t arg = 0, result = 0;
	struct classic_launch *l = &current->l;

	(void)p;
	cb_why = l->env.call68k(l->env.call_ctx, CB_B(current), 0, &arg, NULL, 0, &result);
	return NULL;
}

static void run_lock_probe(void)
{
	pthread_t th;
	unsigned i;

	if (!lock_probe.armed)
		return;
	lock_probe.calls++;
	lock_probe.arg = 41;
	lock_probe.result = 0;
	lock_probe.done = 0;
	if (pthread_create(&th, NULL, lock_probe_thread, NULL) != 0)
		return;
	pthread_detach(th);
	for (i = 0; i < 300 && !lock_probe.done; i++)
		usleep(10000);
	if (lock_probe.done && lock_probe.result == 42)
		lock_probe.finished++;
}

static int32_t mock_register_appearance_client(void)
{
	appearance.register_calls++;
	run_lock_probe();
	return appearance.status;
}

static int32_t mock_set_theme_window_background(void *window, int16_t brush, unsigned char update)
{
	appearance.background_calls++;
	appearance.window = window;
	appearance.brush = brush;
	appearance.update = update;
	run_lock_probe();
	return appearance.status;
}

/* One routine of each shape that needs no region or callback: narrow signed and Boolean parameters with a Boolean result (IsThemeInColor), an
   out pointer the function writes (GetThemeMenuBarHeight) and a pointer to a record with a Boolean (DrawThemeFocusRect). Each notes what the
   mirror and the engine lock had done by the time it ran. */
static struct {
	int16_t depth, top, left, bottom, right;
	unsigned char color, focus;
	unsigned calls, before, after;
	int before_at_call, after_at_call;
} shapes;

static void note_call(void)
{
	shapes.calls++;
	shapes.before_at_call = (int)shapes.before;
	shapes.after_at_call = (int)shapes.after;
	run_lock_probe();
}

static unsigned char mock_is_theme_in_color(int16_t depth, unsigned char color)
{
	note_call();
	shapes.depth = depth;
	shapes.color = color;
	return depth < 0 && color;  /* true only when the narrow parameter was sign-extended */
}

static int32_t mock_get_theme_menu_bar_height(void *out)
{
	note_call();
	classic_put16(out, 22);
	return 0;
}

static int32_t mock_draw_theme_focus_rect(const void *rect, unsigned char focus)
{
	const uint8_t *r = rect;

	note_call();
	shapes.top = (int16_t)classic_get16(r), shapes.left = (int16_t)classic_get16(r + 2);
	shapes.bottom = (int16_t)classic_get16(r + 4), shapes.right = (int16_t)classic_get16(r + 6);
	shapes.focus = focus;
	return -30560;
}

/* The four routines of the region and callback shapes (GUESS C125, C131): what the native side was handed, and, for the two that draw through a
   program's routine, a call of that routine the way Darling does (its own copy of the rectangle, depth 8, a color device, the program's data). */
static struct {
	unsigned calls, called_back;
	int observe_only;  /* record the procedure pointer and do not call it: a thunk bound for a NIL one has no routine behind it */
	const void *bar_or_menu, *rect;
	uint16_t state, type;
	uint32_t attributes, data;
	int16_t top, bottom;
	void *proc;
	unsigned char focus;
	int16_t bbox[4];
	uint8_t native_rect[8];
} cbk;

static void call_proc(void *proc, const void *rect, uint32_t data)
{
	cbk.proc = proc;
	if (proc == NULL || (uintptr_t)proc == 0xFFFFFFFFu || cbk.observe_only)
		return;
	memcpy(cbk.native_rect, rect, sizeof cbk.native_rect);
	((void (*)(const void *, int16_t, unsigned char, int32_t))proc)(cbk.native_rect, 8, 1, (int32_t)data);
	cbk.called_back++;
}

static int32_t mock_draw_theme_menu_title(const void *bar, const void *title, uint16_t state, uint32_t attributes, void *proc, uint32_t data)
{
	cbk.calls++, cbk.bar_or_menu = bar, cbk.rect = title, cbk.state = state, cbk.attributes = attributes, cbk.data = data;
	call_proc(proc, title, data);
	return 0;
}

static int32_t mock_draw_theme_menu_item(const void *menu, const void *item, int16_t top, int16_t bottom, uint16_t state, uint16_t type, void *proc,
	uint32_t data)
{
	cbk.calls++, cbk.bar_or_menu = menu, cbk.rect = item, cbk.top = top, cbk.bottom = bottom, cbk.state = state, cbk.type = type, cbk.data = data;
	call_proc(proc, item, data);
	return 0;
}

/* a region handle is read and written in place: the program's master pointer is the one the native side follows */
static int32_t mock_draw_theme_focus_region(void *handle, unsigned char focus)
{
	const uint8_t *rgn = eng_host(current, classic_get32(handle));
	unsigned i;

	cbk.calls++, cbk.focus = focus;
	for (i = 0; i < 4; i++)
		cbk.bbox[i] = (int16_t)classic_get16(rgn + 2 + 2 * i);
	return 0;
}

static int32_t mock_get_theme_menu_background_region(const void *menu_rect, uint16_t type, void *handle)
{
	uint8_t *rgn = eng_host(current, classic_get32(handle));

	cbk.calls++, cbk.type = type;
	memcpy(rgn + 2, menu_rect, 8);
	return 0;
}

/* Darling's NavDisposeReply, which classic_nav.c calls with a Darling-sized reply built from the guest's: it notes the selection descriptor it was
   given (the guest's 8 bytes at offset 6) and answers an error of its own. */
static struct { unsigned calls; uint32_t type, handle; } nav_dispose;

static int16_t mock_nav_dispose_reply(void *reply)
{
	note_call();
	nav_dispose.calls++;
	nav_dispose.type = classic_get32((uint8_t *)reply + 6);
	nav_dispose.handle = classic_get32((uint8_t *)reply + 10);
	return -128;  /* userCanceledErr: any nonzero answer that is not the stale one of a Pascal result space */
}

static uint64_t mock_microsecond_count;

static void mock_microseconds(uint64_t *out)
{
	*out = mock_microsecond_count;
	mock_microsecond_count += 0x100000001ull;
}

void (*classic_glue_import(const char *name))(void)
{
	if (strcmp(name, "Microseconds") == 0)
		return (void (*)(void))mock_microseconds;
	if (strcmp(name, "DrawThemeMenuTitle") == 0)
		return (void (*)(void))mock_draw_theme_menu_title;
	if (strcmp(name, "DrawThemeMenuItem") == 0)
		return (void (*)(void))mock_draw_theme_menu_item;
	if (strcmp(name, "DrawThemeFocusRegion") == 0)
		return (void (*)(void))mock_draw_theme_focus_region;
	if (strcmp(name, "GetThemeMenuBackgroundRegion") == 0)
		return (void (*)(void))mock_get_theme_menu_background_region;
	if (strcmp(name, "IsThemeInColor") == 0)
		return (void (*)(void))mock_is_theme_in_color;
	if (strcmp(name, "GetThemeMenuBarHeight") == 0)
		return (void (*)(void))mock_get_theme_menu_bar_height;
	if (strcmp(name, "DrawThemeFocusRect") == 0)
		return (void (*)(void))mock_draw_theme_focus_rect;
	if (strcmp(name, "NavDisposeReply") == 0)
		return (void (*)(void))mock_nav_dispose_reply;
	if (strcmp(name, "RegisterAppearanceClient") == 0)
		return (void (*)(void))mock_register_appearance_client;
	if (strcmp(name, "SetThemeWindowBackground") == 0)
		return (void (*)(void))mock_set_theme_window_background;
	return NULL;
}

/* The Time Manager (plan task T3). Darling's InsTime, PrimeTime and RmvTime are faked as Timer.cpp's are on a record in big-endian memory (the
   active flag is bit 15 of qType, PrimeTime sets it, RmvTime of an active task clears it and leaves -4500 in tmCount); a thread plays the
   service thread: it clears the flag, asks the hook for the native function of tmAddr and calls it with the record (Timer.cpp:112-117). */
enum { TM_QTYPE = 4, TM_ADDR = 6, TM_COUNT = 10, TM_ACTIVE = 0x8000, TM_TRAILER = 22 };
static struct { unsigned ins, xins, prime, rmv; int queued; } tmfake;
static struct { void *ctx; void *(*callable)(void *ctx, void *proc); } tmhook;
static struct { uint32_t rec, done_at; volatile int finished; pthread_t th; } tmfire;

void _MixedModeSetCallableHook(const void *hook) { memcpy(&tmhook, hook, sizeof tmhook); }

void InsTime(void *task) { (void)task; tmfake.ins++; }

void InsXTime(void *task)
{
	tmfake.xins++;
	classic_put16((uint8_t *)task + TM_QTYPE, classic_get16((uint8_t *)task + TM_QTYPE) | 0x4000);
}

void PrimeTime(void *task, long count)
{
	uint8_t *t = task;

	tmfake.prime++;
	if (classic_get16(t + TM_QTYPE) & TM_ACTIVE)  /* Timer.cpp: a task that looks active is left alone */
		return;
	tmfake.queued = 1;
	classic_put16(t + TM_QTYPE, classic_get16(t + TM_QTYPE) | TM_ACTIVE);
	classic_put32(t + TM_COUNT, (uint32_t)count);
}

void RmvTime(void *task)
{
	uint8_t *t = task;

	tmfake.rmv++;
	if (classic_get16(t + TM_QTYPE) & TM_ACTIVE) {
		classic_put16(t + TM_QTYPE, classic_get16(t + TM_QTYPE) & ~TM_ACTIVE);
		classic_put32(t + TM_COUNT, (uint32_t)-4500);
		tmfake.queued = 0;
	}
}

static void *fire_thread(void *p)
{
	uint8_t *t = eng_host(current, tmfire.rec);
	void *native = tmhook.callable(tmhook.ctx, (void *)(uintptr_t)classic_get32(t + TM_ADDR));

	(void)p;
	if (!tmfake.queued) {  /* nothing was queued: nothing fires */
		tmfire.finished = 1;
		return NULL;
	}
	classic_put16(t + TM_QTYPE, classic_get16(t + TM_QTYPE) & ~TM_ACTIVE);
	((void (*)(void *))native)(t);
	if (tmfire.done_at != 0)
		classic_put32(eng_host(current, tmfire.done_at), 1);
	tmfire.finished = 1;
	return NULL;
}

/* The Notification Manager (plan task T5): Darling's NMInstall and NMRemove faked as NotificationManager.c's are (qType 8 or -299, a request
   queued once, qErr for one that is not queued), and the timer function of its notice: the response is called through the hook, -1 removes. */
enum { NM_QTYPE = 4, NM_MARK = 14, NM_RESP = 28, NM_REFCON = 32 };
static struct { uint8_t *queue[4]; unsigned n, most; } nmfake;

static int nm_find(void *r)
{
	unsigned i;

	for (i = 0; i < nmfake.n; i++)
		if (nmfake.queue[i] == r)
			return (int)i;
	return -1;
}

int16_t NMRemove(void *r)
{
	int i = nm_find(r);

	if (classic_get16((uint8_t *)r + NM_QTYPE) != 8)
		return -299;
	if (i < 0)
		return -1;
	nmfake.queue[i] = nmfake.queue[--nmfake.n];
	return 0;
}

int16_t NMInstall(void *r)
{
	if (classic_get16((uint8_t *)r + NM_QTYPE) != 8)
		return -299;
	if (nm_find(r) < 0)
		nmfake.queue[nmfake.n++] = r;
	if (nmfake.n > nmfake.most)
		nmfake.most = nmfake.n;
	return 0;
}

static void nm_notify(void)  /* the request in the queue, as Darling's timer function gives it */
{
	uint8_t *r = nmfake.n != 0 ? nmfake.queue[0] : NULL;
	uint32_t resp = r != NULL ? classic_get32(r + NM_RESP) : 0;

	if (resp == 0xFFFFFFFFu)
		(void)NMRemove(r);
	else if (resp != 0)
		((void (*)(void *))tmhook.callable(tmhook.ctx, (void *)(uintptr_t)resp))(r);
}

/* Interrupt-level entry (plan task T1). SysBeep(9) is the point where the application is inside a trap with the engine lock let go of: the
   first call starts a thread that calls irq.proc through env.call68k_irq (the second, made by that routine itself, starts irq.proc2), and for
   the first, optionally, one that calls irq.proc through the plain env.call68k. The mock waits 100 ms and notes what had finished by then.
   SysBeep(10) runs the 68k routine irq.nested through env.call68k (a callback), nested in the trap. */
#define IRQ_PROC_INFO 0x9802u   /* a register-based routine with the task in A0, as classic_vbl.c uses */
static struct {
	uint32_t proc, proc2, nested, plain_proc, plain_arg, flag_at;   /* flag_at: a word that go sets, for an application that waits for the answer */
	int cancel;
	unsigned traps;
	volatile int started[2], done[2], plain_done;
	int in_trap[2], plain_in_trap, positive[2];   /* positive: the task is expected to finish inside the trap, so the mock waits for it */
	const char *why[2];
	pthread_t th[2], plain_th;
} irq;

/* 100 ms, and for something that must happen, up to 3 s more until flag is set; what flag is then */
static int waited(volatile int *flag, int must)
{
	unsigned i;

	usleep(100000);
	for (i = 0; must && i < 290 && !*flag; i++)
		usleep(10000);
	return *flag;
}

static int irq_go(void *ctx)
{
	(void)ctx;
	if (irq.flag_at != 0)
		wr32(current, irq.flag_at, 1);
	return !irq.cancel;
}

static void *irq_thread(void *p)
{
	unsigned k = (unsigned)(uintptr_t)p;
	uint32_t arg = k == 0 ? 0x1111u : 0x3333u, result = 0;
	struct classic_launch *l = &current->l;

	irq.started[k] = 1;
	irq.why[k] = l->env.call68k_irq(l->env.call_ctx, k == 0 ? irq.proc : irq.proc2, IRQ_PROC_INFO, &arg, NULL, 0, &result, irq_go, NULL);
	irq.done[k] = 1;
	return NULL;
}

static void *plain_thread(void *p)
{
	uint32_t arg = irq.plain_arg, result = 0;
	struct classic_launch *l = &current->l;

	(void)p;
	l->env.call68k(l->env.call_ctx, irq.plain_proc, IRQ_PROC_INFO, &arg, NULL, 0, &result);
	irq.plain_done = 1;
	return NULL;
}

/* The VBL task of check_vbl_irq: a VBLTask record (qLink 0, qType 4, vblAddr 6, vblCount 10; 14 bytes) and a spare long after it, which its routine
   (put_irq_routine, storing its A0) fills */
static struct { uint32_t task; int16_t err; uint32_t in_trap; } vbl;

static struct { uint32_t at[4]; int yes[4]; } is68k;

/* SysBeep(16) puts a wrapper in front of env.call68k_irq that stays inside for 300 ms, as a VBL tick thread is when the run ends: the run's end must wait
   for it (it must not return, and free the engine, while the thread is inside) */
static const char *(*vbl_real)(void *, uint32_t, uint32_t, const uint32_t *, const struct classic_cb_buf *, unsigned, uint32_t *, int (*)(void *), void *);
static volatile int vbl_in, vbl_done;

static const char *vbl_wrap(void *ctx, uint32_t proc, uint32_t pi, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs, uint32_t *res,
	int (*go)(void *), void *go_ctx)
{
	const char *m;

	if (vbl_in)
		return vbl_real(ctx, proc, pi, args, bufs, nbufs, res, go, go_ctx);
	vbl_in = 1;
	usleep(300000);
	m = vbl_real(ctx, proc, pi, args, bufs, nbufs, res, go, go_ctx);
	vbl_done = 1;
	return m;
}

/* A thread of Darling's (Timer's service thread) that asks for the engine the way classic_tmgr.c does: it holds the environment while it waits to run */
static volatile int gate_done, gate_run_over, gate_late;

static void *gate_thread(void *p)
{
	const struct classic_glue_env *env = classic_callable_enter();
	uint32_t arg = 0x1111u, result = 0;

	(void)p;
	if (env != NULL) {
		(void)env->call68k_irq(env->call_ctx, irq.proc, IRQ_PROC_INFO, &arg, NULL, 0, &result, NULL, NULL);
		usleep(200000);  /* still holding the environment: the run must not be over */
		gate_late = gate_run_over;
		classic_callable_leave();
	}
	gate_done = 1;
	return NULL;
}

/* A thread of the run's that outlives it (the VBL tick thread after VRemove): the keeper calls a routine once in run 1, and ends after run 2 (or
   inside it). Its state is the first foreign one of its run. SysBeep(17) starts it in run 1, SysBeep(18) and (19) are run 2's traps. */
enum { KEEP_WAIT, KEEP_AGAIN, KEEP_EXIT };
static struct {
	volatile int ready, cmd, again_done, joined;
	const char *why1, *why2, *second_why;
	uint32_t out1, out2, second_out, next1, next2;
	pthread_t keeper, second;
} tl;

static void keeper_call(const char **why, uint32_t *out)
{
	const struct classic_glue_env *env = &current->l.env;
	uint32_t arg = 0x1111u, result = 0;

	wr32(current, OUT(current), 0);
	*why = env->call68k_irq(env->call_ctx, irq.proc, IRQ_PROC_INFO, &arg, NULL, 0, &result, NULL, NULL);
	*out = rd32(current, OUT(current));
}

static void *keeper_thread(void *p)
{
	(void)p;
	keeper_call(&tl.why1, &tl.out1);
	tl.ready = 1;
	while (tl.cmd == KEEP_WAIT)
		usleep(1000);
	if (tl.cmd == KEEP_AGAIN) {
		keeper_call(&tl.why2, &tl.out2);
		tl.again_done = 1;
		while (tl.cmd != KEEP_EXIT)
			usleep(1000);
	}
	return NULL;
}

static void *second_thread(void *p)
{
	(void)p;
	keeper_call(&tl.second_why, &tl.second_out);
	return NULL;
}

static void tl_wait(volatile int *flag)
{
	unsigned i;

	for (i = 0; i < 3000 && !*flag; i++)
		usleep(1000);
}

/* SysBeep(20): a thread that holds the environment through the run's end, then calls a routine back through the pointers it took earlier */
static struct {
	volatile int in, done;
	const char *why;
	void *ctx;
	const char *(*call68k)(void *, uint32_t, uint32_t, const uint32_t *, const struct classic_cb_buf *, unsigned, uint32_t *);
	uint32_t proc;
} late;

static void *late_thread(void *p)
{
	const struct classic_glue_env *env = classic_callable_enter();
	uint32_t arg = 0x1111u, result = 0;

	(void)p;
	if (env == NULL)
		return NULL;
	late.in = 1;
	for (;;) {  /* the run is over once the gate refuses: classic_run sets ended and unlocks before it ends the gate */
		const struct classic_glue_env *again = classic_callable_enter();

		if (again == NULL)
			break;
		classic_callable_leave();
		usleep(1000);
	}
	late.why = late.call68k(late.ctx, late.proc, IRQ_PROC_INFO, &arg, NULL, 0, &result);
	late.done = 1;
	classic_callable_leave();
	return NULL;
}

/* SysBeep(21) */
static struct { struct classic_cb_slot slot; } snd;

static void irq_trap(void)
{
	unsigned k = irq.traps++;

	if (k >= 2)
		return;
	if (k == 0 && irq.plain_arg != 0)
		pthread_create(&irq.plain_th, NULL, plain_thread, NULL);
	if (pthread_create(&irq.th[k], NULL, irq_thread, (void *)(uintptr_t)k) != 0)
		return;
	irq.in_trap[k] = waited(&irq.done[k], irq.positive[k]);
	if (k == 0 && irq.plain_arg != 0)
		irq.plain_in_trap = waited(&irq.plain_done, 1);
}

/* SysBeep(7) calls the universal procedure pointer mm.upp the way Carbon does for a callback it was given: with mm.proc_info and mm.args */
static struct {
	uint32_t upp, proc_info, args[2], result;
	const char *why;
} mm;

/* SysBeep(5) runs the routine at CB_A with the parameter 5 on the engine again, which traps SysBeep(6) itself and so runs CB_B: two
   levels of nesting. Any other call is only counted. A Pascal routine with a word parameter and a word result: procInfo 0xA0. */
void SysBeep(int16_t n)
{
	enum { PASCAL_WORD_TO_WORD = 0xA0 };
	uint32_t arg = (uint32_t)(uint16_t)n, *result = n == 5 ? &cb_a_result : &cb_b_result;
	struct classic_launch *l = &current->l;

	beeps++;
	if (n >= 0 && n < 32)
		beep_depth[n] = classic_test_depth;
	if (n == 9)
		irq_trap();
	if (n == 16) {  /* the VBL thread's wrapper, and the task: 100 ms for a tick to reach it */
		vbl_real = l->env.call68k_irq;
		l->env.call68k_irq = vbl_wrap;
		(void)classic_VInstall(vbl.task);
		usleep(100000);
	}
	if (n == 14) {
		pthread_t th;

		gate_done = 0;
		if (pthread_create(&th, NULL, gate_thread, NULL) == 0) {
			pthread_detach(th);
			usleep(100000);
		}
	}
	if (n == 22)  /* halt_scenario: the VBL task that halts the CPU */
		(void)classic_VInstall(vbl.task);
	if (n == 15)
		nm_notify();
	if (n == 13) {  /* the service thread fires the task in tmfire.rec; 100 ms for it to run or to wait */
		tmfire.finished = 0;
		if (pthread_create(&tmfire.th, NULL, fire_thread, NULL) == 0) {
			pthread_detach(tmfire.th);
			usleep(100000);
		}
	}
	if (n == 17) {  /* run 1 of check_tstate_lifetime */
		tl.next1 = current->e.host.next;
		pthread_create(&tl.keeper, NULL, keeper_thread, NULL);
		tl_wait(&tl.ready);
	}
	if (n == 18 || n == 19) {  /* run 2: the keeper ends (18), or calls again (19), and in 18 a thread of run 2 calls */
		tl.next2 = current->e.host.next;
		if (n == 18) {
			tl.cmd = KEEP_EXIT;
			pthread_join(tl.keeper, NULL);
			tl.joined = 1;
			pthread_create(&tl.second, NULL, second_thread, NULL);
			pthread_join(tl.second, NULL);
		} else {
			tl.cmd = KEEP_AGAIN;
			tl_wait(&tl.again_done);
		}
	}
	if (n == 20) {
		late.ctx = l->env.call_ctx;
		late.call68k = l->env.call68k;
		pthread_t t;

		if (pthread_create(&t, NULL, late_thread, NULL) == 0) {
			pthread_detach(t);
			tl_wait(&late.in);
		}
	}
	if (n == 22) {  /* check_program_work: a routine of another thread's, while the trap is served with the lock let go of */
		pthread_t t;

		cb_why = "no thread";
		if (pthread_create(&t, NULL, work_thread, NULL) == 0)
			pthread_join(t, NULL);
	}
	if (n == 21) {  /* a Sound Manager callback: the slot a thunk of the glue holds, with the run's environment as it is during the run */
		static void *const thunks[1] = { (void *)&snd };
		unsigned cursor = 0;

		(void)classic_cb_bind(&snd.slot, thunks, 1, &cursor, &l->env, 0x1000);
	}
	if (n == 12) {  /* what the engine says is the 68k program's memory, asked from the thread that serves the trap (the lock let go of) */
		unsigned i;

		for (i = 0; i < sizeof is68k.at / sizeof is68k.at[0]; i++)
			is68k.yes[i] = l->env.is_68k_address(l->env.call_ctx, is68k.at[i]);
	}
	if (n == 11) {  /* a VBL task whose count is 1 is queued with the application's mask at 7: the next tick would run it */
		vbl.err = classic_VInstall(vbl.task);
		usleep(100000);
		vbl.in_trap = rd32(current, vbl.task - 0x40);   /* OUT: what the routine stores */
	}
	if (n == 10 && l->env.call68k)
		cb_why = l->env.call68k(l->env.call_ctx, irq.nested, PASCAL_WORD_TO_WORD, &arg, NULL, 0, &cb_b_result);
	if (n == 7 && l->env.call68k)
		mm.why = l->env.call68k(l->env.call_ctx, mm.upp, mm.proc_info, mm.args, NULL, 0, &mm.result);
	if ((n == 5 || n == 6) && l->env.call68k)
		cb_why = l->env.call68k(l->env.call_ctx, n == 5 ? CB_A(current) : CB_B(current), PASCAL_WORD_TO_WORD, &arg, NULL, 0, result);
}

/* ModalDialog(filterProc, itemHit) as Carbon would run it: the filter the generated glue bound (cg_ModalDialog -> classic_cb_bind) is a native
   thunk; it is called with a dialog, an event record of 16 bytes and the item number, whose blocks are modal.event and modal.item */
static struct {
	uint8_t *event, *item;
	int called;
	uint8_t result;
} modal;

void ModalDialog(void *filter, void *item)
{
	(void)item;
	modal.called = filter != NULL;
	if (filter != NULL)
		modal.result = ((uint8_t (*)(void *, void *, void *))filter)(eng_host(current, 0x1234), modal.event, modal.item);
}

/* TrackControl(control, point, actionProc) as Carbon runs it: the action procedure the generated glue bound is a native thunk, called once
   for each of ten part codes (more than the nesting limit, so that a depth that is not given back shows) */
static struct { int called; int16_t result; } track;

int16_t TrackControl(void *control, uint32_t point, void *action)
{
	int16_t part;

	(void)point;
	track.called = action != NULL;
	for (part = 0; part < 10 && action != NULL; part++)
		((void (*)(void *, int16_t))action)(control, part);
	return track.result;
}

static void teardown(struct sc *s)
{
	if (failures != s->failed_before && s->msg)
		printf("  the run said: %s", s->msg);
	free(s->msg);
	eng_release(s);
	memset(s, 0, sizeof *s);
	current = NULL;
}

static int setup(struct sc *s, enum classic_model model)
{
	static struct fx x;
	struct classic_host h = { .ctx = &s->e.host, .map = real_map, .warn = real_warn };
	struct classic_error err;

	memset(s, 0, sizeof *s);
	s->e.host.next = 0x00800000u;
	fx_init(&x);
	x.opt.model = model;
	x.opt.stack_size = 64 * KB;
	if (classic_build_image(&h, &x.opt, &s->e.img, &err) != CLASSIC_OK || !real_map(&s->e.host, WORK_SIZE, &s->e.work, &s->e.w)) {
		printf("FAIL: build for %d: %s\n", (int)model, err.message);
		failures++;
		return 0;
	}
	s->failed_before = failures;
	s->seg = (struct classic_seg){ .id = 3, .loaded = 1, .address = APP(s) - 4, .length = 0x1000 };
	s->l.seg.segs = &s->seg;
	s->l.seg.nsegs = 1;
	s->l.model = model;
	s->l.img = s->e.img;
	s->l.create_engine = eng_engine;
	s->l.env = (struct classic_glue_env){ .base = eng_base(&s->e), .lowmem = s->e.img.lowmem.address };
	CHECK("the low-memory accessors bind", classic_lm_bind(&s->l.lm, s->e.img.lowmem.host, &err) == CLASSIC_OK);
	classic_mirror_init(&s->l.mirror, &mock_carbon, &s->l.lm, &s->mem);
	current = s;
	return 1;
}

static const char *fake_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	(void)ctx; (void)proc; (void)proc_info; (void)args; (void)bufs; (void)nbufs; (void)result;
	return "not an engine";
}

/* A scenario of a process of its own sets this: what the run says goes to it (stderr) and not to s->msg, which stays empty, for a run that ends
   with exit() before the memory stream could be read */
static FILE *run_err;

/* Runs the routine at `pc` to its end and returns classic_run's status; what it said is in s->msg. */
static int run_at(struct sc *s, uint32_t pc)
{
	struct classic_host h = { .ctx = &s->e.host, .map = real_map, .warn = real_warn };
	FILE *f = run_err != NULL ? run_err : open_memstream(&s->msg, &s->msglen);
	int rc;

	s->l.img.pc = pc;
	rc = classic_run(&s->l, &h, "app", f);
	if (f != run_err)
		fclose(f);
	return rc;
}

static int said(const struct sc *s, const char *what)
{
	return s->msg != NULL && strstr(s->msg, what) != NULL;
}

static const struct classic_stub *stub_where(const struct sc *s, int (*pred)(const struct classic_stub *))
{
	uint32_t i;

	for (i = 1; i < s->e.img.nstubs; i++)
		if (pred(&s->e.img.stubs[i]))
			return &s->e.img.stubs[i];
	return NULL;
}

static int is_todo_os(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_OS && st->name != NULL && st->status != CLASSIC_STATUS_CLASSIC && st->status != CLASSIC_STATUS_DARLING;
}

static int is_todo_toolbox(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_TOOLBOX && (st->status == CLASSIC_STATUS_TODO || st->status == CLASSIC_STATUS_UNMAPPED) && st->name != NULL;
}

/* The routine offset after "(CODE 3:0x" in what the run said, -1 if there is none */
static int reported_offset(const struct sc *s)
{
	const char *p = s->msg != NULL ? strstr(s->msg, "(CODE 3:0x") : NULL;
	unsigned off;

	return p != NULL && sscanf(p, "(CODE 3:0x%x)", &off) == 1 ? (int)off : -1;
}

extern int classic_test_goodbyes;
extern uint32_t classic_test_insns;
extern unsigned classic_test_worked;

/* DARLING_CLASSIC_IDLE_TRACE (classic_idle_trace.h): the run counts the traps it serves and prints them when it ends */
static void check_idle_trace(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160], got[4096];
	int fd, real_stderr, rc;
	ssize_t n;

	if (setup(&s, model)) {
		/* twice: SUBQ.L #4,SP; _TickCount; ADDQ.L #4,SP; then RTS */
		PUT(&s, APP(&s), 0x598F, 0xA975, 0x588F, 0x598F, 0xA975, 0x588F, 0x4E75);
		setenv("DARLING_CLASSIC_IDLE_TRACE", "1", 1);
		fflush(stderr);
		{
			FILE *tf = tmpfile();  /* memfd_create is Linux only */

			fd = tf != NULL ? dup(fileno(tf)) : -1;
			if (tf != NULL)
				fclose(tf);
		}
		real_stderr = dup(2);
		dup2(fd, 2);
		rc = run_at(&s, APP(&s));
		dup2(real_stderr, 2);
		close(real_stderr);
		unsetenv("DARLING_CLASSIC_IDLE_TRACE");
		n = pread(fd, got, sizeof got - 1, 0);
		got[n > 0 ? n : 0] = 0;
		close(fd);
		snprintf(what, sizeof what, "%s: the idle trace of a run counts its traps and the gap between them", label);
		/* one gap between the two traps, in whatever bucket the host's speed puts it */
		const char *gaps = strstr(got, "gap-us");
		unsigned total = 0;

		for (const char *p = gaps; p != NULL && (p = strpbrk(p, "=\n")) != NULL && *p == '='; p++)
			total += (unsigned)strtoul(p + 1, NULL, 10);
		CHECK(what, rc == 0 && strstr(got, " TickCount=2 ") != NULL && total == 1);
	}
	teardown(&s);
}

static void put_descriptor(struct sc *s, uint32_t at, uint32_t proc_info, uint32_t proc);

/* The run of the routine at APP, and what the run loop told of the application's work (classic_windows.h) */
static int work_of(struct sc *s)
{
	classic_test_insns = 0;
	classic_test_worked = 0;
	return run_at(s, APP(s));
}

/* The traps that a program which waits for something calls too (trap-status.tsv idle=neutral), and no other */
static void check_neutral_traps(void)
{
	static const char asks[] = " TickCount Random SystemTask GetPort SetPort GlobalToLocal LocalToGlobal PtInRect EqualPt FrontWindow FindWindow"
		" GetNextEvent EventAvail WaitNextEvent Button StillDown WaitMouseUp GetMouse GetKeys GetOSEvent OSEventAvail ";
	unsigned neutral = 0, wrong = 0;
	char name[64];
	size_t i;

	for (i = 0; i < classic_glue_count; i++) {
		snprintf(name, sizeof name, " %s ", classic_glue_table[i].name);
		neutral += classic_glue_table[i].idle_neutral;
		wrong += classic_glue_table[i].idle_neutral != (strstr(asks, name) != NULL);
	}
	CHECK("the traps that only ask are marked so", neutral == 21 && wrong == 0);
}

static void check_program_work(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];
	uint32_t desc;

	if (setup(&s, model)) {
		/* MOVE.W #9999,D0; DBRA D0,self; SUBQ.L #4,SP; _TickCount; ADDQ.L #4,SP; RTS */
		PUT(&s, APP(&s), 0x303C, 9999, 0x51C8, 0xFFFE, 0x598F, 0xA975, 0x588F, 0x4E75);
		snprintf(what, sizeof what, "%s: the instructions are told, and TickCount is no work", label);
		CHECK(what, work_of(&s) == 0 && classic_test_insns >= 10000 && classic_test_insns < 11000 && classic_test_worked == 0);
	}
	teardown(&s);
	if (setup(&s, model)) {
		/* MOVEA.L #OUT,A0; MOVEQ #-1,D0; _GetOSEvent; RTS */
		PUT(&s, APP(&s), 0x207C, HI(OUT(&s)), LO(OUT(&s)), 0x70FF, 0xA031, 0x4E75);
		snprintf(what, sizeof what, "%s: an OS trap that only asks is no work", label);
		CHECK(what, work_of(&s) == 0 && classic_test_worked == 0);
	}
	teardown(&s);
	if (setup(&s, model)) {
		/* _InitAllPacks, served without the glue; _SysBeep(23), which the mock ignores, by it; RTS */
		PUT(&s, APP(&s), 0xA9E6, 0x3F3C, 23, 0xA9C8, 0x4E75);
		snprintf(what, sizeof what, "%s: every other trap is work", label);
		CHECK(what, work_of(&s) == 0 && classic_test_worked == 2);
	}
	teardown(&s);
	if (setup(&s, model)) {
		desc = APP(&s) + 0x200;
		put_descriptor(&s, desc, 0, CB_A(&s));
		PUT(&s, CB_A(&s), 0x4E75);
		PUT(&s, APP(&s), 0x4EB9, HI(desc), LO(desc), 0x4E75);  /* JSR to the descriptor; RTS */
		snprintf(what, sizeof what, "%s: a mode switch is work", label);
		CHECK(what, work_of(&s) == 0 && classic_test_worked == 1);
	}
	teardown(&s);
	if (setup(&s, model)) {
		/* _SysBeep(22) has another thread run CB_B: MOVE.W #59999,D0; DBRA D0,self; _InitAllPacks; RTS */
		PUT(&s, APP(&s), 0x3F3C, 22, 0xA9C8, 0x4E75);
		PUT(&s, CB_B(&s), 0x303C, 59999, 0x51C8, 0xFFFE, 0xA9E6, 0x4E75);
		snprintf(what, sizeof what, "%s: what another thread runs is not the application's work", label);
		CHECK(what, work_of(&s) == 0 && classic_test_insns < 10000 && classic_test_worked == 1 && cb_why == NULL);
	}
	teardown(&s);
}

/* A program that computes in compiled code is told to the Classic layer like an interpreted one */
static void check_compiled_work(void)
{
	static const char *const modes[] = { "0", NULL, "1", "eager" };
	static struct sc s;
	const char *env = getenv("DARLING_M68K_JIT");
	char *was = env ? strdup(env) : NULL;
	char what[160];
	uint32_t interpreted = 0;
	int i;

	for (i = 0; i < 4; i++) {
		if (modes[i])
			setenv("DARLING_M68K_JIT", modes[i], 1);
		else
			unsetenv("DARLING_M68K_JIT");
		if (setup(&s, CLASSIC_MODEL_68030)) {
			/* MOVE.W #59999,D0; DBRA D0,self; RTS */
			PUT(&s, APP(&s), 0x303C, 59999, 0x51C8, 0xFFFE, 0x4E75);
			int ran = work_of(&s) == 0;
			if (i == 0)
				interpreted = classic_test_insns;
			snprintf(what, sizeof what, "JIT %s: the instructions are told as when interpreted", modes[i] ? modes[i] : "unset");
			CHECK(what, ran && classic_test_insns == interpreted && classic_test_insns >= 60000);
		}
		teardown(&s);
	}
	if (was)
		setenv("DARLING_M68K_JIT", was, 1);
	else
		unsetenv("DARLING_M68K_JIT");
	free(was);
}

/* The run loop tells classic_windows.c how deep the application's thread is on the engine */
static void check_program_depth(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];

	if (setup(&s, model)) {
		/* _SysBeep(5), which runs CB_A, which traps _SysBeep(6), which runs CB_B; then _SysBeep(22), which has another thread run CB_B */
		PUT(&s, APP(&s), 0x3F3C, 5, 0xA9C8, 0x3F3C, 22, 0xA9C8, 0x4E75);
		PUT(&s, CB_A(&s), 0x3F3C, 6, 0xA9C8, 0x205F, 0x544F, 0x4257, 0x4ED0);  /* a Pascal routine of one word */
		PUT(&s, CB_B(&s), 0x3F3C, 23, 0xA9C8, 0x205F, 0x544F, 0x4257, 0x4ED0);
		memset(beep_depth, -1, sizeof beep_depth);
		classic_test_depth = 0;
		snprintf(what, sizeof what, "%s: a callback is one level deeper, another thread is none", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && beep_depth[5] == 1 && beep_depth[6] == 2 && beep_depth[23] == 1
			&& classic_test_depth == 0);
	}
	teardown(&s);
}

static void check_model(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];
	const struct classic_stub *todo;
	uint32_t at;
	char want[64];

	/* a return from the entry point is an exit */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x4E75);
		snprintf(what, sizeof what, "%s: RTS from the entry point exits with status 0 and says nothing", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0);
	}
	teardown(&s);

	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0xA9F4);
		snprintf(what, sizeof what, "%s: _ExitToShell exits with status 0", label);
		classic_test_goodbyes = 0;
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0);
		snprintf(what, sizeof what, "%s: the quit tells the desk accessories goodBye once", label);
		CHECK(what, classic_test_goodbyes == 1);
	}
	teardown(&s);

	/* the selector functions registered while the engine ran hold the engine's frame: classic_run forgets them when it ends */
	if (setup(&s, model)) {
		struct classic_glue_env genv = { .call68k = fake_call68k };
		int32_t resp = 5;

		PUT(&s, APP(&s), 0x4E75);
		classic_gestalt_init(CLASSIC_KIND_CODE, model);
		classic_gestalt_new(&genv, 0x74657374u, 0x5000, 0x3E0);
		snprintf(what, sizeof what, "%s: classic_run forgets the registered selector functions when it ends", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && ClassicGestalt(0x74657374, &resp) == -5551 && resp == 0);
	}
	teardown(&s);

	/* the registers the 68k starts with: supervisor mode, condition codes clear (plan section 3) */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x40C0, 0x33C0, HI(OUT(&s)), LO(OUT(&s)), 0x4E75);  /* MOVE SR,D0; MOVE.W D0,OUT; RTS */
		snprintf(what, sizeof what, "%s: the application starts in supervisor mode with SR 0x2000", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd16(&s, OUT(&s)) == 0x2000);
	}
	teardown(&s);

	/* POLL: after the instruction budget the keyboard state is read into the KeyMap global (0x174), which ends the loop */
	if (setup(&s, model)) {
		memset(&ev, 0, sizeof ev);
		ev.keys_down[0] = 1;
		PUT(&s, APP(&s), 0x4AB8, 0x0174, 0x67FA, 0x4E75);  /* loop: TST.L (KeyMap).W; BEQ loop; RTS */
		snprintf(what, sizeof what, "%s: a run that exhausts its budget refreshes KeyMap and goes on", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && ev.n > 0 && ev.log[0] == EV_GETKEYS);
	}
	teardown(&s);

	/* HALT: STOP with nothing to wake it */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x4E72, 0x2000);  /* STOP #0x2000 */
		snprintf(what, sizeof what, "%s: STOP ends the run with a report", label);
		CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "STOP with nothing to wake it")
			&& said(&s, "(CODE 3:0x0004)"));
	}
	teardown(&s);

	/* FAULT: a read of memory that is not mapped */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x3039, 0x00F8, 0x0000);  /* MOVE.W (0x00F80000).L,D0 */
		snprintf(what, sizeof what, "%s: a memory fault ends the run with its address, size and direction", label);
		CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "memory fault accessing 0x00f80000 (read, 2 bytes)")
			&& said(&s, "(CODE 3:0x0000)"));
	}
	teardown(&s);

	/* the same fault outside any loaded segment gives the raw address */
	if (setup(&s, model)) {
		s.l.seg.nsegs = 0;
		PUT(&s, APP(&s), 0x3039, 0x00F8, 0x0000);
		snprintf(what, sizeof what, "%s: a fault outside every loaded segment reports the address only", label);
		snprintf(want, sizeof want, "at pc 0x%08x\n", APP(&s));
		CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, want) && !said(&s, "CODE"));
	}
	teardown(&s);

	/* _Microseconds: the 64-bit count in A0 (high) and D0 (low), as the Time Manager's inline code reads it; two calls give two counts */
	if (setup(&s, model)) {
		mock_microsecond_count = 0x0000000A12345678ull;
		PUT(&s, APP(&s), 0xA193, 0x23C8, HI(OUT(&s)), LO(OUT(&s)), 0x23C0, HI(OUT(&s) + 4), LO(OUT(&s) + 4),  /* _Microseconds; MOVE.L A0,OUT; MOVE.L D0,OUT+4 */
			0xA193, 0x23C8, HI(OUT(&s) + 8), LO(OUT(&s) + 8), 0x23C0, HI(OUT(&s) + 12), LO(OUT(&s) + 12), 0x4E75);
		snprintf(what, sizeof what, "%s: _Microseconds returns the high long in A0 and the low long in D0, and each call asks for the count again", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 0xA && rd32(&s, OUT(&s) + 4) == 0x12345678u
			&& rd32(&s, OUT(&s) + 8) == 0xB && rd32(&s, OUT(&s) + 12) == 0x12345679u);
	}
	teardown(&s);

	/* _StackSpace: the bytes between the caller's stack pointer and ApplLimit (Inside Macintosh: Memory, "Stack Space"), in D0; the stack pointer
	   is the one at the trap instruction, and nothing changes in the stack */
	if (setup(&s, model)) {
		uint32_t limit = classic_LMGetApplLimit(&s.l.lm), sp = s.e.img.a7 - 4;  /* the entry point's stack pointer: the return address is on the stack */

		PUT(&s, APP(&s), 0xA065, 0x23C0, HI(OUT(&s)), LO(OUT(&s)), 0x4E75);  /* _StackSpace; MOVE.L D0,OUT; RTS */
		snprintf(what, sizeof what, "%s: _StackSpace is the stack pointer minus ApplLimit", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && sp > limit && rd32(&s, OUT(&s)) == sp - limit);
	}
	teardown(&s);

	/* a trap that exists but has no routine yet */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_toolbox);
		CHECK("a Toolbox trap that nothing serves exists", todo != NULL);
		if (todo) {
			PUT(&s, APP(&s), 0x4E71, todo->word, 0x4E75);  /* NOP; the trap */
			snprintf(what, sizeof what, "%s: a Toolbox trap nothing serves ends the run, naming the trap and where it was executed", label);
			CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "is not served yet") && said(&s, todo->name)
				&& said(&s, "(CODE 3:0x0002)"));
		}
	}
	teardown(&s);

	/* an OS trap reaches its stub from the dispatcher, whose saved registers are between the stub and the trap's return address */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_os);
		CHECK("an OS trap that nothing serves exists", todo != NULL);
		if (todo) {
			PUT(&s, APP(&s), 0x4E71, todo->word, 0x4E75);
			snprintf(what, sizeof what, "%s: an OS trap nothing serves ends the run, naming the trap and where it was executed", label);
			CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "is not served yet") && said(&s, todo->name)
				&& said(&s, "(CODE 3:0x0002)"));
		}
	}
	teardown(&s);

	/* the untranslated-trap report (DARLING_M68K_UNSERVED=report): every trap without a routine is counted and answered with unimpErr, and
	   the run goes on; the report at the end names each trap, its calls and its first call. Without the variable the run stops at the
	   first one (the cases above). */
	if (setup(&s, model)) {
		const struct classic_stub *tb = stub_where(&s, is_todo_toolbox), *os = stub_where(&s, is_todo_os);

		CHECK("a Toolbox trap and an OS trap that nothing serves exist", tb != NULL && os != NULL);
		if (tb && os) {
			PUT(&s, APP(&s), 0x4E71, tb->word, tb->word, os->word, 0x23C0, HI(OUT(&s)), LO(OUT(&s)), 0x4E75);  /* NOP; tb; tb; os; MOVE.L D0,OUT; RTS */
			setenv(CLASSIC_UNSERVED_ENV, "report", 1);
			snprintf(what, sizeof what, "%s: with the report on, unserved traps do not stop the run and the program sees unimpErr", label);
			CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 0xFFFFFFFCu);
			unsetenv(CLASSIC_UNSERVED_ENV);
			snprintf(what, sizeof what, "%s: the report names every trap, how often it was called and where first", label);
			CHECK(what, said(&s, "2 traps had no routine") && said(&s, tb->name) && said(&s, os->name) && said(&s, " 2 ") && said(&s, "(CODE 3:0x0002)")
				&& !said(&s, "is not served yet"));
			snprintf(what, sizeof what, "%s: the report has one line per trap: its word, name, calls, first call", label);
			snprintf(want, sizeof want, "0x%04X %s 2 ", tb->word, tb->name);
			CHECK(what, said(&s, want));
		}
	}
	teardown(&s);

	/* any other value of the variable leaves the run as it was: it stops at the first unserved trap */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_toolbox);
		if (todo) {
			PUT(&s, APP(&s), 0x4E71, todo->word, 0x4E75);
			setenv(CLASSIC_UNSERVED_ENV, "yes", 1);
			snprintf(what, sizeof what, "%s: a value other than report is ignored", label);
			CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "is not served yet") && !said(&s, "had no routine"));
			unsetenv(CLASSIC_UNSERVED_ENV);
		}
	}
	teardown(&s);

	/* a stub reached by a JSR has no trap word before its return address: the report must not invent a site */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_toolbox);
		if (todo) {
			uint32_t at = classic_stub_address(&s.e.img, (uint32_t)(todo - s.e.img.stubs));

			PUT(&s, APP(&s), 0x4E71, 0x4EB9, HI(at), LO(at), 0x4E75);  /* NOP; JSR stub; RTS */
			snprintf(what, sizeof what, "%s: a stub entered by a JSR reports its own pc, not a call site", label);
			CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "is not served yet") && said(&s, "stub pc 0x") && !said(&s, "(CODE"));
		}
	}
	teardown(&s);

	/* code that is in guest memory but in no loaded CODE segment (a resource such as an MDEF, a routine in the heap) still reports its site */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_toolbox);
		if (todo) {
			uint32_t at = s.e.img.stack.address + 0x100;
			uint8_t *p = classic_image_at(&s.e.img, at, 6);

			CHECK("the stack region holds the test routine", p != NULL);
			if (p) {
				classic_put16(p, 0x4E71);  /* NOP; the trap; RTS */
				classic_put16(p + 2, todo->word);
				classic_put16(p + 4, 0x4E75);
				snprintf(what, sizeof what, "%s: a trap executed outside every loaded segment still reports its address", label);
				snprintf(want, sizeof want, "(pc 0x%08x)", at + 2);
				CHECK(what, run_at(&s, at) == CLASSIC_EXIT_FAILURE && said(&s, want) && !said(&s, "CODE") && !said(&s, "stub pc"));
			}
		}
	}
	teardown(&s);

	/* a routine in a 24-bit application's zone (a resource such as an MDEF, a heap routine) is neither in the image nor in a segment */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_toolbox);
		if (todo) {
			struct classic_host h = { .ctx = &s.e.host, .map = real_map, .warn = real_warn };
			uint8_t *zone_host;
			uint32_t zone_at, at;

			CHECK("the zone maps", h.map(h.ctx, 0x8000, &zone_host, &zone_at)
				&& classic_zone_init(&s.l.mem.zone_store, &s.l.env, zone_at, 0x8000, 0x8000));
			s.l.mem.zone = &s.l.mem.zone_store;
			at = classic_zone_new_ptr(s.l.mem.zone, 16, 1);
			CHECK("the zone holds the test routine", at != 0);
			if (at) {
				uint8_t *p = cg_host(&s.l.env, at);

				classic_put16(p, 0x4E71);  /* NOP; the trap; RTS */
				classic_put16(p + 2, todo->word);
				classic_put16(p + 4, 0x4E75);
				snprintf(what, sizeof what, "%s: a trap executed from the application's zone still reports its address", label);
				snprintf(want, sizeof want, "(pc 0x%08x)", at + 2);
				CHECK(what, run_at(&s, at) == CLASSIC_EXIT_FAILURE && said(&s, want) && !said(&s, "stub pc"));
			}
			classic_zone_free(&s.l.mem.zone_store);
			s.l.mem.zone = NULL;
		}
	}
	teardown(&s);

	/* a poll while a handle of a 24-bit application is locked: Darling's code, which the poll runs, sees the master pointer without its flag
	   byte, as it does around a trap (the flag bytes are the zone's for the duration) */
	if (setup(&s, model)) {
		struct classic_host h = { .ctx = &s.e.host, .map = real_map, .warn = real_warn };
		uint8_t *zone_host;
		uint32_t zone_at, at = 0, handle = 0;

		s.l.env.addr_mask = 0x00FFFFFFu;  /* the flag bytes exist only for 24-bit addressing */
		CHECK("the zone maps", h.map(h.ctx, 0x8000, &zone_host, &zone_at)
			&& classic_zone_init(&s.l.mem.zone_store, &s.l.env, zone_at, 0x8000, 0x8000));
		s.l.mem.zone = &s.l.mem.zone_store;
		s.mem.zone = s.l.mem.zone;
		at = classic_zone_new_ptr(s.l.mem.zone, 32, 1);
		handle = classic_zone_new_handle(s.l.mem.zone, 16, 1);
		CHECK("the zone holds the routine and a handle", at != 0 && handle != 0);
		if (at && handle) {
			uint8_t *p = cg_host(&s.l.env, at);

			classic_zone_set_flags(s.l.mem.zone, handle, CLASSIC_FLAG_LOCKED, CLASSIC_FLAG_LOCKED);
			classic_zone_publish(s.l.mem.zone);
			memset(&ev, 0, sizeof ev);
			ev.keys_down[0] = 1;
			ev.probe_master = cg_host(&s.l.env, handle);
			/* a trap first, after which the master pointers carry their flag bytes again; then a loop that polls: CLR.L -(SP); _TickCount;
			   ADDQ.L #4,SP; loop: TST.L (KeyMap).W; BEQ loop; RTS */
			classic_put16(p, 0x42A7);
			classic_put16(p + 2, 0xA975);
			classic_put16(p + 4, 0x588F);
			classic_put16(p + 6, 0x4AB8);
			classic_put16(p + 8, 0x0174);
			classic_put16(p + 10, 0x67FA);
			classic_put16(p + 12, 0x4E75);
			snprintf(what, sizeof what, "%s: a poll runs Darling's code with the flag bytes of the master pointers out of sight", label);
			CHECK(what, run_at(&s, at) == 0 && ev.probe_set > 0 && ev.probe_byte == 0);
			ev.probe_master = NULL;
		}
		classic_zone_free(&s.l.mem.zone_store);
		s.l.mem.zone = NULL;
		s.mem.zone = NULL;
		s.l.env.addr_mask = 0;
	}
	teardown(&s);

	/* an exception nobody handles is reported at the pc it stacked */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x4E71, 0x4AFC);  /* NOP; ILLEGAL */
		snprintf(what, sizeof what, "%s: an illegal instruction is reported with its own address", label);
		CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "exception vector 4 at pc") && reported_offset(&s) == 2);
	}
	teardown(&s);

	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x027C, 0xDFFF, 0xA9C8);  /* ANDI #$DFFF,SR (to user mode); an A-line instruction */
		snprintf(what, sizeof what, "%s: an A-line trap in user mode is reported at the trap word", label);
		CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "exception vector 10 at pc") && reported_offset(&s) == 4);
	}
	teardown(&s);

	/* nested runs: SysBeep calls a routine back, which traps SysBeep and so calls another; the caller's registers survive */
	if (setup(&s, model)) {
		beeps = cb_a_result = cb_b_result = 0;
		cb_why = NULL;
		at = APP(&s);
		PUT(&s, at, 0x7613, 0x3F3C, 0x0005, 0xA9C8, 0x23C3, HI(OUT(&s)), LO(OUT(&s)), 0x4E75);  /* D3 = 0x13; SysBeep(5); D3 -> OUT; RTS */
		PUT(&s, CB_A(&s), 0x7600, 0x3F3C, 0x0006, 0xA9C8, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);  /* result = parameter + 1; clobbers D3/D4 */
		snprintf(what, sizeof what, "%s: a routine called back from a trap runs nested, two levels deep", label);
		CHECK(what, run_at(&s, at) == 0 && cb_why == NULL && beeps == 2 && cb_a_result == 6 && cb_b_result == 7);
		snprintf(what, sizeof what, "%s: the registers of the caller survive the nested runs", label);
		CHECK(what, rd32(&s, OUT(&s)) == 0x13);
	}
	teardown(&s);
}

/* Mixed Mode (plan task C6-3): a universal procedure pointer that a Toolbox function calls back, resolved by classic_mm.c. The world of a
   CFM-68K fragment is at WORLD with its A5 at WORLD_A5; the routine behind its transition vector is the glue of CF1: it loads its own A5 from
   (A1) (RT 2-13), then stores A5, A1 and its two C parameters in its world, adds them and returns with RTS (the caller pops, RT 5-4..5-7). */
#define DESC(s) (APP(s) + 0x300)
#define WORLD(s) (APP(s) + 0x400)
#define WORLD_LEN 0x100u
#define WORLD_A5(s) (WORLD(s) + 0x80)
#define VEC(s) (WORLD(s) + 0x10)
#define VEC_HALF(s) (WORLD(s) + 0x30)
#define CALLEE(s) (APP(s) + 0x200)
enum { TWO_WORDS_TO_WORD = 0x2A0, WORD_TO_WORD = 0xA0, CALLER_A5 = 0x555 };

/* a RoutineDescriptor of one 68k record (MixedMode.yaml): the trap word, version 7, no flags, count 0, procInfo, ISA 0, flags 4, proc */
static void put_descriptor(struct sc *s, uint32_t at, uint32_t proc_info, uint32_t proc)
{
	PUT(s, at, 0xAAFE, 0x0700, 0, 0, 0, 0, HI(proc_info), LO(proc_info), 0x0000, 0x0004, HI(proc), LO(proc), 0, 0, 0, 0);
}

/* the application: A5 = CALLER_A5; SysBeep(7); OUT = A5; RTS */
static void put_caller(struct sc *s)
{
	PUT(s, APP(s), 0x2A7C, 0x0000, CALLER_A5, 0x3F3C, 0x0007, 0xA9C8, 0x23CD, HI(OUT(s)), LO(OUT(s)), 0x4E75);
}

static void put_callee(struct sc *s)
{
	PUT(s, CALLEE(s), 0x2A51,                        /* MOVEA.L (A1),A5 */
		0x2B4D, 0x0004, 0x2B49, 0x0008,              /* MOVE.L A5,4(A5); MOVE.L A1,8(A5) */
		0x2B6F, 0x0004, 0x000C, 0x2B6F, 0x0008, 0x0010,  /* MOVE.L 4(SP),12(A5); MOVE.L 8(SP),16(A5) */
		0x202F, 0x0004, 0xD0AF, 0x0008, 0x4E75);     /* MOVE.L 4(SP),D0; ADD.L 8(SP),D0; RTS */
}

/* The registry of classic_mm has no reset and refuses a range that overlaps a registered one, and the work region of every case is mapped at
   the same address: each world is registered once per process, and a refusal is a failure of its own (not a later A1 or A5 mismatch) */
static void world_ready(const struct sc *s, const char *label)
{
	static uint32_t done[CLASSIC_MM_MAX_WORLDS];
	static unsigned ndone;
	unsigned i;
	char what[160];

	for (i = 0; i < ndone; i++)
		if (done[i] == WORLD(s))
			return;
	snprintf(what, sizeof what, "%s: classic_mm_register_world accepts the test world", label);
	CHECK(what, ndone < CLASSIC_MM_MAX_WORLDS && classic_mm_register_world(WORLD(s), WORLD_LEN, WORLD_A5(s)) == 1);
	if (ndone < CLASSIC_MM_MAX_WORLDS)
		done[ndone++] = WORLD(s);
}

static void mm_case(struct sc *s, uint32_t upp, uint32_t proc_info, uint32_t a0, uint32_t a1)
{
	beeps = 0;
	mm.upp = upp; mm.proc_info = proc_info; mm.args[0] = a0; mm.args[1] = a1; mm.result = 0xDEADBEEF; mm.why = NULL;
	wr32(s, OUT(s), 0);
	put_caller(s);
}

static void check_mixedmode(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];

	if (setup(&s, model)) {
		world_ready(&s, label);
		put_callee(&s);
		wr32(&s, VEC(&s), CALLEE(&s));
		wr32(&s, VEC(&s) + 4, WORLD_A5(&s));
		put_descriptor(&s, DESC(&s), 0, VEC(&s));
		mm_case(&s, DESC(&s), TWO_WORDS_TO_WORD, 0xA0001, 0xFFFF);
		snprintf(what, sizeof what, "%s: a descriptor of a CFM-68K vector runs the callee, which loads its own A5 from (A1)", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why == NULL && rd32(&s, WORLD_A5(&s) + 4) == WORLD_A5(&s));
		snprintf(what, sizeof what, "%s: A1 is the vector + 4", label);
		CHECK(what, rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4);
		snprintf(what, sizeof what, "%s: Pascal word parameters arrive as zero-extended C longs, first parameter first", label);
		CHECK(what, rd32(&s, WORLD_A5(&s) + 12) == 1 && rd32(&s, WORLD_A5(&s) + 16) == 0xFFFF);
		snprintf(what, sizeof what, "%s: the result comes back in D0 narrowed to the Pascal result's size", label);
		CHECK(what, mm.result == 0);
		snprintf(what, sizeof what, "%s: the caller's A5 is back after the call", label);
		CHECK(what, rd32(&s, OUT(&s)) == CALLER_A5);
	}
	teardown(&s);

	/* the classic cases: a callee of the plain 68k kind, Pascal frame kept */
	if (setup(&s, model)) {
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);  /* result = parameter + 1 */
		mm_case(&s, CB_B(&s), WORD_TO_WORD, 41, 0);
		snprintf(what, sizeof what, "%s: a bare 68k pointer is called directly with the Pascal frame", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why == NULL && mm.result == 42);
	}
	teardown(&s);

	if (setup(&s, model)) {
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		put_descriptor(&s, DESC(&s), 0, CB_B(&s));
		mm_case(&s, DESC(&s), WORD_TO_WORD, 41, 0);
		snprintf(what, sizeof what, "%s: a descriptor of classic 68k code calls its code with the Pascal frame", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why == NULL && mm.result == 42);
	}
	teardown(&s);

	if (setup(&s, model)) {
		world_ready(&s, label);
		put_callee(&s);
		wr32(&s, VEC_HALF(&s), CALLEE(&s));
		wr32(&s, VEC_HALF(&s) + 4, 0xBAD);
		put_descriptor(&s, DESC(&s), 0, VEC_HALF(&s));
		mm_case(&s, DESC(&s), TWO_WORDS_TO_WORD, 1, 2);
		wr32(&s, WORLD_A5(&s) + 4, 0);
		snprintf(what, sizeof what, "%s: a half-prepared vector is refused with its message and nothing runs", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why != NULL && strstr(mm.why, "A5") != NULL && rd32(&s, WORLD_A5(&s) + 4) == 0);
	}
	teardown(&s);

	/* a 24-bit program's pointer may carry flag bits in its high byte (the Memory Manager's): the descriptor is read through the address mask */
	if (model == CLASSIC_MODEL_68000 && setup(&s, model)) {
		world_ready(&s, label);
		s.l.env.addr_mask = 0x00FFFFFFu;
		put_callee(&s);
		wr32(&s, VEC(&s), CALLEE(&s));
		wr32(&s, VEC(&s) + 4, WORLD_A5(&s));
		put_descriptor(&s, DESC(&s), 0, VEC(&s));
		mm_case(&s, DESC(&s) | 0x80000000u, TWO_WORDS_TO_WORD, 0xA0001, 0xFFFF);
		snprintf(what, sizeof what, "%s: a descriptor address with a flag in its high byte is read through the 24-bit mask", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why == NULL && rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4);
	}
	teardown(&s);

	/* a descriptor whose record is in memory that cannot be read is refused with its message, not a fault of the host */
	if (setup(&s, model)) {
		uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE), end = REGS(&s) + WORK_SIZE - page, at = end - 12;

		PUT(&s, at, 0xAAFE, 0x0700, 0, 0, 0, 0);
		mm_case(&s, at, WORD_TO_WORD, 1, 0);
		CHECK("the last page of the work region is protected", mprotect(eng_host(&s, end), page, PROT_NONE) == 0);
		snprintf(what, sizeof what, "%s: a descriptor cut off by unreadable memory is refused", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why != NULL && strstr(mm.why, "cannot be read") != NULL);
		mprotect(eng_host(&s, end), page, PROT_READ | PROT_WRITE);
	}
	teardown(&s);
}

/* Mixed Mode (plan task C6-4b): classic 68k code JSRs to a descriptor, so the A-line word 0xAAFE of its first word is executed (the trap
   goMixedModeTrap, RT 6-15 to 6-17). The caller pushes a Pascal frame (result space, then the parameters) or a C frame, saves SP before
   and after the call in D4 and D5, and the call's result in D3, which go to OUT. Hand-encoded; the words are our own. */
enum { C_LONGS_TO_LONG = 0x3F1, PASCAL_NONE_TO_BYTE = 0x10 };

static void put_jsr_caller(struct sc *s, int pascal_frame, uint32_t desc, int byte_result)
{
	uint32_t at = APP(s);

	PUT(s, at, 0x280F);  /* MOVE.L A7,D4 */
	at += 2;
	if (pascal_frame) {
		PUT(s, at, 0x4267);  /* CLR.W -(A7): the result space */
		at += 2;
		if (!byte_result) {
			PUT(s, at, 0x3F3C, 1, 0x3F3C, 2);  /* MOVE.W #1,-(A7); MOVE.W #2,-(A7) */
			at += 8;
		}
		PUT(s, at, 0x4EB9, HI(desc), LO(desc), 0x361F);  /* JSR desc; MOVE.W (A7)+,D3 */
		at += 8;
	} else {
		PUT(s, at, 0x2F3C, 0, 2, 0x2F3C, 0, 1);  /* MOVE.L #2,-(A7); MOVE.L #1,-(A7): right to left */
		at += 12;
		PUT(s, at, 0x4EB9, HI(desc), LO(desc), 0x508F, 0x2600);  /* JSR desc; ADDQ.L #8,A7; MOVE.L D0,D3 */
		at += 10;
	}
	PUT(s, at, 0x2A0F, 0x23C3, HI(OUT(s)), LO(OUT(s)), 0x23C4, HI(OUT(s) + 4), LO(OUT(s) + 4),  /* MOVE.L A7,D5; D3, D4 -> OUT, OUT+4 */
		0x23C5, HI(OUT(s) + 8), LO(OUT(s) + 8), 0x4E75);
}

static void check_jsr_descriptor(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];
	int pascal_case;

	for (pascal_case = 0; pascal_case < 4; pascal_case++) {
		if (!setup(&s, model))
			continue;
		world_ready(&s, label);
		put_callee(&s);
		wr32(&s, VEC(&s), CALLEE(&s));
		wr32(&s, VEC(&s) + 4, WORLD_A5(&s));
		/* 0: Pascal, two words to a word; 1: C, two longs to a long; 2: Pascal, no parameters to a byte (the callee's D0 = 0x7B) */
		if (pascal_case == 2)
			PUT(&s, CALLEE(&s), 0x707B, 0x4E75);  /* MOVEQ #0x7B,D0; RTS */
		/* 3: the record is classic 68k code, not a vector: the Pascal frame is kept and the routine puts its own result in the result space */
		if (pascal_case == 3)
			PUT(&s, CALLEE(&s), 0x302F, 0x0004, 0xD06F, 0x0006, 0x3F40, 0x0008, 0x4E75);  /* MOVE.W 4(SP),D0; ADD.W 6(SP),D0; MOVE.W D0,8(SP); RTS */
		put_descriptor(&s, DESC(&s), pascal_case == 1 ? C_LONGS_TO_LONG : pascal_case == 2 ? PASCAL_NONE_TO_BYTE : TWO_WORDS_TO_WORD,
			pascal_case == 3 ? CALLEE(&s) : VEC(&s));
		put_jsr_caller(&s, pascal_case != 1, DESC(&s), pascal_case == 2);
		wr32(&s, OUT(&s), 0xFEEDFEED);
		wr32(&s, OUT(&s) + 8, 0xFEEDFEED);
		snprintf(what, sizeof what, "%s: a JSR to a descriptor of %s runs the callee and the caller resumes", label,
			pascal_case == 0 ? "a Pascal word routine" : pascal_case == 1 ? "a C long routine" : pascal_case == 2 ? "a Pascal byte routine"
			: "classic 68k code");
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0);
		if (pascal_case < 2) {
			snprintf(what, sizeof what, "%s: the callee ran with the vector's A5 and its parameters in C order", label);
			CHECK(what, rd32(&s, WORLD_A5(&s) + 4) == WORLD_A5(&s) && rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4
				&& rd32(&s, WORLD_A5(&s) + 12) == 1 && rd32(&s, WORLD_A5(&s) + 16) == 2);
		}
		snprintf(what, sizeof what, "%s: the result is %s", label, pascal_case == 1 ? "in D0" : pascal_case == 2 ? "in the high byte of the Pascal result slot" : "in the Pascal result space");
		CHECK(what, rd32(&s, OUT(&s)) == (pascal_case == 2 ? 0x7B00u : 3u));
		snprintf(what, sizeof what, "%s: %s", label, pascal_case == 1 ? "the C caller pops its own parameters and the trap pops only the return address"
			: "the trap pops the Pascal parameters and the return address, the caller pops the result");
		CHECK(what, rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
		teardown(&s);
	}
	if (setup(&s, model)) {
		PUT(&s, DESC(&s), 0xAAFE, 0x0700, 0, 0, 0, 0, 0, 0, 0x0001, 0x0004, 0, 0, 0, 0, 0, 0);  /* ISA 1: a PowerPC record only */
		put_jsr_caller(&s, 1, DESC(&s), 1);
		snprintf(what, sizeof what, "%s: a JSR to a descriptor that has no 68k record ends the run with the message", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && s.msg != NULL && strstr(s.msg, "PowerPC") != NULL);
	}
	teardown(&s);
}

/* C6-5a: a ModalDialog-style filter through the real generated thunk (classic_cb_bind): the application traps ModalDialog with a descriptor
   of a CFM-68K filter, the thunk calls it with copies of the event record and the item number on the 68k stack, and it sees its own A5. */
#define EVENT_AT(s) (REGS(s) + 0x900)
#define ITEM_AT(s) (REGS(s) + 0x940)

static void check_modal_filter(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];

	if (!setup(&s, model))
		return;
	world_ready(&s, label);
	PUT(&s, CALLEE(&s), 0x2A51, 0x2B4D, 0x0004, 0x2B49, 0x0008,  /* MOVEA.L (A1),A5; MOVE.L A5,4(A5); MOVE.L A1,8(A5) */
		0x2B6F, 0x0004, 0x000C, 0x2B6F, 0x0008, 0x0010, 0x2B6F, 0x000C, 0x0014,  /* the three parameters to 12, 16, 20(A5) */
		0x206F, 0x0008, 0x3B50, 0x0018,   /* MOVEA.L 8(SP),A0; MOVE.W (A0),24(A5): the event's what */
		0x30BC, 0x7777,                   /* MOVE.W #$7777,(A0): the filter changes the event */
		0x206F, 0x000C, 0x30BC, 0x0005,   /* MOVEA.L 12(SP),A0; MOVE.W #5,(A0): itemHit */
		0x7001, 0x4E75);                  /* MOVEQ #1,D0; RTS: the event is handled */
	wr32(&s, VEC(&s), CALLEE(&s));
	wr32(&s, VEC(&s) + 4, WORLD_A5(&s));
	put_descriptor(&s, DESC(&s), 0x0FD0, VEC(&s));
	/* MOVE.L #DESC,-(A7); MOVE.L #ITEM,-(A7); _ModalDialog; RTS */
	PUT(&s, APP(&s), 0x2F3C, HI(DESC(&s)), LO(DESC(&s)), 0x2F3C, HI(ITEM_AT(&s)), LO(ITEM_AT(&s)), 0xA991, 0x4E75);
	modal.event = eng_host(&s, EVENT_AT(&s));
	modal.item = eng_host(&s, ITEM_AT(&s));
	modal.called = 0;
	modal.result = 0;
	wr16(&s, EVENT_AT(&s), 0x0003);
	wr16(&s, ITEM_AT(&s), 0);
	snprintf(what, sizeof what, "%s: the filter descriptor of a ModalDialog call runs through the generated thunk", label);
	CHECK(what, run_at(&s, APP(&s)) == 0 && modal.called && s.msglen == 0);
	snprintf(what, sizeof what, "%s: the filter returned its result byte and saw its own A5 and A1 = vector + 4", label);
	CHECK(what, modal.result == 1 && rd32(&s, WORLD_A5(&s) + 4) == WORLD_A5(&s) && rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4);
	snprintf(what, sizeof what, "%s: it was given the dialog and read the event record's what from its copy", label);
	CHECK(what, rd32(&s, WORLD_A5(&s) + 12) == 0x1234 && rd16(&s, WORLD_A5(&s) + 24) == 3);
	snprintf(what, sizeof what, "%s: its changes to the event record and item number are copied back to the caller's buffers", label);
	CHECK(what, rd16(&s, EVENT_AT(&s)) == 0x7777 && rd16(&s, ITEM_AT(&s)) == 5);
	teardown(&s);
}

/* C6-5b: a ControlActionUPP action procedure (a CFM-68K descriptor) called ten times through the thunk, each call making the application's
   routine trap SysBeep, which calls a second descriptor (a nested run), and TrackControl's result back in the Pascal result space. A routine
   that is not given its nesting depth back fails at the ninth nested run. */
#define CALLEE_A(s) (APP(s) + 0x240)
#define DESC_A(s) (APP(s) + 0x340)
#define VEC_A(s) (WORLD(s) + 0x50)

static void check_track_nested(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];

	if (!setup(&s, model))
		return;
	world_ready(&s, label);
	put_callee(&s);   /* the sum routine at CALLEE, behind VEC, is the nested one */
	wr32(&s, VEC(&s), CALLEE(&s));
	wr32(&s, VEC(&s) + 4, WORLD_A5(&s));
	put_descriptor(&s, DESC(&s), TWO_WORDS_TO_WORD, VEC(&s));
	PUT(&s, CALLEE_A(&s), 0x2A51, 0x5295,            /* MOVEA.L (A1),A5; ADDQ.L #1,(A5): a call counter in the world */
		0x2B6F, 0x0004, 0x0014, 0x2B6F, 0x0008, 0x0018,  /* the control and the part code to 20 and 24(A5) */
		0x3F3C, 0x0007, 0xA9C8, 0x4E75);           /* MOVE.W #7,-(SP); _SysBeep (calls mm.upp); RTS */
	wr32(&s, VEC_A(&s), CALLEE_A(&s));
	wr32(&s, VEC_A(&s) + 4, WORLD_A5(&s));
	put_descriptor(&s, DESC_A(&s), 0x2C0, VEC_A(&s));
	/* CLR.W -(A7); MOVE.L #0x123456,-(A7); MOVE.L #0,-(A7); MOVE.L #DESC_A,-(A7); _TrackControl; MOVE.W (A7)+,D3; D3 -> OUT; RTS */
	PUT(&s, APP(&s), 0x4267, 0x2F3C, 0x0012, 0x3456, 0x2F3C, 0, 0, 0x2F3C, HI(DESC_A(&s)), LO(DESC_A(&s)), 0xA968, 0x361F,
		0x23C3, HI(OUT(&s)), LO(OUT(&s)), 0x4E75);
	beeps = 0;
	mm.upp = DESC(&s); mm.proc_info = TWO_WORDS_TO_WORD; mm.args[0] = 3; mm.args[1] = 4; mm.result = 0; mm.why = NULL;
	track.called = 0;
	track.result = 42;
	wr32(&s, OUT(&s), 0);
	wr32(&s, WORLD_A5(&s), 0);
	snprintf(what, sizeof what, "%s: TrackControl's action procedure, a descriptor, runs ten times through the generated thunk", label);
	CHECK(what, run_at(&s, APP(&s)) == 0 && track.called && s.msglen == 0 && rd32(&s, WORLD_A5(&s)) == 10);
	snprintf(what, sizeof what, "%s: it was given the control and the last part code (a word, zero-extended)", label);
	CHECK(what, rd32(&s, WORLD_A5(&s) + 20) == 0x123456 && rd32(&s, WORLD_A5(&s) + 24) == 9);
	snprintf(what, sizeof what, "%s: each call ran a nested descriptor, with its result, and every nesting depth was given back", label);
	CHECK(what, beeps == 10 && mm.why == NULL && mm.result == 7 && rd32(&s, WORLD_A5(&s) + 12) == 3 && rd32(&s, WORLD_A5(&s) + 16) == 4);
	snprintf(what, sizeof what, "%s: TrackControl's result is in the application's Pascal result space", label);
	CHECK(what, (rd32(&s, OUT(&s)) & 0xFFFFu) == 42);
	teardown(&s);
}

/* C6-6: the three Mixed Mode routines that a CFM-68K program imports by name, served at their import stubs. The caller is hand-encoded 68k code
   that JSRs to the stub as the fixture's main does through its import vector (seg1.s): D4 is SP before the pushes, D5 SP right after the call
   returns, D3 the result; OUT, OUT+4 and OUT+8 hold D3, D4 and D5. NewRoutineDescriptor allocates through the seam, here a bump allocator in POOL. */
#define POOL(s) (REGS(s) + 0x3000)
static uint32_t pool_next;

static void *pool_new_ptr(void *ctx, int32_t size, int clear)
{
	uint32_t at = pool_next;

	(void)clear;
	pool_next += ((uint32_t)size + 3u) & ~3u;
	memset(eng_host(ctx, POOL((struct sc *)ctx) + at), 0, (size_t)size);
	return eng_host(ctx, POOL((struct sc *)ctx) + at);
}

static uint32_t import_stub(const struct sc *s, enum classic_mm_import which)
{
	return classic_stub_address(&s->e.img, s->e.img.import_first + (uint32_t)which);
}

/* the stub of an AppearanceLib import, by name: the table is generated, so no enum names it */
static uint32_t app_stub(const struct sc *s, const char *name)
{
	const int which = classic_mm_import_find("AppearanceLib", name);
	char what[120];

	snprintf(what, sizeof what, "AppearanceLib has an import %s", name);
	CHECK(what, which >= 0);
	return import_stub(s, (enum classic_mm_import)(which < 0 ? 0 : which));
}

/* the stub of a NavigationLib import, by name */
static uint32_t nav_stub(const struct sc *s, const char *name)
{
	const int which = classic_mm_import_find("NavigationLib", name);
	char what[120];

	snprintf(what, sizeof what, "NavigationLib has an import %s", name);
	CHECK(what, which >= 0);
	return import_stub(s, (enum classic_mm_import)(which < 0 ? 0 : which));
}

static int import_setup(struct sc *s, enum classic_model model, const char *label)
{
	if (!setup(s, model))
		return 0;
	world_ready(s, label);
	pool_next = 0;
	s->l.seam = (struct classic_carbon){ .ctx = s, .new_ptr = pool_new_ptr };
	put_callee(s);
	wr32(s, VEC(s), CALLEE(s));
	wr32(s, VEC(s) + 4, WORLD_A5(s));
	return 1;
}

/* emits the words at at and moves at past them */
#define EMIT(s, at, ...) do { const uint16_t e_[] = { __VA_ARGS__ }; PUT(s, at, __VA_ARGS__); at += sizeof e_; } while (0)

/* the tail every caller ends with: OUT = D3, OUT+4 = D4, OUT+8 = D5; RTS */
static void put_tail(struct sc *s, uint32_t at)
{
	EMIT(s, at, 0x23C3, HI(OUT(s)), LO(OUT(s)), 0x23C4, HI(OUT(s) + 4), LO(OUT(s) + 4), 0x23C5, HI(OUT(s) + 8), LO(OUT(s) + 8), 0x4E75);
}

/* CallUniversalProc(upp, procInfo, arg1, 2) with A5 cleared across the call: the caller pops its four longs, the result is in D0 */
static void put_cup_caller(struct sc *s, uint32_t upp, uint32_t proc_info, uint32_t arg1)
{
	uint32_t at = APP(s);
	const uint32_t stub = import_stub(s, CLASSIC_MM_CALL_UNIVERSAL_PROC);

	EMIT(s, at, 0x280F, 0x2F3C, 0, 2, 0x2F3C, HI(arg1), LO(arg1), 0x2F3C, HI(proc_info), LO(proc_info), 0x2F3C, HI(upp), LO(upp), 0x9BCD,
		0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x4FEF, 0x0010, 0x2600);  /* D5 = SP after the call; LEA 16(A7),A7; MOVE.L D0,D3 */
	put_tail(s, at);
}

/* NewRoutineDescriptor(proc, procInfo, isa): the Pascal frame, the result space first, then proc, procInfo and the isa, a word (an unsigned
   char is passed as one, the value in its low byte); D3 = the result */
static void put_new_caller(struct sc *s, uint32_t proc, uint32_t proc_info, uint16_t isa)
{
	uint32_t at = APP(s);
	const uint32_t stub = import_stub(s, CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR);

	EMIT(s, at, 0x280F, 0x42A7, 0x2F3C, HI(proc), LO(proc), 0x2F3C, HI(proc_info), LO(proc_info), 0x3F3C, isa,  /* MOVE.W #isa,-(A7) */
		0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x261F);  /* D5 = SP after the call: the result space is still pushed; MOVE.L (A7)+,D3 */
	put_tail(s, at);
}

/* NewGestalt(selector, upp), the C frame as the fixture's main pushes it (seg1.s): the UPP, then the selector; the callee pops both; D3 = D0 */
static void put_ng_caller(struct sc *s, uint32_t at, uint32_t selector, uint32_t upp)
{
	const uint32_t stub = import_stub(s, CLASSIC_MM_NEW_GESTALT);

	EMIT(s, at, 0x280F, 0x2F3C, HI(upp), LO(upp), 0x2F3C, HI(selector), LO(selector), 0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x2600);
	put_tail(s, at);
}

/* the selector function, a Pascal routine (OSErr (OSType, long *), procInfo 0x3E0): stores 0x12345678 through the response pointer and the
   selector in OUT+20, returns noErr in its result space (above the two longs) and pops 8 (MOVEA.L (A7)+,A1; ADDQ.L #8,A7; JMP (A1): RTD is not on a 68000) */
static void put_selector_function(struct sc *s, uint32_t at)
{
	EMIT(s, at, 0x206F, 0x0004, 0x20BC, 0x1234, 0x5678, 0x23EF, 0x0008, HI(OUT(s) + 20), LO(OUT(s) + 20), 0x426F, 0x000C, 0x225F, 0x508F, 0x4ED1);
}

static void check_new_gestalt_import(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];
	const uint32_t sel = 0x74657374u;  /* 'test' */

	if (import_setup(&s, model, label)) {
		uint32_t at = APP(&s);
		const uint32_t stub = import_stub(&s, CLASSIC_MM_NEW_GESTALT);

		classic_gestalt_init(CLASSIC_KIND_CFM68K, model);
		put_selector_function(&s, CB_B(&s));
		put_descriptor(&s, DESC(&s), 0x3E0, CB_B(&s));
		/* D4 = SP before the pushes; NewGestalt; D5 = SP after, D3 = D0; then Gestalt('test') : OUT+12 = D0, OUT+16 = A0 */
		EMIT(&s, at, 0x280F, 0x2F3C, HI(DESC(&s)), LO(DESC(&s)), 0x2F3C, HI(sel), LO(sel), 0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x2600,
			0x203C, HI(sel), LO(sel), 0xA1AD, 0x23C0, HI(OUT(&s) + 12), LO(OUT(&s) + 12), 0x23C8, HI(OUT(&s) + 16), LO(OUT(&s) + 16));
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: NewGestalt registers the selector function: noErr in the low word of D0 with the upper bytes clear", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, OUT(&s)) == 0);
		snprintf(what, sizeof what, "%s: NewGestalt is a C-convention import whose callee pops the return address and both longs: SP is as before the pushes", label);
		CHECK(what, rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
		snprintf(what, sizeof what, "%s: Gestalt then runs the function with the selector it was registered for (not the UPP) and answers noErr and its response", label);
		CHECK(what, rd32(&s, OUT(&s) + 20) == sel && rd32(&s, OUT(&s) + 12) == 0 && rd32(&s, OUT(&s) + 16) == 0x12345678);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		classic_gestalt_init(CLASSIC_KIND_CFM68K, model);
		put_descriptor(&s, DESC(&s), 0x3E0, CB_B(&s));
		put_ng_caller(&s, APP(&s), 0x73797376u, DESC(&s));  /* 'sysv', which the table answers */
		snprintf(what, sizeof what, "%s: NewGestalt of a selector the table answers is gestaltDupSelectorErr (-5552) in the low word of D0", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, OUT(&s)) == 0xEA50 && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		classic_gestalt_init(CLASSIC_KIND_CFM68K, model);
		put_ng_caller(&s, APP(&s), sel, CB_B(&s));  /* a bare pointer, not a routine descriptor */
		snprintf(what, sizeof what, "%s: a selector function that is not a routine descriptor ends the run, saying so", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "NewGestalt") && said(&s, "not a routine descriptor"));
	}
	teardown(&s);

	/* a descriptor whose procedure information is not the selector function's (here 0, then a word to word routine) is refused, and says so as a
	   descriptor does: a procInfo of 0 is not "no descriptor" */
	if (import_setup(&s, model, label)) {
		classic_gestalt_init(CLASSIC_KIND_CFM68K, model);
		put_descriptor(&s, DESC(&s), 0, CB_B(&s));
		put_ng_caller(&s, APP(&s), sel, DESC(&s));
		snprintf(what, sizeof what, "%s: a selector function whose procedure information is 0 ends the run, saying it is not 0x3E0 and not that it is no descriptor", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "NewGestalt") && said(&s, "procedure information") && !said(&s, "not a routine descriptor"));
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		classic_gestalt_init(CLASSIC_KIND_CFM68K, model);
		put_descriptor(&s, DESC(&s), WORD_TO_WORD, CB_B(&s));
		put_ng_caller(&s, APP(&s), sel, DESC(&s));
		snprintf(what, sizeof what, "%s: a selector function with one parameter is refused: Gestalt would answer noErr with response 0", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "NewGestalt") && said(&s, "procedure information"));
	}
	teardown(&s);
}

/* RegisterAppearanceClient(): the Pascal frame, a 4-byte result space and nothing else; D3 = the result, D4 and D5 the SP before and after the call */
static void put_register_caller(struct sc *s)
{
	uint32_t at = APP(s);

	EMIT(s, at, 0x280F, 0x42A7, 0x4EB9, HI(app_stub(s, "RegisterAppearanceClient")), LO(app_stub(s, "RegisterAppearanceClient")),
		0x2A0F, 0x261F);
	put_tail(s, at);
}

/* SetThemeWindowBackground(window, brush, update): the result space, the window, the brush word and the Boolean, which MOVE.B writes into the first byte
   of its slot over a stale A5A5 */
static void put_background_caller(struct sc *s, uint32_t window, uint16_t brush, uint16_t update)
{
	uint32_t at = APP(s);
	const uint32_t stub = app_stub(s, "SetThemeWindowBackground");

	EMIT(s, at, 0x280F, 0x42A7, 0x2F3C, HI(window), LO(window), 0x3F3C, brush, 0x3F3C, 0xA5A5, 0x548F, 0x1F3C, update, 0x4EB9, HI(stub), LO(stub),
		0x2A0F, 0x261F);
	put_tail(s, at);
}

static void check_appearance_imports(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];

	memset(&appearance, 0, sizeof appearance);
	memset(&lock_probe, 0, sizeof lock_probe);
	if (import_setup(&s, model, label)) {
		put_register_caller(&s);
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);  /* result = parameter + 1, for the lock probe */
		lock_probe.armed = 1;
		snprintf(what, sizeof what, "%s: RegisterAppearanceClient calls Darling's once and its OSStatus lands in the 4-byte result space", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && appearance.register_calls == 1 && rd32(&s, OUT(&s)) == 0);
		snprintf(what, sizeof what, "%s: Darling's function runs without the engine lock: a thread calling a 68k routine back meanwhile gets through", label);
		CHECK(what, lock_probe.calls == 1 && lock_probe.finished == 1);
		lock_probe.armed = 0;
		snprintf(what, sizeof what, "%s: it has no parameter: the callee pops only the return address, the result space is left to the caller", label);
		CHECK(what, rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		appearance.status = -30561;  /* appearanceProcessRegisteredErr */
		put_register_caller(&s);
		snprintf(what, sizeof what, "%s: an error of Darling's reaches the program whole, in all four bytes", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 0xFFFF889Fu);
	}
	teardown(&s);

	appearance.status = 0;
	if (import_setup(&s, model, label)) {
		static uint8_t darling_window[256];  /* Darling's window, of which the program's storage at OUT + 0x200 is the alias */
		const uint32_t storage = OUT(&s) + 0x200;

		classic_alias_add(cg_host(&s.l.env, storage), darling_window);
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		memset(&lock_probe, 0, sizeof lock_probe);
		lock_probe.armed = 1;
		put_background_caller(&s, storage, 0xFFFF, 1);
		snprintf(what, sizeof what, "%s: SetThemeWindowBackground gets Darling's window for the program's storage, brush -1 as a signed 16-bit value and update true", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && appearance.background_calls == 1
			&& appearance.window == (void *)darling_window && appearance.brush == -1 && appearance.update == 1);
		classic_alias_remove(darling_window);
		snprintf(what, sizeof what, "%s: the same holds for SetThemeWindowBackground", label);
		CHECK(what, lock_probe.calls == 1 && lock_probe.finished == 1);
		lock_probe.armed = 0;
		snprintf(what, sizeof what, "%s: it gives noErr and the callee pops its 8 bytes of parameters, leaving the result space", label);
		CHECK(what, rd32(&s, OUT(&s)) == 0 && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		appearance.status = -30560;  /* appearanceBadBrushIndexErr */
		put_background_caller(&s, DESC(&s) + 0x100, 999, 0);
		snprintf(what, sizeof what, "%s: a bad-brush error reaches the program, and update false is read as false whatever the slot's low byte holds", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 0xFFFF88A0u && appearance.brush == 999 && appearance.update == 0
			&& rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);
	appearance.status = 0;
}

static void count_before(void) { shapes.before++; }
static void count_after(void) { shapes.after++; }

/* the three shapes of AppearanceLib import (GUESS C125) from a 68k caller that pushes each as the printed Pascal declaration says */
static void check_appearance_shapes(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];

	memset(&shapes, 0, sizeof shapes);
	if (import_setup(&s, model, label)) {
		uint32_t at = APP(&s);

		s.l.mirror.screen_before = count_before;
		s.l.mirror.screen_after = count_after;
		memset(&lock_probe, 0, sizeof lock_probe);
		lock_probe.armed = 1;
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		/* IsThemeInColor(-8, true): Boolean result (a word, the byte in its high half), SInt16, Boolean (MOVE.B over a stale A5A5) */
		EMIT(&s, at, 0x280F, 0x4267, 0x3F3C, 0xFFF8, 0x3F3C, 0xA5A5, 0x548F, 0x1F3C, 1, 0x4EB9, HI(app_stub(&s, "IsThemeInColor")),
			LO(app_stub(&s, "IsThemeInColor")), 0x2A0F, 0x361F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: IsThemeInColor gets the SInt16 sign-extended and the Boolean from the high byte", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && shapes.calls == 1 && shapes.depth == -8 && shapes.color == 1);
		snprintf(what, sizeof what, "%s: its Boolean result goes in the high byte of the 2-byte result space, 2 bytes of the frame popped by the callee", label);
		CHECK(what, (rd32(&s, OUT(&s)) & 0xFFFFu) == 0x0100u && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 2);
	}
	teardown(&s);

	memset(&shapes, 0, sizeof shapes);
	if (import_setup(&s, model, label)) {
		const uint32_t cell = OUT(&s) + 0x200;
		uint32_t at = APP(&s);

		s.l.mirror.screen_before = count_before;
		s.l.mirror.screen_after = count_after;
		memset(&lock_probe, 0, sizeof lock_probe);
		lock_probe.armed = 1;
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		wr32(&s, cell, 0xFFFFFFFFu);
		/* GetThemeMenuBarHeight(&h) */
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(cell), LO(cell), 0x4EB9, HI(app_stub(&s, "GetThemeMenuBarHeight")),
			LO(app_stub(&s, "GetThemeMenuBarHeight")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: GetThemeMenuBarHeight writes the SInt16 the program's pointer names, and not the next two bytes", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && shapes.calls == 1 && rd32(&s, cell) == 0x0016FFFFu && rd32(&s, OUT(&s)) == 0);
		snprintf(what, sizeof what, "%s: Darling's function ran between the mirror's two syncs and outside the engine", label);
		CHECK(what, shapes.before_at_call == 1 && shapes.after_at_call == 0 && shapes.before == 1 && shapes.after == 1
			&& lock_probe.finished == 1);
	}
	teardown(&s);

	memset(&shapes, 0, sizeof shapes);
	if (import_setup(&s, model, label)) {
		const uint32_t rect = OUT(&s) + 0x210;
		uint32_t at = APP(&s);

		s.l.mirror.screen_before = count_before;
		s.l.mirror.screen_after = count_after;
		memset(&lock_probe, 0, sizeof lock_probe);
		lock_probe.armed = 1;
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		/* DrawThemeFocusRect(&r, true): an error of Darling's reaches the program, the pointer is read in place */
		wr32(&s, rect, 0x00010002u);
		wr32(&s, rect + 4, 0x00030004u);
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(rect), LO(rect), 0x3F3C, 0xA5A5, 0x548F, 0x1F3C, 1, 0x4EB9, HI(app_stub(&s, "DrawThemeFocusRect")),
			LO(app_stub(&s, "DrawThemeFocusRect")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: DrawThemeFocusRect reads the rectangle in place and the Boolean, and its error reaches the program whole", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && shapes.calls == 1 && shapes.top == 1 && shapes.left == 2 && shapes.bottom == 3
			&& shapes.right == 4 && shapes.focus == 1 && rd32(&s, OUT(&s)) == 0xFFFF88A0u && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
		snprintf(what, sizeof what, "%s: the call was between its own pair of syncs and outside the engine", label);
		CHECK(what, shapes.before == 1 && shapes.after == 1 && shapes.before_at_call == 1 && shapes.after_at_call == 0 && lock_probe.finished == 1);
	}
	teardown(&s);
}

/* The Navigation Services imports take the C frame (GUESS C143): the parameters as longs above the return address, the result in D0 whole, and the callee pops
   the parameters and the return address. D4 = SP before the pushes, D5 = SP after the call, D3 = D0. */
static void check_navigation_imports(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];

	memset(&shapes, 0, sizeof shapes);
	memset(&nav_dispose, 0, sizeof nav_dispose);
	memset(&lock_probe, 0, sizeof lock_probe);
	if (import_setup(&s, model, label)) {
		const uint32_t reply = OUT(&s) + 0x200;
		uint32_t at = APP(&s);
		const uint32_t stub = nav_stub(&s, "NavDisposeReply");

		s.l.mirror.screen_before = count_before;
		s.l.mirror.screen_after = count_after;
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		lock_probe.armed = 1;
		wr32(&s, reply + 6, 0x61646472u);   /* the selection's descriptorType and dataHandle */
		wr32(&s, reply + 10, 0x00AB0000u);
		wr32(&s, reply + 20, 0xCAFEF00Du);  /* what follows the 20 bytes of the 68k record */
		EMIT(&s, at, 0x280F, 0x2F3C, HI(reply), LO(reply), 0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x2600);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: NavDisposeReply reads its pointer as a long and calls Darling's once, between the mirror's two syncs, outside the engine", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && nav_dispose.calls == 1 && nav_dispose.type == 0x61646472u
			&& nav_dispose.handle == 0x00AB0000u && shapes.before_at_call == 1 && shapes.after_at_call == 0 && shapes.before == 1
			&& shapes.after == 1 && lock_probe.finished == 1);
		snprintf(what, sizeof what, "%s: its OSErr is in D0 (the low word), not in a result space", label);
		CHECK(what, (rd32(&s, OUT(&s)) & 0xFFFFu) == 0xFF80u);
		snprintf(what, sizeof what, "%s: the callee pops the long and the return address: SP is as before the push", label);
		CHECK(what, rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
		snprintf(what, sizeof what, "%s: the 20 bytes of the reply are cleared and the long after them is untouched", label);
		CHECK(what, rd32(&s, reply + 6) == 0 && rd32(&s, reply + 10) == 0 && rd32(&s, reply + 20) == 0xCAFEF00Du);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		const uint32_t options = REGS(&s) + 0x2000;  /* 1554 bytes: clear of the code at APP and the pool at POOL */
		uint32_t at = APP(&s);
		const uint32_t stub = nav_stub(&s, "NavGetDefaultDialogOptions");

		wr32(&s, options + 1554, 0xCAFEF00Du);  /* after the 1554 bytes of the 68k record, where Darling's record has 16 more */
		EMIT(&s, at, 0x280F, 0x2F3C, HI(options), LO(options), 0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x2600);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: NavGetDefaultDialogOptions fills the 68k record (flags 0xE4), answers noErr in D0 and leaves the long after it", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, OUT(&s)) == 0 && rd32(&s, options + 2) == 0x000000E4u
			&& rd32(&s, options + 1554) == 0xCAFEF00Du);
		snprintf(what, sizeof what, "%s: it pops one long and the return address", label);
		CHECK(what, rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		uint32_t at = APP(&s);
		const uint32_t stub = nav_stub(&s, "NavLibraryVersion");

		EMIT(&s, at, 0x280F, 0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x2600);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: NavLibraryVersion, with no parameter, has the whole version long in D0 and pops only the return address", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, OUT(&s)) == 0x00000100u && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
	}
	teardown(&s);
}

/* A classic 68k routine of the MenuTitleDrawingUPP and MenuItemDrawingUPP type (Pascal: rect pointer, depth, Boolean, SInt32 data; the last one nearest
   the return address), which writes what it was given to base: the data, depth, the Boolean's slot, the 8 bytes its rectangle points at, the
   rectangle's address, and counts its calls. */
static void put_menu_callee(struct sc *s, uint32_t at, uint32_t base)
{
	EMIT(s, at, 0x206F, 0x000C, 0x23EF, 0x0004, HI(base), LO(base), 0x33EF, 0x000A, HI(base + 4), LO(base + 4), 0x33EF, 0x0008, HI(base + 6), LO(base + 6),
		0x23D0, HI(base + 8), LO(base + 8), 0x23E8, 0x0004, HI(base + 12), LO(base + 12), 0x23C8, HI(base + 16), LO(base + 16),
		0x52B9, HI(base + 20), LO(base + 20), 0x4E75);
}

#define CBK_OUT(s) (OUT(s) + 0x300)   /* where a callee writes: one block of 0x20 bytes for each */
#define RECT_A(s) (OUT(s) + 0x500)
#define RECT_B(s) (OUT(s) + 0x510)

static int callee_got(const struct sc *s, uint32_t base, uint32_t data, uint32_t rect_at, uint32_t rect_hi, uint32_t rect_lo)
{
	return rd32(s, base) == data && rd16(s, base + 4) == 8 && rd16(s, base + 6) == 0x0100 && rd32(s, base + 8) == rect_hi && rd32(s, base + 12) == rect_lo
		&& rd32(s, base + 16) != rect_at && rd32(s, base + 20) == 1;
}

static void check_menu_callbacks(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];
	enum { N = 9 };
	uint32_t at, i;

	/* the rectangle the routine gets is a copy in guest memory: a callee that only records A0, so that a dropped copy fails by name before anything dereferences it */
	memset(&cbk, 0, sizeof cbk);
	if (import_setup(&s, model, label)) {
		const uint32_t got = CBK_OUT(&s) + 16;
		uint32_t routine = APP(&s) + 0x400, addr;
		const uint8_t *p;

		{ uint32_t w = routine; EMIT(&s, w, 0x206F, 0x000C, 0x23C8, HI(got), LO(got), 0x4E75); }
		wr32(&s, got, 0);
		wr32(&s, RECT_A(&s), 0x00010002u), wr32(&s, RECT_A(&s) + 4, 0x00030004u);
		wr32(&s, RECT_B(&s), 0x00050006u), wr32(&s, RECT_B(&s) + 4, 0x00070008u);
		at = APP(&s);
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(RECT_A(&s)), LO(RECT_A(&s)), 0x2F3C, HI(RECT_B(&s)), LO(RECT_B(&s)), 0x3F3C, 2, 0x2F3C, 0, 0x1234, 0x2F3C, HI(routine),
			LO(routine), 0x2F3C, 0, 0x5678, 0x4EB9, HI(app_stub(&s, "DrawThemeMenuTitle")), LO(app_stub(&s, "DrawThemeMenuTitle")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		run_at(&s, APP(&s));
		addr = rd32(&s, got);
		p = eng_at((struct eng *)&s, addr, 8);
		snprintf(what, sizeof what, "%s: the rectangle the routine got is a guest copy", label);
		CHECK(what, p != NULL && addr != RECT_B(&s) && classic_get32(p) == 0x00050006u && classic_get32(p + 4) == 0x00070008u);
	}
	teardown(&s);

	/* DrawThemeMenuTitle with a classic 68k routine as the MenuTitleDrawingUPP */
	memset(&cbk, 0, sizeof cbk);
	if (import_setup(&s, model, label)) {
		const uint32_t routine = APP(&s) + 0x400;

		put_menu_callee(&s, routine, CBK_OUT(&s));
		wr32(&s, RECT_A(&s), 0x00010002u), wr32(&s, RECT_A(&s) + 4, 0x00030004u);
		wr32(&s, RECT_B(&s), 0x00050006u), wr32(&s, RECT_B(&s) + 4, 0x00070008u);
		at = APP(&s);
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(RECT_A(&s)), LO(RECT_A(&s)), 0x2F3C, HI(RECT_B(&s)), LO(RECT_B(&s)), 0x3F3C, 2, 0x2F3C, 0, 0x1234, 0x2F3C, HI(routine),
			LO(routine), 0x2F3C, 0, 0x5678, 0x4EB9, HI(app_stub(&s, "DrawThemeMenuTitle")), LO(app_stub(&s, "DrawThemeMenuTitle")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: DrawThemeMenuTitle gets the two rectangles in place, the state, the attributes and the data from the frame", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && cbk.calls == 1 && cbk.bar_or_menu == eng_host(&s, RECT_A(&s))
			&& cbk.rect == eng_host(&s, RECT_B(&s)) && cbk.state == 2 && cbk.attributes == 0x1234 && cbk.data == 0x5678 && rd32(&s, OUT(&s)) == 0);
		snprintf(what, sizeof what, "%s: the 68k routine is bound to a native thunk, not handed on as its address", label);
		CHECK(what, cbk.proc != NULL && (uintptr_t)cbk.proc != routine && cbk.called_back == 1);
		snprintf(what, sizeof what, "%s: the 68k routine ran with its Pascal frame in order (data, depth, color flag in the high byte) and a copy of the rectangle", label);
		CHECK(what, callee_got(&s, CBK_OUT(&s), 0x5678, RECT_B(&s), 0x00050006u, 0x00070008u));
	}
	teardown(&s);

	/* a NIL procedure stays NIL */
	memset(&cbk, 0, sizeof cbk);
	cbk.observe_only = 1;
	if (import_setup(&s, model, label)) {
		put_menu_callee(&s, APP(&s) + 0x400, CBK_OUT(&s));
		wr32(&s, RECT_A(&s), 1), wr32(&s, RECT_A(&s) + 4, 2);
		at = APP(&s);
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(RECT_A(&s)), LO(RECT_A(&s)), 0x2F3C, HI(RECT_A(&s)), LO(RECT_A(&s)), 0x3F3C, 0, 0x2F3C, 0, 0, 0x2F3C, 0, 0,
			0x2F3C, 0, 0, 0x4EB9, HI(app_stub(&s, "DrawThemeMenuTitle")), LO(app_stub(&s, "DrawThemeMenuTitle")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: a NIL MenuTitleDrawingUPP reaches Darling's function as NULL and no routine runs", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && cbk.calls == 1 && cbk.proc == NULL && cbk.called_back == 0 && rd32(&s, CBK_OUT(&s) + 20) == 0);
	}
	teardown(&s);

	/* DrawThemeMenuItem with nine different routines in one run: more than the pool of 8 thunks of the type. The pool does not fail when it is full: a
	   thunk is held for the length of one call, so the one bound longest ago is given to the ninth routine, and each call runs its own routine */
	memset(&cbk, 0, sizeof cbk);
	if (import_setup(&s, model, label)) {
		wr32(&s, RECT_A(&s), 0x00010002u), wr32(&s, RECT_A(&s) + 4, 0x00030004u);
		wr32(&s, RECT_B(&s), 0x00050006u), wr32(&s, RECT_B(&s) + 4, 0x00070008u);
		at = APP(&s);
		for (i = 0; i < N; i++) {
			const uint32_t routine = APP(&s) + 0x400 + 0x40 * i;

			put_menu_callee(&s, routine, CBK_OUT(&s) + 0x20 * i);
			EMIT(&s, at, 0x42A7, 0x2F3C, HI(RECT_A(&s)), LO(RECT_A(&s)), 0x2F3C, HI(RECT_B(&s)), LO(RECT_B(&s)), 0x3F3C, 0xFFF0 + i, 0x3F3C, 100 + i, 0x3F3C, 3,
				0x3F3C, 0x0100, 0x2F3C, HI(routine), LO(routine), 0x2F3C, 0, 0x9000 + i, 0x4EB9, HI(app_stub(&s, "DrawThemeMenuItem")),
				LO(app_stub(&s, "DrawThemeMenuItem")), 0x588F);
		}
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: DrawThemeMenuItem passes its two signed words, two unsigned words and the data on, nine times", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && cbk.calls == N && cbk.top == -16 + 8 && cbk.bottom == 108 && cbk.state == 3 && cbk.type == 0x0100
			&& cbk.data == 0x9008u && cbk.called_back == N);
		for (i = 0; i < N; i++) {
			snprintf(what, sizeof what, "%s: nine routines, each bound in turn, ran once each with its own data (routine %u)", label, i);
			CHECK(what, callee_got(&s, CBK_OUT(&s) + 0x20 * i, 0x9000 + i, RECT_B(&s), 0x00050006u, 0x00070008u));
		}
	}
	teardown(&s);
}

/* the region shapes: the handle is the program's own, read and written in place (a master pointer to a region record: size, then the bounding box) */
static void check_region_handles(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];

	memset(&cbk, 0, sizeof cbk);
	if (import_setup(&s, model, label)) {
		const uint32_t handle = OUT(&s) + 0x600, rgn = OUT(&s) + 0x610, menu = OUT(&s) + 0x620;
		uint32_t at = APP(&s);

		wr32(&s, handle, rgn);
		wr16(&s, rgn, 10), wr32(&s, rgn + 2, 0x000A0014u), wr32(&s, rgn + 6, 0x001E0028u);
		wr32(&s, menu, 0x00110022u), wr32(&s, menu + 4, 0x00330044u);
		/* DrawThemeFocusRegion(h, true) */
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(handle), LO(handle), 0x3F3C, 0xA5A5, 0x548F, 0x1F3C, 1, 0x4EB9, HI(app_stub(&s, "DrawThemeFocusRegion")),
			LO(app_stub(&s, "DrawThemeFocusRegion")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: DrawThemeFocusRegion follows the program's handle to its region and reads the box and the Boolean", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && cbk.calls == 1 && cbk.focus == 1 && cbk.bbox[0] == 10 && cbk.bbox[1] == 20 && cbk.bbox[2] == 30 && cbk.bbox[3] == 40
			&& rd32(&s, OUT(&s)) == 0);
	}
	teardown(&s);

	memset(&cbk, 0, sizeof cbk);
	if (import_setup(&s, model, label)) {
		const uint32_t handle = OUT(&s) + 0x600, rgn = OUT(&s) + 0x610, menu = OUT(&s) + 0x620;
		uint32_t at = APP(&s);

		wr32(&s, handle, rgn);
		wr16(&s, rgn, 10), wr32(&s, rgn + 2, 0), wr32(&s, rgn + 6, 0);
		wr32(&s, menu, 0x00110022u), wr32(&s, menu + 4, 0x00330044u);
		/* GetThemeMenuBackgroundRegion(&menu, 1, h) */
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(menu), LO(menu), 0x3F3C, 1, 0x2F3C, HI(handle), LO(handle), 0x4EB9, HI(app_stub(&s, "GetThemeMenuBackgroundRegion")),
			LO(app_stub(&s, "GetThemeMenuBackgroundRegion")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: GetThemeMenuBackgroundRegion writes the box into the region the program's handle names", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && cbk.calls == 1 && cbk.type == 1 && rd32(&s, rgn + 2) == 0x00110022u && rd32(&s, rgn + 6) == 0x00330044u
			&& rd16(&s, rgn) == 10);
		snprintf(what, sizeof what, "%s: the handle still holds the master pointer, so the program's region is the same one", label);
		CHECK(what, rd32(&s, handle) == rgn && rd32(&s, OUT(&s)) == 0 && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);
}

static void check_mm_imports(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];
	uint32_t made;

	/* CallUniversalProc of a descriptor of a CFM-68K vector, A5 cleared: the callee loads its own from the vector, gets A1 = vector + 4 and its
	   two parameters as C longs, and returns the sum in D0; CallUniversalProc takes only the return address off, the caller the four longs */
	if (import_setup(&s, model, label)) {
		put_descriptor(&s, DESC(&s), C_LONGS_TO_LONG, VEC(&s));
		put_cup_caller(&s, DESC(&s), C_LONGS_TO_LONG, 1);
		snprintf(what, sizeof what, "%s: CallUniversalProc runs a CFM-68K routine, which sets its own A5 from the vector", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, WORLD_A5(&s) + 4) == WORLD_A5(&s)
			&& rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4);
		snprintf(what, sizeof what, "%s: it gets the parameters first nearest and the result comes back in D0", label);
		CHECK(what, rd32(&s, WORLD_A5(&s) + 12) == 1 && rd32(&s, WORLD_A5(&s) + 16) == 2 && rd32(&s, OUT(&s)) == 3);
		snprintf(what, sizeof what, "%s: CallUniversalProc leaves its parameters to the caller (variadic): SP is 16 below after the call, balanced after the pop", label);
		CHECK(what, rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 16);
	}
	teardown(&s);

	/* a routine of another convention than C: the caller's longs become the routine's own frame (a Pascal word to word routine) */
	if (import_setup(&s, model, label)) {
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);  /* result = parameter + 1 */
		put_cup_caller(&s, CB_B(&s), WORD_TO_WORD, 41);
		snprintf(what, sizeof what, "%s: CallUniversalProc of a bare 68k pointer calls it with the frame its procInfo names", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 42 && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 16);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		put_new_caller(&s, VEC(&s), C_LONGS_TO_LONG, 0);
		snprintf(what, sizeof what, "%s: NewRoutineDescriptor returns a descriptor of the vector and pops its parameters", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && (made = rd32(&s, OUT(&s))) != 0 && rd32(&s, made) == 0xAAFE0700
			&& rd32(&s, made + 12) == C_LONGS_TO_LONG && rd32(&s, made + 20) == VEC(&s) && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		uint32_t at = APP(&s);

		/* made = NewRoutineDescriptor(VEC, C_LONGS_TO_LONG, 0); then CallUniversalProc(made, C_LONGS_TO_LONG, 1, 2): the app's own round trip */
		const uint32_t nrd = import_stub(&s, CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR), cup = import_stub(&s, CLASSIC_MM_CALL_UNIVERSAL_PROC);

		EMIT(&s, at, 0x42A7, 0x2F3C, HI(VEC(&s)), LO(VEC(&s)), 0x2F3C, 0, C_LONGS_TO_LONG, 0x3F3C, 0, 0x4EB9, HI(nrd), LO(nrd),  /* the isa is a word */
			0x261F, 0x280F,  /* MOVE.L (A7)+,D3; MOVE.L A7,D4 */
			0x2F3C, 0, 2, 0x2F3C, 0, 1, 0x2F3C, 0, C_LONGS_TO_LONG, 0x2F03, 0x9BCD,  /* the longs, then the descriptor (D3) */
			0x4EB9, HI(cup), LO(cup), 0x2A0F, 0x4FEF, 0x0010, 0x2600);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: a descriptor that NewRoutineDescriptor made is called through CallUniversalProc: the callee ran with its own A5 and gave 3", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 3 && rd32(&s, WORLD_A5(&s) + 4) == WORLD_A5(&s)
			&& rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		put_new_caller(&s, 0, 0xF, 99);
		snprintf(what, sizeof what, "%s: NewRoutineDescriptor of NULL returns NULL before the procInfo or the ISA is looked at", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 0 && pool_next == 0);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		put_new_caller(&s, VEC(&s), C_LONGS_TO_LONG, 1);
		snprintf(what, sizeof what, "%s: NewRoutineDescriptor of a PowerPC routine (kPowerPCISA) returns a descriptor whose record has ISA 1 (GUESS C157)", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && (made = rd32(&s, OUT(&s))) != 0 && rd32(&s, made) == 0xAAFE0700
			&& rd32(&s, made + 12) == C_LONGS_TO_LONG && (rd16(&s, made + 16) & 0xFF) == 1 && rd32(&s, made + 20) == VEC(&s)
			&& rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		uint32_t at = APP(&s);

		/* DisposeRoutineDescriptor(upp): a Pascal procedure, which pops its one parameter and leaves nothing */
		const uint32_t dispose = import_stub(&s, CLASSIC_MM_DISPOSE_ROUTINE_DESCRIPTOR);

		EMIT(&s, at, 0x280F, 0x2F3C, HI(DESC(&s)), LO(DESC(&s)), 0x4EB9, HI(dispose), LO(dispose), 0x2A0F, 0x7600);  /* D5 = SP after the call; MOVEQ #0,D3 */
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: DisposeRoutineDescriptor returns with its parameter popped and nothing freed", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
	}
	teardown(&s);
}

/* _CodeFragmentDispatch (0xAA5A) through the run loop: the Pascal frame (result slot, parameters, selector word), the selector served by classic_cfm, and
   the stack as the trap leaves it. The fragments themselves are classic_cfm's own test; the engine proof is check_cfm_run. */
#define MARK(s) (OUT(s) + 0x20)  /* written by the code after the trap: set only when the trap returned to the program */

static void check_cfm_dispatch(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];

	/* CloseConnection(&id) of an ID nothing gave: fragConnectionIDNotFound (-2801) in the result slot, which the caller pops, the stack balanced */
	if (setup(&s, model)) {
		uint32_t at = APP(&s);

		wr32(&s, OUT(&s) + 16, 1234);
		EMIT(&s, at, 0x280F, 0x4267, 0x4879, HI(OUT(&s) + 16), LO(OUT(&s) + 16), 0x3F3C, 4, 0xAA5A, 0x23FC, 0, 1, HI(MARK(&s)), LO(MARK(&s)),
			0x4283, 0x361F, 0x2A0F);  /* the marker is written when the trap returns to the program */
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: CloseConnection of an unknown ID is -2801 in the result slot and leaves the stack balanced", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, OUT(&s)) == 0xF50Fu && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4)
			&& rd32(&s, OUT(&s) + 16) == 1234
			&& rd32(&s, MARK(&s)) == 1);
	}
	teardown(&s);

	/* selector 0 is not a routine of the Code Fragment Manager: the run ends and says so */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x4267, 0x3F3C, 0, 0xAA5A, 0x23FC, 0, 1, HI(MARK(&s)), LO(MARK(&s)), 0x4E75);
		snprintf(what, sizeof what, "%s: selector 0 ends the run with a message, and nothing after the trap runs", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "selector 0") && said(&s, "CodeFragmentDispatch")
			&& rd32(&s, MARK(&s)) == 0);
	}
	teardown(&s);

	/* GetDiskFragment is not served: the run ends naming it */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x4267, 0x3F3C, 2, 0xAA5A, 0x23FC, 0, 1, HI(MARK(&s)), LO(MARK(&s)), 0x4E75);
		snprintf(what, sizeof what, "%s: GetDiskFragment ends the run naming it, and nothing after the trap runs", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "GetDiskFragment") && said(&s, "not served") && rd32(&s, MARK(&s)) == 0);
	}
	teardown(&s);
}

/* The routine of an interrupt task: records the interrupt mask it runs with (OUT+4, the SR word) and its task (A0) in OUT */
static void put_irq_routine(struct sc *s, uint32_t at, uint32_t out)
{
	PUT(s, at, 0x40C0, 0x33C0, HI(out + 4), LO(out + 4), 0x23C8, HI(out), LO(out), 0x4E75);
}

/* the application: set the status register, one SysBeep(`beep`), clear the mask, then spin until the long at `wait_at` is not zero (OUT+0x10 is
   set if it never is); RTS */
static void put_irq_app(struct sc *s, uint16_t sr, uint16_t beep, uint32_t wait_at)
{
	uint32_t at = APP(s);

	PUT(s, at, 0x46FC, sr, 0x3F3C, beep, 0xA9C8, 0x46FC, 0x2000);
	at += 14;
	/* MOVE.L #64M,D1; loop: TST.L wait_at; BNE.S done; SUBQ.L #1,D1; BNE.S loop; MOVE.L #1,fail; done: RTS. A wait that is never over leaves
	   the fail marker, which the cases check, instead of hanging */
	PUT(s, at, 0x223C, 0x0400, 0x0000, 0x4AB9, HI(wait_at), LO(wait_at), 0x660E, 0x5381, 0x66F4,
		0x23FC, 0x0000, 0x0001, HI(OUT(s) + 0x10), LO(OUT(s) + 0x10), 0x4E75);
}

static void irq_reset(struct sc *s)
{
	memset((void *)&irq, 0, sizeof irq);
	irq.proc = CB_B(s);
	wr32(s, OUT(s), 0);
	wr32(s, OUT(s) + 4, 0);
	wr32(s, OUT(s) + 0x10, 0);
	s->l.img.sr = 0x2000;
}

/* Waits (at most 3 s) for the interrupt thread k, which a failed case may leave waiting for good */
static int irq_joined(unsigned k)
{
	unsigned i;

	for (i = 0; i < 300 && !irq.done[k]; i++)
		usleep(10000);
	if (irq.done[k])
		pthread_join(irq.th[k], NULL);
	return irq.done[k];
}

static void check_irq(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];

	/* the status register at a POLL and inside a trap, the interrupt-level 7 mask: nothing runs while the application masks interrupts, a
	   plain call68k does, and the task runs with mask 1 once the application lowers the mask */
	if (setup(&s, model)) {
		irq_reset(&s);
		irq.plain_arg = 0x2222;
		irq.plain_proc = CB_A(&s);
		put_irq_routine(&s, CB_A(&s), OUT(&s) + 8);
		put_irq_routine(&s, CB_B(&s), OUT(&s));
		put_irq_app(&s, 0x2700, 9, OUT(&s));
		snprintf(what, sizeof what, "%s: the interrupt task runs once the application lowers the mask", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && irq_joined(0) && irq.why[0] == NULL && rd32(&s, OUT(&s)) == 0x1111 && rd32(&s, OUT(&s) + 0x10) == 0);
		snprintf(what, sizeof what, "%s: not while the application, inside a trap, had the mask at 7", label);
		CHECK(what, !irq.in_trap[0]);
		snprintf(what, sizeof what, "%s: a plain call68k is not held back by the mask, and runs with the application's", label);
		CHECK(what, irq.plain_in_trap && rd32(&s, OUT(&s) + 8) == 0x2222 && (rd16(&s, OUT(&s) + 12) & 0x0700) == 0x0700);
		snprintf(what, sizeof what, "%s: the task runs with mask 1 (SR bits 8 to 10)", label);
		CHECK(what, (rd16(&s, OUT(&s) + 4) & 0x0700) == 0x0100);
	}
	teardown(&s);

	/* mask 0 at the trap: the task runs at once */
	if (setup(&s, model)) {
		irq_reset(&s);
		irq.positive[0] = 1;
		put_irq_routine(&s, CB_B(&s), OUT(&s));
		put_irq_app(&s, 0x2000, 9, OUT(&s));
		snprintf(what, sizeof what, "%s: with the mask at 0 the task runs inside the trap", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && irq_joined(0) && irq.in_trap[0] && rd32(&s, OUT(&s)) == 0x1111 && rd32(&s, OUT(&s) + 0x10) == 0);
	}
	teardown(&s);

	/* a task removed while it waited (go says no) is not run after the mask goes down, and the call returns */
	if (setup(&s, model)) {
		irq_reset(&s);
		irq.cancel = 1;
		irq.flag_at = OUT(&s) + 8;
		wr32(&s, OUT(&s) + 8, 0);
		put_irq_routine(&s, CB_B(&s), OUT(&s));
		put_irq_app(&s, 0x2700, 9, OUT(&s) + 8);
		snprintf(what, sizeof what, "%s: a cancelled task does not run when the mask goes down, and its call returns", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && irq_joined(0) && irq.why[0] == NULL && rd32(&s, OUT(&s)) == 0 && !irq.in_trap[0] && rd32(&s, OUT(&s) + 0x10) == 0);
	}
	teardown(&s);

	/* a mask raised inside a callback lives in the nested register block: it blocks the task until the callback returns */
	if (setup(&s, model)) {
		irq_reset(&s);
		irq.nested = CB_A(&s);
		put_irq_routine(&s, CB_B(&s), OUT(&s));
		PUT(&s, CB_A(&s), 0x46FC, 0x2700, 0x3F3C, 0x0009, 0xA9C8, 0x4E75);  /* raise the mask; SysBeep(9); RTS */
		put_irq_app(&s, 0x2000, 10, OUT(&s));
		snprintf(what, sizeof what, "%s: a mask raised inside a callback blocks the task, which runs after the callback returned", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && irq_joined(0) && !irq.in_trap[0] && rd32(&s, OUT(&s)) == 0x1111 && rd32(&s, OUT(&s) + 0x10) == 0);
	}
	teardown(&s);

	/* the run ends while a task waits for the mask: the run ends, the waiting thread comes back without running the routine, and the engine did not
	   go while that thread held it (it would wait on a lock that is gone) */
	if (setup(&s, model)) {
		unsigned i;

		irq_reset(&s);
		put_irq_routine(&s, CB_B(&s), OUT(&s));
		PUT(&s, APP(&s), 0x46FC, 0x2700, 0x3F3C, 14, 0xA9C8, 0x4E75);  /* mask 7; SysBeep(14); RTS */
		gate_run_over = 0;
		snprintf(what, sizeof what, "%s: a run that ends while a task waits for the mask ends", label);
		CHECK(what, run_at(&s, APP(&s)) == 0);
		gate_run_over = 1;
		for (i = 0; i < 300 && !gate_done; i++)
			usleep(10000);
		snprintf(what, sizeof what, "%s: and the waiting thread returned without running the routine", label);
		CHECK(what, gate_done && rd32(&s, OUT(&s)) == 0);
		snprintf(what, sizeof what, "%s: the run did not end before the thread let go of the environment", label);
		CHECK(what, !gate_late);
	}
	teardown(&s);

	/* a task that is inside a trap runs with mask 1: a second task waits for it to return */
	if (setup(&s, model)) {
		irq_reset(&s);
		irq.proc = CB_A(&s);
		irq.proc2 = CB_B(&s);
		put_irq_routine(&s, CB_B(&s), OUT(&s));
		PUT(&s, CB_A(&s), 0x3F3C, 0x0009, 0xA9C8, 0x4E75);  /* SysBeep(9) (starts the second task); RTS */
		put_irq_app(&s, 0x2000, 9, OUT(&s));
		snprintf(what, sizeof what, "%s: a second task waits while the first is inside a trap, then runs", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && irq_joined(0) && irq_joined(1) && !irq.in_trap[1]
			&& rd32(&s, OUT(&s)) == 0x3333 && rd32(&s, OUT(&s) + 0x10) == 0);
	}
	teardown(&s);
}

/* A routine that is called back between two slices of the application's run, when the last instruction of the slice was a STOP, was traced
   or raised an FPU exception: all three are the application's, and the routine's block, a copy of the application's, does not get them. GetKeys, which the run
   loop calls after each slice, calls the routine: on the engine's thread, or on another thread, which gets the
   engine when the run loop lets go of it right after. */
enum slice_call { SLICE_CALL, SLICE_CALL_THREAD, SLICE_CALLS };
static struct {
	enum slice_call how;
	int called;
	const char *why;
	pthread_t th;
	volatile int started;
	unsigned map;       /* the index of the application's register block in the host's maps: the first that classic_run makes */
	uint32_t pc;        /* what the block held at the first poll */
	uint16_t pending;
} slice;

static void *slice_thread(void *p)
{
	uint32_t arg = 0, result;
	struct classic_launch *l = &current->l;

	(void)p;
	slice.started = 1;
	slice.why = l->env.call68k(l->env.call_ctx, CB_B(current), IRQ_PROC_INFO, &arg, NULL, 0, &result);
	return NULL;
}

static void slice_hook(void)
{
	uint32_t arg = 0, result;
	struct classic_launch *l = &current->l;

	if (slice.called || l->env.call68k == NULL)
		return;
	slice.called = 1;
	slice.pc = rd32(current, current->e.host.maps[slice.map].at + (uint32_t)offsetof(struct m68k_regs, pc));
	slice.pending = rd16(current, current->e.host.maps[slice.map].at + (uint32_t)offsetof(struct m68k_regs, pending));
	if (slice.how == SLICE_CALL)
		slice.why = l->env.call68k(l->env.call_ctx, CB_B(current), IRQ_PROC_INFO, &arg, NULL, 0, &result);
	else if (pthread_create(&slice.th, NULL, slice_thread, NULL) == 0)
		waited(&slice.started, 1);  /* and 100 ms for it to wait for the engine; when it is later than that, the application waits for the routine */
}

enum slice_end { SLICE_TRACED, SLICE_STOP, SLICE_FPU, SLICE_ENDS };

static void check_slice_end(enum classic_model model, const char *label)
{
	static const char *const hows[SLICE_CALLS] = { "a routine", "a routine on another thread" };
	static struct sc s;
	char what[200];
	int how, end;

	for (how = 0; how < SLICE_CALLS; how++)
		for (end = 0; end < SLICE_ENDS; end++) {
			const int stop = end == SLICE_STOP, fpu = end == SLICE_FPU;
			uint32_t at, trace, loops, taken, i;

			if (stop && how == SLICE_CALL_THREAD)
				continue;  /* the run ends with the STOP, so a thread that is late would find it over */
			if (fpu && model == CLASSIC_MODEL_68000)
				continue;
			if (setup(&s, model)) {
				at = APP(&s);
				trace = at + 0x200;
				for (i = 0; i < 0x30; i += 4)
					wr32(&s, OUT(&s) + i, 0);
				s.l.img.sr = 0x2000;
				/* the trace handler: counts in OUT+0x20 and stores the pc of the frame in OUT+0x24; RTE */
				PUT(&s, trace, 0x52B9, HI(OUT(&s) + 0x20), LO(OUT(&s) + 0x20), 0x23EF, 2, HI(OUT(&s) + 0x24), LO(OUT(&s) + 0x24), 0x4E73);
				/* FNOP, or NOP; NOP; MOVE.L #$1234,OUT; RTS */
				PUT(&s, CB_B(&s), fpu ? 0xF280 : 0x4E71, fpu ? 0 : 0x4E71, 0x23FC, 0, 0x1234, HI(OUT(&s)), LO(OUT(&s)), 0x4E75);
				/* MOVE.L #trace,($24).W or, for the FPU's DZ, ($C8).W; MOVE.W #n,D1; DBRA D1,*: the slice has room for the STOP, or for the two
				   instructions of the else, or the three of the FPU */
				loops = CLASSIC_RUN_BUDGET - 2 - (stop ? 1 : fpu ? 3 : 2);
				PUT(&s, at, 0x21FC, HI(trace), LO(trace), fpu ? 0x00C8 : 0x0024, 0x323C, (uint16_t)(loops - 1), 0x51C9, 0xFFFE);
				at += 16;
				taken = at + (fpu ? 44 : 8);
				if (stop)
					PUT(&s, at, 0x4E72, 0x2000, 0x4E75);
				else if (fpu)  /* FMOVE.L #$400,FPCR; FMOVE.L #1,FP0; FDIV.L #0,FP0; wait for OUT as below; FNOP; RTS */
					PUT(&s, at, 0xF23C, 0x9000, 0, 0x0400, 0xF23C, 0x4000, 0, 1, 0xF23C, 0x4020, 0, 0,
						0x223C, 0x0400, 0x0000, 0x4AB9, HI(OUT(&s)), LO(OUT(&s)), 0x6604, 0x5381, 0x66F4, 0x4E71, 0xF280, 0, 0x4E75);
				else  /* MOVE #$A000,SR; MOVE #$2000,SR, which is traced and clears T1, so that the routine does not start with T1; then wait for OUT */
					PUT(&s, at, 0x46FC, 0xA000, 0x46FC, 0x2000, 0x223C, 0x0400, 0x0000, 0x4AB9, HI(OUT(&s)), LO(OUT(&s)), 0x6604, 0x5381, 0x66F4, 0x4E75);
				memset(&slice, 0, sizeof slice);
				slice.how = (enum slice_call)how;
				slice.map = s.e.host.nmaps;
				ev.keys_hook = slice_hook;
				i = (uint32_t)run_at(&s, APP(&s));
				ev.keys_hook = NULL;
				if (how == SLICE_CALL_THREAD && slice.started)
					pthread_join(slice.th, NULL);
				snprintf(what, sizeof what, "%s: %s: the slice ends right after the instruction that it is for", label, hows[how]);
				CHECK(what, slice.called && slice.pc == at + (stop ? 4 : fpu ? 24 : 8)
					&& slice.pending == (stop ? M68K_PENDING_STOP : fpu ? 50 << 8 : M68K_PENDING_TRACE));
				if (stop) {
					snprintf(what, sizeof what, "%s: %s after a slice that ends with STOP runs, and the application is stopped still", label, hows[how]);
					CHECK(what, i == CLASSIC_EXIT_FAILURE && said(&s, "executed STOP") && slice.called && slice.why == NULL
						&& rd32(&s, OUT(&s)) == 0x1234 && rd32(&s, OUT(&s) + 0x20) == 0);
				} else {
					snprintf(what, sizeof what, "%s: %s after a slice whose last instruction %s runs, and the exception is the application's", label,
						hows[how], fpu ? "raises an FPU exception" : "is traced");
					CHECK(what, i == 0 && slice.called && slice.why == NULL && rd32(&s, OUT(&s)) == 0x1234 && rd32(&s, OUT(&s) + 0x20) == 1
						&& rd32(&s, OUT(&s) + 0x24) == taken);
				}
			}
			teardown(&s);
		}
}

/* A thread that outlives its run must not feed a later run its state. Two runs from this one function, so that classic_run's frame (and with it
   the run structure) is at the same address in both. In run 1 the keeper thread calls a routine, which gives it a state whose registers are
   mapped in run 1's host; the host goes with the run. Variant 1: the keeper ends in run 2 and a thread of run 2 calls a routine (it must not
   be handed the keeper's state). Variant 2: the keeper calls again in run 2, and ends after it. */
static void check_tstate_lifetime(enum classic_model model, const char *label, int variant)
{
	static struct sc s;
	char what[160];
	int rc1 = -1, rc2 = -1;

	if (!setup(&s, model))
		return;
	memset((void *)&tl, 0, sizeof tl);
	irq_reset(&s);
	put_irq_routine(&s, CB_B(&s), OUT(&s));
	PUT(&s, APP(&s), 0x3F3C, 17, 0xA9C8, 0x4E75);  /* SysBeep(17); RTS */
	rc1 = run_at(&s, APP(&s));
	teardown(&s);
	if (setup(&s, model)) {
		irq_reset(&s);
		put_irq_routine(&s, CB_B(&s), OUT(&s));
		PUT(&s, APP(&s), 0x3F3C, variant == 1 ? 18 : 19, 0xA9C8, 0x4E75);
		rc2 = run_at(&s, APP(&s));
		teardown(&s);
	}
	tl.cmd = KEEP_EXIT;
	if (!tl.joined)
		pthread_join(tl.keeper, NULL);
	snprintf(what, sizeof what, "%s: the thread that outlives a run: both runs end, and the keeper's call in run 1 ran (variant %d)", label, variant);
	CHECK(what, rc1 == 0 && rc2 == 0 && tl.why1 == NULL && tl.out1 == 0x1111u);
	snprintf(what, sizeof what, "%s: both runs map the same address for the first state, so the check tests what it means to (variant %d)", label, variant);
	CHECK(what, tl.next1 == tl.next2 && tl.next1 != 0);
	if (variant == 1) {
		snprintf(what, sizeof what, "%s: a foreign thread that outlived the run: its exit does not feed run 2 a stale state", label);
		CHECK(what, tl.second_why == NULL && tl.second_out == 0x1111u);
	} else {
		snprintf(what, sizeof what, "%s: the thread of run 1 calls again in run 2 on a state of run 2", label);
		CHECK(what, tl.why2 == NULL && tl.out2 == 0x1111u);
	}
}

/* A routine called back after the run ended (a thread that held the gate through the end) is refused, and does not run */
static void check_call_after_end(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];
	int rc;

	if (!setup(&s, model))
		return;
	memset((void *)&late, 0, sizeof late);
	irq_reset(&s);
	late.proc = CB_B(&s);
	put_irq_routine(&s, CB_B(&s), OUT(&s));
	PUT(&s, APP(&s), 0x3F3C, 20, 0xA9C8, 0x4E75);  /* SysBeep(20); RTS */
	rc = run_at(&s, APP(&s));
	snprintf(what, sizeof what, "%s: after the run ended, call68k says the run has ended and runs nothing", label);
	CHECK(what, rc == 0 && late.done && late.why != NULL && strstr(late.why, "has ended")
		&& rd32(&s, OUT(&s)) == 0);
	teardown(&s);
}

/* Overwrites the stack below the caller with a volatile loop, which is where classic_run's frame was; 1 when `at` lies in what it wrote */
static __attribute__((noinline)) int scribble(const void *at)
{
	volatile unsigned char dead[1u << 20];
	uintptr_t lo = (uintptr_t)dead, hi = lo + sizeof dead;
	size_t i;

	for (i = 0; i < sizeof dead; i++)
		dead[i] = 0;  /* zeros: a non-zero `ended` would make run_call68k return early and hide the bug */
	return (uintptr_t)at >= lo && (uintptr_t)at < hi;
}

/* A scenario that runs classic_run in a process of its own: posix_spawn of this program with a flag that main() handles first and exits with the
   scenario's result. A fork of this threaded test could inherit a lock (states_lock) held at that moment by a stray thread of an earlier check
   (a keeper or VBL thread leaving through tstate_release) and block on it until the alarm. The child's stderr comes back in msg, its wait status in
   *status; returns 0 when it could not be started. */
#define TM_ARG "--tm-scenario"
#define NM_ARG "--nm-scenario"
#define TM_REFUSED_ARG "--tm-refused-scenario"
#define SND_ARG "--snd-thunk-after-run"
#define NM_REFUSED_ARG "--nm-refused-scenario"
#define SCENARIO_ALARM 60

extern char **environ;

static const char *self_path(void)
{
#ifdef __APPLE__
	static char path[4096];
	uint32_t size = sizeof path;

	return _NSGetExecutablePath(path, &size) == 0 ? path : "";
#else
	return "/proc/self/exe";
#endif
}

static int run_self_scenario(const char *flag, int a, int b, int *status, char *msg, size_t msgsz)
{
	char *argv[] = { "classic_run_test", (char *)flag, NULL, NULL, NULL };
	char na[16], nb[16];
	int fds[2], started;
	posix_spawn_file_actions_t fa;
	ssize_t n = 0;
	pid_t pid = -1;

	*status = -1;  /* neither an exit nor a signal: a child that never ran must not read as a clean exit */
	msg[0] = 0;
	if (pipe(fds) != 0)
		return 0;
	snprintf(na, sizeof na, "%d", a);
	snprintf(nb, sizeof nb, "%d", b);
	argv[2] = na;
	argv[3] = nb;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, fds[1], 2);
	posix_spawn_file_actions_addclose(&fa, fds[0]);
	fflush(stdout);
	started = posix_spawn(&pid, self_path(), &fa, NULL, argv, environ) == 0;
	posix_spawn_file_actions_destroy(&fa);
	close(fds[1]);
	if (started) {
		char rest[256];
		ssize_t got;

		while (n < (ssize_t)msgsz - 1 && (got = read(fds[0], msg + n, msgsz - 1 - (size_t)n)) > 0)
			n += got;
		while (read(fds[0], rest, sizeof rest) > 0)  /* the child never blocks on a full pipe */
			;
		waitpid(pid, status, 0);
	}
	close(fds[0]);
	msg[n > 0 ? n : 0] = 0;
	return started;
}

/* "exit status 3", or "killed by signal 14" */
static const char *status_text(int st, char *buf, size_t sz)
{
	if (WIFSIGNALED(st))
		snprintf(buf, sz, "killed by signal %d", WTERMSIG(st));
	else if (WIFEXITED(st))
		snprintf(buf, sz, "exit status %d", WEXITSTATUS(st));
	else
		snprintf(buf, sz, "not started");
	return buf;
}

/* the check of a scenario that ran in a process of its own: it must have started and exited with `code`, and `extra` (about its stderr) must hold;
   on a failure the child's stderr is shown, which the parent otherwise swallows */
static void check_scenario(const char *what, int started, int st, int code, int extra, const char *msg)
{
	int f0 = failures;
	size_t n = strlen(msg);

	CHECK(what, started && WIFEXITED(st) && WEXITSTATUS(st) == code && extra);
	if (failures > f0) {
		char txt[40];

		printf("  the child: %s\n", status_text(st, txt, sizeof txt));
	}
	if (failures > f0 && n > 0) {
		while (n > 0 && (msg[n - 1] == '\n' || msg[n - 1] == ' '))
			n--;
		printf("  the child said: %.*s\n", (int)n, msg);
	}
}

static const char *model_label(int model)
{
	return model == CLASSIC_MODEL_68000 ? "68000" : "68030";
}

/* The Sound Manager's callback thread calls a thunk of the glue (classic_cb_invoke) with the environment it bound during the run, which names the
   run's frame: after classic_run returns the frame is dead, and the thunk must be refused before it touches it. The scenario runs in a process of
   its own (main, --snd-thunk-after-run): without the gate it crashes, and a fork of the threaded test could inherit a lock held by a stray thread. */
static int snd_thunk_scenario(enum classic_model model)
{
	static struct sc s;
	uint32_t arg = 7;
	int in_range, rc = -1, f0 = failures;

	alarm(5);
	if (setup(&s, model)) {
		memset(&snd, 0, sizeof snd);
		PUT(&s, APP(&s), 0x3F3C, 21, 0xA9C8, 0x4E75);  /* SysBeep(21); RTS */
		rc = run_at(&s, APP(&s));
		teardown(&s);
	}
	in_range = scribble(snd.slot.env.call_ctx);
	CHECK("the slot holds the run's frame, which the scribble covers", rc == 0 && snd.slot.proc != 0 && in_range);
	CHECK("a thunk called after the run returns refuses and runs nothing", classic_cb_invoke(&snd.slot, 0xA0, &arg, NULL, 0) == 0);
	fflush(stdout);
	return failures > f0 ? 100 : 0;
}

/* A program that halts its own CPU (a double bus fault with the MMU of a 68030 on) must end the run with a message: the engine then ends every
   run of the block with POLL and the same registers, which the loop of pump polled for ever. Three places: the entry point, a routine that the
   Toolbox calls back (SysBeep(5) runs the one at CB_A: a nested run), and a VBL task that the tick thread runs. The routine is the same: it
   turns the MMU on with a transparent window for instructions only, and then reads, which has no translation table to go by (the second fault,
   in the fault's own frame, halts the CPU). The scenario runs in a process of its own: the run ends with exit(), and without the change it
   never ends (the alarm kills it). */
#define HALT_ARG "--halt-scenario"

static void put_halt_code(struct sc *s, uint32_t at, uint32_t out)
{
	PUT(s, out, 0x00FF, 0x8160, 0x80C0, 0xAA00);                                       /* TT0: FC 6 to all of memory; TC: on, 4 KiB pages */
	PUT(s, at, 0x207C, HI(out), LO(out), 0x227C, HI(out + 4), LO(out + 4),               /* MOVEA.L #out,A0; MOVEA.L #out+4,A1 */
		0xF010, 0x0800, 0xF011, 0x4000, 0x2010, 0x4E75);                                /* PMOVE (A0),TT0; PMOVE (A1),TC; MOVE.L (A0),D0; RTS */
}

static int halt_scenario(enum classic_model model, int where)
{
	static struct sc s;
	int rc = -1;

	alarm(10);
	run_err = stderr;
	if (!setup(&s, model))
		return 100;
	if (where == 0) {
		put_halt_code(&s, APP(&s), OUT(&s));
	} else if (where == 1) {
		PUT(&s, APP(&s), 0x3F3C, 5, 0xA9C8, 0x4E75);  /* SysBeep(5); RTS */
		put_halt_code(&s, CB_A(&s), OUT(&s));
	} else {
		vbl.task = OUT(&s) + 0x40;
		memset(eng_must_at(&s.e, vbl.task, 16), 0, 16);
		wr16(&s, vbl.task + 4, 1);
		wr32(&s, vbl.task + 6, CB_B(&s));
		wr16(&s, vbl.task + 10, 1);
		put_halt_code(&s, CB_B(&s), OUT(&s));
		PUT(&s, APP(&s), 0x3F3C, 22, 0xA9C8, 0x60FE);  /* SysBeep(22); BRA.S * */
		classic_vbl_bind(&s.l.env);
	}
	rc = run_at(&s, APP(&s));
	/* the run of the entry point returns its status (1); a routine called back and a VBL task end the process with exit(1) inside classic_run, so
	   a return from it is the wrong end (100: the run went on) */
	return where == 0 ? rc : 100;
}

static void check_halt(enum classic_model model, const char *label)
{
	static const char *const places[] = { "the entry point", "a routine the Toolbox called back", "a VBL task" };
	char what[160], msg[512], txt[40];
	int where, st, started;

	for (where = 0; where < 3; where++) {
		started = run_self_scenario(HALT_ARG, (int)model, where, &st, msg, sizeof msg);
		snprintf(what, sizeof what, "%s: a CPU that halts in %s ends the run with a message (%s)", label, places[where], status_text(st, txt, sizeof txt));
		check_scenario(what, started, st, CLASSIC_EXIT_FAILURE, strstr(msg, "halted its CPU") != NULL && strstr(msg, "double bus fault") != NULL, msg);
	}
}

static void check_snd_thunk_after_run(enum classic_model model, const char *label)
{
	char what[160], msg[256], txt[40];
	int st, started = run_self_scenario(SND_ARG, (int)model, 0, &st, msg, sizeof msg);

	snprintf(what, sizeof what, "%s: a Sound Manager thunk called after the run returned is refused (%s)", label, status_text(st, txt, sizeof txt));
	check_scenario(what, started, st, 0, strstr(msg, "did not run") != NULL && strstr(msg, "has ended") != NULL, msg);
}

/* classic_vbl.c's tick thread runs a queued task through env.call68k_irq: not while the application has interrupts masked, and then at once */
static void check_vbl_irq(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];

	if (!setup(&s, model))
		return;
	irq_reset(&s);
	vbl.task = OUT(&s) + 0x40;
	vbl.err = -1;
	vbl.in_trap = 0;
	memset(eng_must_at(&s.e, vbl.task, 16), 0, 16);
	wr16(&s, vbl.task + 4, 1);                   /* qType: vType */
	wr32(&s, vbl.task + 6, CB_B(&s));            /* vblAddr */
	wr16(&s, vbl.task + 10, 1);                  /* vblCount: runs at the next tick */
	put_irq_routine(&s, CB_B(&s), OUT(&s));
	put_irq_app(&s, 0x2700, 11, OUT(&s));
	classic_vbl_bind(&s.l.env);
	snprintf(what, sizeof what, "%s: a VBL task runs once the application lowers the mask, with its task in A0 and mask 1", label);
	CHECK(what, run_at(&s, APP(&s)) == 0 && vbl.err == 0 && rd32(&s, OUT(&s)) == vbl.task && (rd16(&s, OUT(&s) + 4) & 0x0700) == 0x0100 && rd32(&s, OUT(&s) + 0x10) == 0);
	snprintf(what, sizeof what, "%s: not while the application, inside a trap, had the mask at 7", label);
	CHECK(what, vbl.in_trap == 0);
	snprintf(what, sizeof what, "%s: VRemove stops the timer", label);
	CHECK(what, classic_VRemove(vbl.task) == 0);
	teardown(&s);
}

/* A task that is removed and installed again before the tick thread wakes: one thread ticks after that, not one more for each time */
static struct { pthread_mutex_t lock; uint8_t *mem; unsigned runs, others; pthread_t first; } again = { .lock = PTHREAD_MUTEX_INITIALIZER };

static const char *again_irq(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs,
	uint32_t *result, int (*go)(void *go_ctx), void *go_ctx)
{
	(void)ctx; (void)proc; (void)proc_info; (void)bufs; (void)nbufs; (void)result;
	if (go != NULL && !go(go_ctx))
		return NULL;
	pthread_mutex_lock(&again.lock);
	if (again.runs == 0)
		again.first = pthread_self();
	else if (!pthread_equal(again.first, pthread_self()))
		again.others++;
	again.runs++;
	pthread_mutex_unlock(&again.lock);
	classic_put16(again.mem + args[0] + 10, 1);  /* vblCount: at the next tick again */
	return NULL;
}

static unsigned again_runs(int reset)
{
	unsigned n;

	pthread_mutex_lock(&again.lock);
	if (reset)
		again.runs = again.others = 0;
	n = again.runs;
	pthread_mutex_unlock(&again.lock);
	return n;
}

static void check_vbl_again(void)
{
	static struct classic_glue_env env;
	const uint32_t at = 0x30000;
	uint8_t *task;
	unsigned i;

	again.mem = calloc(1, 0x40000);
	env = (struct classic_glue_env){ .base = again.mem, .lowmem = 0x20000, .call68k_irq = again_irq };
	task = again.mem + at;
	classic_put16(task + 4, 1);         /* qType: vType */
	classic_put32(task + 6, 0x38000);   /* vblAddr */
	classic_put16(task + 10, 1);        /* vblCount */
	classic_vbl_bind(&env);
	classic_callable_begin(&env);
	CHECK("a VBL task is installed", classic_VInstall(at) == 0);
	usleep(40000);
	for (i = 0; i < 3; i++)
		CHECK("it is removed and installed again", classic_VRemove(at) == 0 && classic_VInstall(at) == 0);
	again_runs(1);
	for (i = 0; i < 500 && again_runs(0) < 12; i++)
		usleep(10000);
	CHECK("the task is removed", classic_VRemove(at) == 0);
	classic_callable_end();  /* waits for a call that is under way */
	CHECK("one thread ticks for a task that was removed and installed again", again.runs >= 12 && again.others == 0);
	free(again.mem);
}

static void check_vbl_end(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];

	if (!setup(&s, model))
		return;
	irq_reset(&s);
	vbl_in = vbl_done = 0;
	vbl.task = OUT(&s) + 0x40;
	memset(eng_must_at(&s.e, vbl.task, 16), 0, 16);
	wr16(&s, vbl.task + 4, 1);
	wr32(&s, vbl.task + 6, CB_B(&s));
	wr16(&s, vbl.task + 10, 1);
	put_irq_routine(&s, CB_B(&s), OUT(&s));
	PUT(&s, APP(&s), 0x3F3C, 16, 0xA9C8, 0x4E75);  /* SysBeep(16); RTS */
	classic_vbl_bind(&s.l.env);
	snprintf(what, sizeof what, "%s: the run ends", label);
	CHECK(what, run_at(&s, APP(&s)) == 0);
	snprintf(what, sizeof what, "%s: the run did not end while a VBL tick thread was inside call68k_irq", label);
	CHECK(what, vbl_in && vbl_done);
	(void)classic_VRemove(vbl.task);
	teardown(&s);
}

/* classic_glue_env.is_68k_address: the stack region, a loaded code segment and the zone of a 24-bit program are the 68k's, other memory is not */
static void check_is_68k_address(enum classic_model model, const char *label)
{
	static struct sc s;
	static struct classic_zone zone;
	char what[160];

	if (!setup(&s, model))
		return;
	zone.base = 0x00A00000u;
	zone.reserve = 0x1000u;
	zone.count = 1;
	s.l.mem.zone = &zone;
	is68k.at[0] = s.e.img.stack.address + 0x10;
	is68k.at[1] = APP(&s) + 0x10;
	is68k.at[2] = zone.base + 0x20;
	is68k.at[3] = 0x7F000000u;
	memset(is68k.yes, 0xFF, sizeof is68k.yes);
	PUT(&s, APP(&s), 0x3F3C, 12, 0xA9C8, 0x4E75);
	snprintf(what, sizeof what, "%s: the engine answers the question from a trap", label);
	CHECK(what, run_at(&s, APP(&s)) == 0);
	/* APP is the work region, which is no region of the image: only the loaded CODE segment (s.seg) makes it the 68k's */
	snprintf(what, sizeof what, "%s: a region of the image is the 68k's", label);
	CHECK(what, is68k.yes[0] == 1);
	snprintf(what, sizeof what, "%s: a loaded code segment outside the image's regions is the 68k's", label);
	CHECK(what, classic_image_at(&s.e.img, APP(&s) + 0x10, 1) == NULL && is68k.yes[1] == 1);
	snprintf(what, sizeof what, "%s: the 24-bit program's zone is the 68k's", label);
	CHECK(what, is68k.yes[2] == 1);
	snprintf(what, sizeof what, "%s: other memory is not", label);
	CHECK(what, is68k.yes[3] == 0);
	s.l.mem.zone = NULL;
	teardown(&s);
}

/* The Time Manager wrappers on the engine (task T3): the record is 26 bytes (a TMInfo) at REC; the routine R stores its A1 (OUT), its SR (OUT+4), counts
   its runs (OUT+8) and stores D4 (OUT+12), and with reprime primes its own task again and removes another that was never installed */
#define REC(s) (OUT(s) + 0x100)
#define OTHER(s) (OUT(s) + 0x180)
#define FLAG(s) (OUT(s) + 0x20)

static void put_tm_routine(struct sc *s, uint32_t at, int reprime)
{
	EMIT(s, at, 0x23C9, HI(OUT(s)), LO(OUT(s)), 0x40C0, 0x33C0, HI(OUT(s) + 4), LO(OUT(s) + 4), 0x52B9, HI(OUT(s) + 8), LO(OUT(s) + 8),
		0x23C4, HI(OUT(s) + 12), LO(OUT(s) + 12));
	if (reprime)  /* A0 = A1; PrimeTime(1); A0 = OTHER; RmvTime */
		EMIT(s, at, 0x2049, 0x7001, 0xA05A, 0x41F9, HI(OTHER(s)), LO(OTHER(s)), 0xA059);
	EMIT(s, at, 0x4E75);
}

/* waits (bounded: OUT+0x10 is set if the wait runs out) until the long at wait_at is not zero; returns where the code goes on */
static uint32_t put_wait(struct sc *s, uint32_t at, uint32_t wait_at)
{
	EMIT(s, at, 0x223C, 0x0400, 0x0000, 0x4AB9, HI(wait_at), LO(wait_at), 0x660E, 0x5381, 0x66F4, 0x23FC, 0x0000, 0x0001,
		HI(OUT(s) + 0x10), LO(OUT(s) + 0x10));
	return at;
}

static void tm_reset(struct sc *s, uint32_t tmaddr)
{
	memset(&tmfake, 0, sizeof tmfake);
	memset(&irq, 0, sizeof irq);
	memset(eng_must_at(&s->e, OUT(s), 0x200), 0, 0x200);
	wr32(s, REC(s) + TM_ADDR, tmaddr);
	wr32(s, REC(s) + TM_TRAILER, 0xCAFEF00Du);
	s->l.img.sr = 0x2000;
	tmfire.rec = REC(s);
	tmfire.done_at = FLAG(s);
	tmfire.finished = 0;
	classic_callable_install();  /* the hook that converts the registered routines */
}

/* `lea REC,A0; trap` and, for PrimeTime, `moveq #5,D0` between */
#define TM_CALL(s, at, trap) EMIT(s, at, 0x41F9, HI(REC(s)), LO(REC(s)), trap)
#define TM_PRIME(s, at) EMIT(s, at, 0x41F9, HI(REC(s)), LO(REC(s)), 0x7005, 0xA05A)
#define TM_SET_ADDR(s, at, proc) EMIT(s, at, 0x23FC, HI(proc), LO(proc), HI(REC(s) + TM_ADDR), LO(REC(s) + TM_ADDR))
#define TM_BEEP(s, at, n) EMIT(s, at, 0x3F3C, n, 0xA9C8)

/* the Time Manager scenes, in a process of their own (TM_ARG): a routine nobody registered ends the process (classic_callable's hook), which must
   fail the check, not the test */
static int tm_scenario(enum classic_model model, int reprime)
{
	static struct sc s;
	const char *label = model_label(model);
	char what[200];
	uint32_t at;
	int f0 = failures;

	alarm(SCENARIO_ALARM);
	/* a task whose tmAddr is set after InsTime (a routine registered only at InsTime would not be found) is fired: the routine ran once at
	   interrupt level with A1 = the task, with the registers it did not receive as the application had them; tmAddr is still the 68k address and the
	   record's trailing long untouched; RmvTime of a task that fired leaves tmCount 0 */
	if (setup(&s, model)) {
		tm_reset(&s, 0);
		classic_put16(at(&s, REC(&s), 2 + TM_QTYPE) + TM_QTYPE, TM_ACTIVE);  /* garbage in a fresh record: InsTime clears it (P-66) */
		put_tm_routine(&s, CB_B(&s), reprime);
		at = APP(&s);
		TM_CALL(&s, at, 0xA058);
		TM_SET_ADDR(&s, at, CB_B(&s));
		TM_PRIME(&s, at);
		EMIT(&s, at, 0x283C, 0x4444, 0x4444);
		TM_BEEP(&s, at, 13);
		at = put_wait(&s, at, FLAG(&s));
		if (!reprime)
			TM_CALL(&s, at, 0xA059);
		EMIT(&s, at, 0x4E75);
		snprintf(what, sizeof what, "%s: Time Manager: a primed task fires and the run ends", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s) + 0x10) == 0);
		snprintf(what, sizeof what, "%s: the routine ran once, with the task in A1", label);
		CHECK(what, rd32(&s, OUT(&s) + 8) == 1 && rd32(&s, OUT(&s)) == REC(&s));
		snprintf(what, sizeof what, "%s: at interrupt level (mask 1), with D4 as the application had it", label);
		CHECK(what, (rd16(&s, OUT(&s) + 4) & 0x0700) == 0x0100 && rd32(&s, OUT(&s) + 12) == 0x44444444u);
		snprintf(what, sizeof what, "%s: tmAddr is still the 68k address, the trailing long of the record is untouched", label);
		CHECK(what, rd32(&s, REC(&s) + TM_ADDR) == CB_B(&s) && rd32(&s, REC(&s) + TM_TRAILER) == 0xCAFEF00Du);
		snprintf(what, sizeof what, "%s: Darling's InsTime, PrimeTime (also by the routine) and RmvTime were called", label);
		CHECK(what, tmfake.ins == 1 && tmfake.prime == 1u + (unsigned)reprime && tmfake.rmv == 1);
		if (!reprime) {
			snprintf(what, sizeof what, "%s: RmvTime of a task that fired leaves tmCount 0", label);
			CHECK(what, rd32(&s, REC(&s) + TM_COUNT) == 0);
		}
	}
	teardown(&s);
	fflush(stdout);
	return failures > f0 ? 100 : 0;
}

static void check_tmgr(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];
	uint32_t at;
	int reprime;

	(void)classic_RmvTime;  /* the generated glue reaches the wrappers: keeps their object in the static link */

	for (reprime = 0; reprime < 2; reprime++) {
		char msg[256], txt[40];
		int st, started = run_self_scenario(TM_ARG, (int)model, reprime, &st, msg, sizeof msg);

		snprintf(what, sizeof what, reprime ? "%s: a routine that primes its own task again is not re-entered (%s)"
			: "%s: the routine is registered at PrimeTime, after InsTime (%s)", label, status_text(st, txt, sizeof txt));
		check_scenario(what, started, st, 0, 1, msg);
	}

	/* InsTime alone: bit 15 of a fresh record's qType (garbage) is cleared (P-66), which Darling's InsTime does not do */
	if (setup(&s, model)) {
		tm_reset(&s, 0);
		classic_put16(at(&s, REC(&s), 2 + TM_QTYPE) + TM_QTYPE, TM_ACTIVE);
		at = APP(&s);
		TM_CALL(&s, at, 0xA058);
		EMIT(&s, at, 0x4E75);
		snprintf(what, sizeof what, "%s: InsTime clears bit 15 (P-66)", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && !(rd16(&s, REC(&s) + TM_QTYPE) & TM_ACTIVE));
	}
	teardown(&s);

	/* a NIL tmAddr is registered nowhere and fires nothing; RmvTime of an active task leaves what Darling wrote */
	if (setup(&s, model)) {
		tm_reset(&s, 0);
		at = APP(&s);
		TM_CALL(&s, at, 0xA058);
		TM_PRIME(&s, at);
		TM_CALL(&s, at, 0xA059);
		EMIT(&s, at, 0x4E75);
		snprintf(what, sizeof what, "%s: a task with no routine is installed, primed and removed", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, REC(&s) + TM_ADDR) == 0 && rd32(&s, OUT(&s) + 8) == 0);
		snprintf(what, sizeof what, "%s: RmvTime of an active task leaves the remaining time Darling wrote (-4500) and the flag clear", label);
		CHECK(what, rd32(&s, REC(&s) + TM_COUNT) == (uint32_t)-4500 && !(rd16(&s, REC(&s) + TM_QTYPE) & TM_ACTIVE));
	}
	teardown(&s);

	/* RmvTime while a fire waits for the mask to go down: the routine never runs */
	if (setup(&s, model)) {
		tm_reset(&s, CB_B(&s));
		put_tm_routine(&s, CB_B(&s), 0);
		at = APP(&s);
		TM_PRIME(&s, at);
		EMIT(&s, at, 0x46FC, 0x2700);
		TM_BEEP(&s, at, 13);
		TM_CALL(&s, at, 0xA059);
		EMIT(&s, at, 0x46FC, 0x2000);
		at = put_wait(&s, at, FLAG(&s));
		EMIT(&s, at, 0x4E75);
		snprintf(what, sizeof what, "%s: a fire cancelled by RmvTime while interrupts are masked never runs the routine, and its call returns", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, FLAG(&s)) == 1 && rd32(&s, OUT(&s) + 8) == 0 && rd32(&s, OUT(&s) + 0x10) == 0);
	}
	teardown(&s);
}

/* InsXTime (task T4) from real 68k code with trap word 0xA458, on a 22-byte record with garbage in the flag, tmWakeUp and tmReserved */
static void check_xtime(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];
	uint32_t at;

	if (setup(&s, model)) {
		tm_reset(&s, CB_B(&s) + 0x40);  /* an address no other test registers */
		classic_put16(at(&s, REC(&s), 2 + TM_QTYPE) + TM_QTYPE, TM_ACTIVE);
		wr32(&s, REC(&s) + 14, 0x11223344u);
		wr32(&s, REC(&s) + 18, 0x55667788u);
		at = APP(&s);
		TM_CALL(&s, at, 0xA458);
		EMIT(&s, at, 0x4E75);
		snprintf(what, sizeof what, "%s: trap 0xA458 reaches Darling's InsXTime and not InsTime", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && tmfake.xins == 1 && tmfake.ins == 0);
		snprintf(what, sizeof what, "%s: InsXTime clears bit 15 (P-67) and Darling's marks the extended task", label);
		CHECK(what, (rd16(&s, REC(&s) + TM_QTYPE) & 0xC000) == 0x4000);
		snprintf(what, sizeof what, "%s: InsXTime leaves tmWakeUp and tmReserved alone", label);
		CHECK(what, rd32(&s, REC(&s) + 14) == 0x11223344u && rd32(&s, REC(&s) + 18) == 0x55667788u);
		snprintf(what, sizeof what, "%s: InsXTime registers the routine", label);
		CHECK(what, tmhook.callable(tmhook.ctx, (void *)(uintptr_t)(CB_B(&s) + 0x40)) == (void *)classic_tm_fire);
	}
	teardown(&s);
}

/* The response routine at CB_A: Pascal, the record the one parameter; it stores the record (OUT), nmRefCon (OUT+4) and counts its runs (OUT+8),
   and with remove it calls NMRemove on the record, whose result goes to OUT+0x18 */
static void put_nm_routine(struct sc *s, uint32_t at, int remove)
{
	EMIT(s, at, 0x225F, 0x205F, 0x23C8, HI(OUT(s)), LO(OUT(s)), 0x23E8, 0x0020, HI(OUT(s) + 4), LO(OUT(s) + 4), 0x52B9, HI(OUT(s) + 8), LO(OUT(s) + 8));
	if (remove)
		EMIT(s, at, 0xA05F, 0x33C0, HI(OUT(s) + 0x18), LO(OUT(s) + 0x18));
	EMIT(s, at, 0x4ED1);
}

/* `lea REC,A0; <trap>; move.w D0,OUT+off`: the call of the trap, its OSErr stored */
#define NM_CALL(s, at, trap, off) EMIT(s, at, 0x41F9, HI(REC(s)), LO(REC(s)), trap, 0x33C0, HI(OUT(s) + (off)), LO(OUT(s) + (off)))
#define NM_INSTALL(s, at, off) NM_CALL(s, at, 0xA05E, off)
#define NM_REMOVE(s, at, off) NM_CALL(s, at, 0xA05F, off)

static void nm_scene(struct sc *s, uint16_t qtype, uint32_t resp, int remove_inside, const char *label, const char *what, int kind)
{
	char name[200];
	uint32_t at = APP(s);
	int16_t r0, r1, r2, r3;

	memset(&nmfake, 0, sizeof nmfake);
	memset(eng_must_at(&s->e, OUT(s), 0x200), 0, 0x200);
	memset(eng_must_at(&s->e, REC(s), 40), 0, 40);
	classic_put16(at(s, REC(s), 2 + NM_QTYPE) + NM_QTYPE, qtype);
	classic_put16(at(s, REC(s), 2 + NM_MARK) + NM_MARK, (uint16_t)(kind == 3));
	wr32(s, REC(s) + NM_RESP, resp);
	wr32(s, REC(s) + NM_REFCON, 0x1234);
	classic_callable_install();
	put_nm_routine(s, CB_A(s), remove_inside);
	NM_INSTALL(s, at, 0x20);
	NM_INSTALL(s, at, 0x22);
	EMIT(s, at, 0x3F3C, 15, 0xA9C8);  /* SysBeep(15): the notice's timer fires */
	NM_REMOVE(s, at, 0x24);
	NM_REMOVE(s, at, 0x26);
	EMIT(s, at, 0x4E75);
	snprintf(name, sizeof name, "%s: %s: the run ends", label, what);
	CHECK(name, run_at(s, APP(s)) == 0);
	r0 = (int16_t)rd16(s, OUT(s) + 0x20); r1 = (int16_t)rd16(s, OUT(s) + 0x22); r2 = (int16_t)rd16(s, OUT(s) + 0x24); r3 = (int16_t)rd16(s, OUT(s) + 0x26);
	snprintf(name, sizeof name, "%s: %s: the results of the calls", label, what);
	if (kind == 2)  /* qType 0: nmTypErr from both, queued never */
		CHECK(name, r0 == -299 && r1 == -299 && r2 == -299 && r3 == -299 && nmfake.most == 0);
	else  /* queued once by two installs; the first remove finds it (not after the removal by -1 or by the response itself), the second does not */
		CHECK(name, r0 == 0 && r1 == 0 && nmfake.most == 1 && r2 == (kind == 3 || remove_inside ? -1 : 0) && r3 == -1);
	snprintf(name, sizeof name, "%s: %s: the response ran %s", label, what, kind == 1 || remove_inside ? "once, with the record and nmRefCon" : "not at all");
	if (kind == 1 || remove_inside)
		CHECK(name, rd32(s, OUT(s) + 8) == 1 && rd32(s, OUT(s)) == REC(s) && rd32(s, OUT(s) + 4) == 0x1234);
	else
		CHECK(name, rd32(s, OUT(s) + 8) == 0);
	if (remove_inside) {
		snprintf(name, sizeof name, "%s: %s: NMRemove from inside the response removed it", label, what);
		CHECK(name, rd16(s, OUT(s) + 0x18) == 0 && r2 == -1);
	}
}

/* the scenes run in a process of their own (NM_ARG): a response nobody registered ends the process (the hook) and must fail the check, not the test */
static int nm_scenario(enum classic_model model)
{
	static struct sc s;
	const char *label = model_label(model);
	int f0 = failures;

	alarm(SCENARIO_ALARM);
	if (setup(&s, model)) nm_scene(&s, 8, CB_A(&s), 0, label, "a response routine", 1);
	teardown(&s);
	if (setup(&s, model)) nm_scene(&s, 0, CB_A(&s), 0, label, "a request that is not of type 8", 2);
	teardown(&s);
	if (setup(&s, model)) nm_scene(&s, 8, 0xFFFFFFFFu, 0, label, "a response of -1 with nmMark 1", 3);
	teardown(&s);
	if (setup(&s, model)) nm_scene(&s, 8, 0, 0, label, "no response routine", 4);
	teardown(&s);
	if (setup(&s, model)) nm_scene(&s, 8, CB_A(&s), 1, label, "a response that removes its own request", 1);
	teardown(&s);
	fflush(stdout);
	return failures > f0 ? 100 : 0;
}

static void check_nmgr(enum classic_model model, const char *label)
{
	char what[200], msg[256], txt[40];
	int st, started = run_self_scenario(NM_ARG, (int)model, 0, &st, msg, sizeof msg);

	snprintf(what, sizeof what, "%s: the Notification Manager scenes pass, nmResp registered at NMInstall (%s)", label, status_text(st, txt, sizeof txt));
	check_scenario(what, started, st, 0, 1, msg);
}

/* a request whose response is registered as a Time Manager task routine ends the run with the message */
static int nm_refused_scenario(void)
{
	static uint8_t rec[40];

	(void)classic_callable_register(0x5000, (void *)classic_tm_fire);
	classic_put16(rec + NM_QTYPE, 8);
	classic_put32(rec + NM_RESP, 0x5000);
	(void)classic_NMInstall(rec);
	fflush(stdout);
	fflush(stderr);
	return 77;
}

static void check_nmgr_refused(void)
{
	char msg[256];
	int st, started = run_self_scenario(NM_REFUSED_ARG, 0, 0, &st, msg, sizeof msg);

	check_scenario("Notification Manager: a response registered as a Time Manager routine ends the run with the message",
		started, st, CLASSIC_EXIT_FAILURE, strstr(msg, "both") != NULL, msg);
}

/* a routine that cannot be registered ends the run with the message: a process that fills the registry and then primes a task with one more */
static int tm_refused_scenario(void)
{
	static uint8_t rec[26];
	uint32_t proc;

	for (proc = 0x5000; classic_callable_register(proc, (void *)classic_tm_fire) == NULL; proc += 2)
		;
	classic_put32(rec + TM_ADDR, proc);
	classic_PrimeTime(rec, 1);
	fflush(stdout);
	fflush(stderr);
	return 77;
}

static void check_tmgr_refused(void)
{
	char msg[256];
	int st, started = run_self_scenario(TM_REFUSED_ARG, 0, 0, &st, msg, sizeof msg);

	check_scenario("Time Manager: a routine that cannot be registered ends the run with the message", started, st, CLASSIC_EXIT_FAILURE,
		strstr(msg, "64") != NULL, msg);
}

/* The ticks of the VBL tasks keep to the schedule of the vertical retrace (Inside Macintosh: Processes, "Vertical Retrace Manager"): 60.15 a second */
static void check_vbl_schedule(void)
{
	const int64_t period = classic_vbl_next(0, 0), start = 5000000000;
	int64_t due = start, now = start;
	int i;

	CHECK("the period is 1/60.15 s", period > 16620000 && period < 16630000);
	/* tasks that take up to nearly a whole period put no tick off */
	for (i = 0; i < 600; i++) {
		due = classic_vbl_next(due, now);
		now = due + (i % 10) * period / 10;
	}
	CHECK("600 ticks take 600 periods, whatever the tasks take", due == start + 600 * period);
	CHECK("a tick that is due now comes now", classic_vbl_next(due, due + period) == due + period);
	CHECK("ticks missed by a slow task are not made up for, and the next is on the schedule",
		classic_vbl_next(due, due + 3 * period + 1) == due + 4 * period);
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);  /* a check that failed shows even if the program crashes later */
	if (argc == 4) {  /* a scenario of run_self_scenario: its flag, its model, its second argument */
		enum classic_model model = (enum classic_model)atoi(argv[2]);

		if (strcmp(argv[1], SND_ARG) == 0)
			return snd_thunk_scenario(model);
		if (strcmp(argv[1], HALT_ARG) == 0)
			return halt_scenario(model, atoi(argv[3]));
		if (strcmp(argv[1], TM_ARG) == 0)
			return tm_scenario(model, atoi(argv[3]));
		if (strcmp(argv[1], NM_ARG) == 0)
			return nm_scenario(model);
		if (strcmp(argv[1], TM_REFUSED_ARG) == 0)
			return tm_refused_scenario();
		if (strcmp(argv[1], NM_REFUSED_ARG) == 0)
			return nm_refused_scenario();
	}
	check_vbl_schedule();
	check_idle_trace(CLASSIC_MODEL_68000, "68000");
	check_neutral_traps();
	check_program_work(CLASSIC_MODEL_68000, "68000");
	check_program_work(CLASSIC_MODEL_68030, "68030");
	check_compiled_work();
	check_program_depth(CLASSIC_MODEL_68000, "68000");
	check_program_depth(CLASSIC_MODEL_68030, "68030");
	check_model(CLASSIC_MODEL_68000, "68000");
	check_model(CLASSIC_MODEL_68030, "68030");
	check_mixedmode(CLASSIC_MODEL_68000, "68000");
	check_mixedmode(CLASSIC_MODEL_68030, "68030");
	check_jsr_descriptor(CLASSIC_MODEL_68000, "68000");
	check_jsr_descriptor(CLASSIC_MODEL_68030, "68030");
	check_modal_filter(CLASSIC_MODEL_68000, "68000");
	check_modal_filter(CLASSIC_MODEL_68030, "68030");
	check_track_nested(CLASSIC_MODEL_68000, "68000");
	check_track_nested(CLASSIC_MODEL_68030, "68030");
	check_new_gestalt_import(CLASSIC_MODEL_68000, "68000");
	check_new_gestalt_import(CLASSIC_MODEL_68030, "68030");
	check_appearance_imports(CLASSIC_MODEL_68000, "68000");
	check_appearance_imports(CLASSIC_MODEL_68030, "68030");
	check_appearance_shapes(CLASSIC_MODEL_68000, "68000");
	check_appearance_shapes(CLASSIC_MODEL_68030, "68030");
	check_navigation_imports(CLASSIC_MODEL_68000, "68000");
	check_navigation_imports(CLASSIC_MODEL_68030, "68030");
	check_menu_callbacks(CLASSIC_MODEL_68000, "68000");
	check_menu_callbacks(CLASSIC_MODEL_68030, "68030");
	check_region_handles(CLASSIC_MODEL_68000, "68000");
	check_region_handles(CLASSIC_MODEL_68030, "68030");
	check_mm_imports(CLASSIC_MODEL_68000, "68000");
	check_mm_imports(CLASSIC_MODEL_68030, "68030");
	check_cfm_dispatch(CLASSIC_MODEL_68000, "68000");
	check_cfm_dispatch(CLASSIC_MODEL_68030, "68030");
	check_irq(CLASSIC_MODEL_68000, "68000");
	check_irq(CLASSIC_MODEL_68030, "68030");
	check_slice_end(CLASSIC_MODEL_68000, "68000");
	check_slice_end(CLASSIC_MODEL_68030, "68030");
	check_is_68k_address(CLASSIC_MODEL_68000, "68000");
	check_is_68k_address(CLASSIC_MODEL_68030, "68030");
	check_tmgr(CLASSIC_MODEL_68000, "68000");
	check_tmgr(CLASSIC_MODEL_68030, "68030");
	check_xtime(CLASSIC_MODEL_68000, "68000");
	check_xtime(CLASSIC_MODEL_68030, "68030");
	check_tmgr_refused();
	check_nmgr(CLASSIC_MODEL_68000, "68000");
	check_nmgr(CLASSIC_MODEL_68030, "68030");
	check_nmgr_refused();
	check_vbl_again();
	check_vbl_irq(CLASSIC_MODEL_68000, "68000");
	check_vbl_end(CLASSIC_MODEL_68000, "68000");
	check_vbl_irq(CLASSIC_MODEL_68030, "68030");
	check_tstate_lifetime(CLASSIC_MODEL_68030, "68030", 1);
	check_tstate_lifetime(CLASSIC_MODEL_68030, "68030", 2);
	check_call_after_end(CLASSIC_MODEL_68030, "68030");
	check_snd_thunk_after_run(CLASSIC_MODEL_68030, "68030");
	check_halt(CLASSIC_MODEL_68030, "68030");
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
