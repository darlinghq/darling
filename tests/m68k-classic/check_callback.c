/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Host test of the native thunks of 68k procedure pointers (classic_callback.h, the `procs=` hint of tools/classic-gen): a Toolbox trap
   whose argument is a ProcPtr (ModalDialog's filter procedure, TrackControl's action procedure) gives the Darling function a native
   pointer; calling it must reach the environment's call68k with the 68k routine's address, the Mixed Mode procInfo of the type, the
   parameters as guest values, and the blocks (the event record, the item number) as buffers; the 68k routine's result is the native
   function's. The Darling functions here call the pointer they are given, as Carbon's do. The frames are Pascal's (Inside Macintosh
   volume I, "Using Assembly Language"): the arguments in order, the last one on top of the return address. */
#include <inttypes.h>

#include "classic_callable.h"
#include "classic_callback.h"
#include "glue_mock.h"
#include "glue_test.h"

typedef uint8_t (*filter_fn)(void *dialog, void *event, void *item);
typedef void (*action_fn)(void *control, int16_t part);

static uint8_t unstored[4], event[16], *dialog = unstored;  /* the dialog that Darling's functions call the procedure for */

static struct {
	filter_fn filter;
	action_fn action;
	uint8_t filter_result;
	int16_t part_seen;
	int tracked;
} darling;

/* The Darling functions: they only call the procedure pointer they were given, with parameters of their own */
void ModalDialog(void *fp, void *item)
{
	darling.filter = (filter_fn)fp;
	if (fp != NULL && fp != (void *)(uintptr_t)0xFFFFFFFFu)
		darling.filter_result = ((filter_fn)fp)(dialog, event, item);
}

int16_t TrackControl(void *c, uint32_t start, void *action)
{
	(void)c;
	(void)start;
	darling.action = (action_fn)action;
	darling.tracked++;
	if (action != NULL && action != (void *)(uintptr_t)0xFFFFFFFFu)
		((action_fn)action)(c, 7);
	return 5;
}

/* SetDialogItem: the item is a procedure pointer for a user item and a handle for the other item types; GetControlAction hands back what
   SetControlAction was given */
static struct { void *item; uint16_t type; } dialog_item;

/* the glue calls the classic layer's function, with the 68k value of the item besides */
static uint32_t dialog_item_raw;

void classic_SetDialogItem(void *dp, int16_t itemno, int16_t type, void *item, const void *r, uint32_t raw)
{
	(void)dp;
	(void)itemno;
	(void)r;
	dialog_item.item = item;
	dialog_item_raw = raw;
	dialog_item.type = (uint16_t)type;
}

static void *kept_action;

void SetControlAction(void *c, void *action)
{
	(void)c;
	kept_action = action;
}

void *GetControlAction(void *c)
{
	(void)c;
	return kept_action;
}

/* The environment's engine: records the call, answers like the 68k routine of the case */
static struct {
	unsigned calls;
	uint32_t proc, proc_info, args[4];
	unsigned nbufs;
	struct classic_cb_buf bufs[4];
	uint32_t message;  /* of the event record, while the routine runs */
	uint32_t result;
	const char *fail;
} eng;

static const char *call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs,
	uint32_t *result)
{
	unsigned i;

	(void)ctx;
	eng.calls++;
	eng.proc = proc;
	eng.proc_info = proc_info;
	for (i = 0; i < 4; i++)
		eng.args[i] = args[i];
	eng.nbufs = nbufs;
	for (i = 0; i < nbufs && i < 4; i++)
		eng.bufs[i] = bufs[i];
	if (nbufs > 0 && bufs[0].size == 16)
		eng.message = classic_get32((const uint8_t *)bufs[0].host + 2);
	if (eng.fail)
		return eng.fail;
	*result = eng.result;
	return NULL;
}

static struct classic_glue_env cenv;

static void modal_dialog(uint32_t proc, uint32_t item_at)
{
	struct thread t;

	thread_init(&t);
	push32(&t, proc);     /* the filter procedure */
	push32(&t, item_at);  /* the item hit */
	thread_call(&t);
	classic_glue_find(0xA991)->fn(&cenv, &t.r);
}

static void track_control(uint32_t proc, uint32_t *result)
{
	struct thread t;

	thread_init(&t);
	push16(&t, 0);         /* the result space */
	push32(&t, 0x4000);    /* the control */
	push32(&t, 0x00640032);  /* the start point */
	push32(&t, proc);
	thread_call(&t);
	classic_glue_find(0xA968)->fn(&cenv, &t.r);
	*result = classic_get16(gm(t.sp + 4 + 12));
}

static void set_dialog_item(uint16_t type, uint32_t item)
{
	struct thread t;

	thread_init(&t);
	push32(&t, 0x5000);  /* the dialog */
	push16(&t, 3);       /* the item number */
	push16(&t, type);
	push32(&t, item);
	push32(&t, 0x7F100);  /* the box */
	thread_call(&t);
	classic_glue_find(0xA98E)->fn(&cenv, &t.r);
}

static void set_control_action(uint32_t proc)
{
	struct thread t;

	thread_init(&t);
	push32(&t, 0x4000);
	push32(&t, proc);
	thread_call(&t);
	classic_glue_find(0xA96B)->fn(&cenv, &t.r);
}

static uint32_t get_control_action(void)
{
	struct thread t;

	thread_init(&t);
	push32(&t, 0);       /* the result space */
	push32(&t, 0x4000);
	thread_call(&t);
	classic_glue_find(0xA96A)->fn(&cenv, &t.r);
	return classic_get32(gm(t.sp + 4 + 4));
}

int main(void)
{
	uint32_t r;
	unsigned i;
	void *first;

	cenv = env;
	cenv.call68k = call68k;
	cenv.call_ctx = &eng;
	classic_callable_begin(&cenv);  /* the gate classic_cb_invoke passes through */

	/* ModalDialog(filterProc, itemHit): the 68k filter procedure is called as a Pascal function of (DialogPtr, EventRecord *, INTEGER *) */
	eng.result = 1;
	modal_dialog(0x00123456u, 0x7F000);
	CHECK("ModalDialog: Darling's function was given a native pointer, not the 68k address", darling.filter != NULL
		&& (uintptr_t)darling.filter != 0x00123456u);
	CHECK("ModalDialog: calling it ran the 68k routine at the application's address", eng.calls == 1 && eng.proc == 0x00123456u);
	CHECK("ModalDialog: the Mixed Mode procInfo of a Pascal function Boolean (3 longs)", eng.proc_info == 0x00000FD0u);
	CHECK("ModalDialog: the dialog is passed as the address it has", eng.args[0] == cg_guest(&cenv, dialog));
	CHECK("ModalDialog: the event record and the item number are passed as buffers of 16 and 2 bytes",
		eng.nbufs == 2 && eng.bufs[0].arg == 1 && eng.bufs[0].size == 16 && eng.bufs[1].arg == 2 && eng.bufs[1].size == 2
		&& !eng.bufs[0].read_only && !eng.bufs[1].read_only);
	CHECK("ModalDialog: the buffers are the native blocks, and their guest addresses are the arguments",
		eng.bufs[0].host == event && eng.bufs[1].host == gm(0x7F000) && eng.args[1] == cg_guest(&cenv, event) && eng.args[2] == 0x7F000);
	CHECK("ModalDialog: the 68k routine's result is the native function's", darling.filter_result == 1);
	first = (void *)darling.filter;

	/* a dialog in storage of the application's own is the storage to its procedure */
	dialog = gm(0x7000);
	classic_alias_add_dialog(gm(0x6000), dialog);
	modal_dialog(0x00123456u, 0x7F000);
	CHECK("ModalDialog: a dialog in storage of the application's is passed as the storage", eng.calls == 2 && eng.args[0] == 0x6000);
	CHECK("ModalDialog: and the other parameters as they were", eng.args[1] == cg_guest(&cenv, event) && eng.args[2] == 0x7F000);

	/* and so is the message of an update or activate event, during the call */
	for (i = 0; i < 3; i++) {
		static const uint16_t kinds[] = { 6 /* updateEvt */, 8 /* activateEvt */, 1 /* mouseDown */ };

		classic_put16(event, kinds[i]);
		classic_put32((uint8_t *)event + 2, 0x7000);
		modal_dialog(0x00123456u, 0x7F000);
		CHECK("ModalDialog: the message of an update or activate event is the storage, another message is not changed", eng.message == (i < 2 ? 0x6000 : 0x7000));
		CHECK("ModalDialog: Darling's event record is as it was after the call", classic_get32((uint8_t *)event + 2) == 0x7000);
	}
	memset(event, 0, 16);
	classic_alias_remove(dialog);
	dialog = unstored;
	eng.calls = 1;

	eng.result = 0;
	modal_dialog(0x00123456u, 0x7F000);
	CHECK("the same 68k routine gets the same thunk again", (void *)darling.filter == first && eng.calls == 2 && darling.filter_result == 0);

	/* NIL stays NIL: ModalDialog(NIL, ...) is the standard handling, and -1 stays -1 */
	eng.calls = 0;
	darling.filter = (filter_fn)1;
	modal_dialog(0, 0x7F000);
	CHECK("a NIL filter procedure stays NIL and nothing is called", darling.filter == NULL && eng.calls == 0);
	track_control(0xFFFFFFFFu, &r);
	CHECK("TrackControl: the action procedure -1 (the control's own) stays -1", (uintptr_t)darling.action == 0xFFFFFFFFu && eng.calls == 0
		&& r == 5);
	track_control(0, &r);
	CHECK("TrackControl: a NIL action procedure stays NIL", darling.action == NULL);

	/* TrackControl: a Pascal procedure of (ControlHandle, INTEGER), no result */
	eng.result = 0;
	track_control(0x00200000u, &r);
	CHECK("TrackControl: the action procedure runs with the control and the part code",
		eng.calls == 1 && eng.proc == 0x00200000u && eng.proc_info == 0x000002C0u && eng.args[1] == 7 && eng.nbufs == 0);
	CHECK("TrackControl: the function's own result reaches the 68k", r == 5);

	/* a pool of 8 thunks per type: the 68k routines in use at once get their own, a ninth evicts the oldest */
	eng.calls = 0;
	for (i = 0; i < 9; i++)
		track_control(0x00300000u + 0x100u * i, &r);
	CHECK("nine 68k routines in turn: each call ran its own routine", eng.calls == 9 && eng.proc == 0x00300800u);
	track_control(0x00300800u, &r);
	CHECK("the newest is bound to its thunk", eng.proc == 0x00300800u);

	/* with 24-bit addressing the flag bits of a procedure pointer's high byte are not part of the address */
	cenv.addr_mask = 0x00FFFFFFu;
	track_control(0xA5200000u, &r);
	CHECK("24-bit addressing: the high byte of the procedure pointer is stripped", eng.proc == 0x00200000u);
	track_control(0xFFFFFFFFu, &r);
	CHECK("24-bit addressing: -1 stays -1", (uintptr_t)darling.action == 0xFFFFFFFFu);
	cenv.addr_mask = 0;

	/* a routine that cannot run gives the callback no way to say so: the result is 0 */
	eng.fail = "the 68k stack cannot be written";
	eng.result = 1;
	modal_dialog(0x00400000u, 0x7F000);
	CHECK("a 68k routine that cannot run returns 0 to the Darling function", darling.filter_result == 0);
	eng.fail = NULL;

	/* no engine to call (a host without one): the Darling function gets NIL */
	cenv.call68k = NULL;
	modal_dialog(0x00500000u, 0x7F000);
	CHECK("no engine: the procedure pointer becomes NIL", darling.filter == NULL);

	/* SetDialogItem: with a user item type the item is the 68k procedure of (DialogPtr, INTEGER), anything else is a handle as it is */
	cenv.call68k = call68k;
	eng.fail = NULL;
	eng.calls = 0;
	set_dialog_item(0, 0x00600000u);
	CHECK("SetDialogItem with userItem: Darling got a thunk, not the 68k address", dialog_item.item != NULL && (uintptr_t)dialog_item.item != 0x00600000u);
	((void (*)(void *, int16_t))dialog_item.item)(dialog, 3);
	CHECK("... which runs the user item procedure with the dialog and the item number", eng.calls == 1 && eng.proc == 0x00600000u
		&& eng.proc_info == 0x000002C0u && eng.args[0] == cg_guest(&cenv, dialog) && eng.args[1] == 3);
	CHECK("... and the classic layer got the 68k address as well", dialog_item_raw == 0x00600000u);
	set_dialog_item(128, 0x00600000u);
	CHECK("SetDialogItem with a disabled userItem is a procedure as well", dialog_item.item != NULL && (uintptr_t)dialog_item.item != 0x00600000u
		&& dialog_item.type == 128);
	set_dialog_item(8, 0x00700000u);
	CHECK("SetDialogItem with another item type: the handle is passed on as it is", (uintptr_t)dialog_item.item == (uintptr_t)gm(0) + 0x00700000u
		|| (uintptr_t)dialog_item.item == 0x00700000u);
	set_dialog_item(4 + 2, 0x00700000u);
	CHECK("SetDialogItem with a control type: not a procedure", eng.calls == 1);
	set_dialog_item(0, 0);
	CHECK("SetDialogItem with a NIL user item procedure: NIL", dialog_item.item == NULL);

	/* the items of several dialogs keep their procedures, however many others are set later */
	{
		void *kept[100];
		unsigned i, wrong = 0;

		for (i = 0; i < 100; i++) {
			set_dialog_item(0, 0x00A00000u + 16 * i);
			kept[i] = dialog_item.item;
		}
		for (i = 0; i < 100; i++) {
			((void (*)(void *, int16_t))kept[i])(dialog, 1);
			wrong += eng.proc != 0x00A00000u + 16 * i;
		}
		CHECK("100 user item procedures: each item still runs its own", wrong == 0);
	}

	/* GetControlAction: the procedure SetControlAction was given comes back as the 68k routine, NIL and -1 as themselves */
	set_control_action(0x00800000u);
	CHECK("GetControlAction: the 68k routine that was set", get_control_action() == 0x00800000u);
	set_control_action(0);
	CHECK("GetControlAction: NIL", get_control_action() == 0);
	set_control_action(0xFFFFFFFFu);
	CHECK("GetControlAction: -1", get_control_action() == 0xFFFFFFFFu);
	cenv.addr_mask = 0x00FFFFFFu;
	set_control_action(0xA5800000u);
	CHECK("GetControlAction with 24-bit addressing: the address without the flag byte", get_control_action() == 0x00800000u);
	cenv.addr_mask = 0;

	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
