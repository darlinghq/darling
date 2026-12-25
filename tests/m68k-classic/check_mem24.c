/* SPDX-License-Identifier: GPL-3.0-only */
/* The Memory Manager and the resource handles of a 24-bit application, through the generated glue and the mirror, on a mock Carbon:
   the heap is a zone (classic_zone.h), a handle's flags are the high byte of its master pointer (the program sets and clears them
   with BSET and BCLR), the Toolbox ignores the flag byte of a pointer it is given, a resource handle is a copy in the zone that
   ChangedResource, WriteResource and DetachResource keep coherent with Carbon's handle. Inside Macintosh volume II, "The Memory
   Manager"; volume I, "The Resource Manager". */
#include "classic_mirror.h"
#include "mem_test.h"

#define ZONE_AT 0xA0000u
#define ZONE_RESERVE 0x20000u
#define MASK24 0x00FFFFFFu
#define REGION_AT 0xC0000u
#define REGION_LENGTH 0x8000u

static const struct classic_glue_env env24 = { arena, LOWMEM_AT, MASK24 };
static struct classic_mirror mir;

/* a Carbon resource handle (a pointer to its data) and what the mock Resource Manager did to it */
static uint8_t fake_data[16];
static struct { uint8_t *data; } fake_h = { fake_data };
static struct { unsigned changed, written, detached, loaded, removed, added; void *added_h; int16_t attrs; uint32_t added_type; } rcalls;
static uint8_t seen_at_change[16];

static void *r_get(void *ctx, enum classic_res_get which, uint32_t type, int32_t arg, const uint8_t *name)
{
	(void)ctx; (void)name;
	if (which == CLASSIC_RES_GET && type == CLASSIC_FOURCC('T', 'E', 'S', 'T') && arg == 128)
		return &fake_h;
	if (which == CLASSIC_RES_GET_STRING && arg == 5)
		return &fake_h;
	carbon_state.res_err = -192;
	return NULL;
}
static void r_changed(void *ctx, void *h) { (void)ctx; (void)h; rcalls.changed++; memcpy(seen_at_change, fake_data, sizeof fake_data); }
static void r_write(void *ctx, void *h) { (void)ctx; (void)h; rcalls.written++; }
static void r_detach(void *ctx, void *h) { (void)ctx; (void)h; rcalls.detached++; }
static void r_load(void *ctx, void *h) { (void)ctx; (void)h; rcalls.loaded++; }
static void r_remove(void *ctx, void *h) { (void)ctx; (void)h; rcalls.removed++; }
static void r_add(void *ctx, void *h, uint32_t type, int16_t id, const uint8_t *name)
{
	(void)ctx; (void)id; (void)name;
	rcalls.added++;
	rcalls.added_h = h;
	rcalls.added_type = type;
}
static int16_t r_get_attrs(void *ctx, void *h) { (void)ctx; (void)h; return rcalls.attrs; }
static const struct classic_res_ops res_ops = { NULL, r_get, r_changed, r_write, r_detach, r_load, r_add, r_remove, NULL, NULL, r_get_attrs, NULL,
	NULL, NULL };

static void fixture24(void)
{
	struct classic_error err;

	memset(&carbon_state, 0, sizeof carbon_state);
	carbon_state.res_load = 1;
	memset(&rcalls, 0, sizeof rcalls);
	memset(arena + LOWMEM_AT, 0, 0x10000);
	memset(arena + ZONE_AT, 0, ZONE_RESERVE);
	memcpy(fake_data, "ABCDEFGHIJKLMNOP", 16);
	fake_h.data = fake_data;
	carbon_state.foreign_size = 16;  /* the size of the Carbon resource handle */
	classic_mem_free(&mem);
	CHECK("the accessors bind", classic_lm_bind(&lm, arena + LOWMEM_AT, &err) == CLASSIC_OK);
	CHECK("the events globals bind", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);
	classic_LMSetApplLimit(&lm, APPL_LIMIT0);
	CHECK("the zone heap initialises", classic_mem_init_zone(&mem, &mock_carbon, &env24, &lm, PARTITION, ZONE_AT, ZONE_RESERVE, &err) == CLASSIC_OK);
	classic_mem_install(&mem);
	mem.rh.ops = &res_ops;
	classic_mirror_init(&mir, &mock_carbon, &lm, &mem);
}

/* the trap through the mirror, as the run loop does it: the zone's table first */
static const struct classic_glue *run24(struct thread *t, uint16_t word)
{
	const struct classic_glue *g = classic_mirror_call(&mir, &env24, word, &t->r);

	CHECK("a glue serves the trap word", g != NULL);
	CHECK("RTS", pc_of(t) == RET_ADDR);
	return g;
}

static struct thread os(uint16_t word, uint32_t d0, uint32_t a0, uint32_t a1)
{
	struct thread t;

	thread_init(&t);
	cg_set_d(&t.r, 0, d0);
	cg_set_a(&t.r, 0, a0);
	cg_set_a(&t.r, 1, a1);
	thread_call(&t);
	run24(&t, word);
	return t;
}

#define D0(t) cg_d(&(t).r, 0)
#define A0(t) cg_a(&(t).r, 0)
#define MASTER(h) classic_get32(gm(h))
#define IN_ZONE(a) ((a) >= ZONE_AT && (a) < ZONE_AT + ZONE_RESERVE)

/* GetResource(type, id): a Pascal function, the result slot first, then the parameters */
static uint32_t get_resource(uint32_t type, int16_t id)
{
	struct thread t;
	uint32_t res_at;

	thread_init(&t);
	push32(&t, 0);
	res_at = t.sp;
	push32(&t, type);
	push16(&t, (uint16_t)id);
	thread_call(&t);
	run24(&t, 0xA9A0);
	return classic_get32(gm(res_at));
}

static void pascal_h(uint16_t word, uint32_t h)
{
	struct thread t;

	thread_init(&t);
	push32(&t, h);
	thread_call(&t);
	run24(&t, word);
}

/* the source of the record heap's regions: the ones after REGION_AT, as many as *ctx says */
static int region_calls, region_left;

static int next_region(void *ctx, uint32_t length, uint32_t *address, uint32_t *got)
{
	int *left = ctx;

	(void)length;
	region_calls++;
	if (*left == 0)
		return 0;
	(*left)--;
	*address = REGION_AT + REGION_LENGTH;
	*got = REGION_LENGTH;
	return 1;
}

int main(void)
{
	struct thread t;
	uint32_t h, d, p, h2, z;
	uint8_t one[4] = { 0xDE, 0xAD, 0xBE, 0xEF };

	fixture24();
	CHECK("the zone table has the handle traps", classic_glue_find24(0xA029) && !strcmp(classic_glue_find24(0xA029)->name, "HLock")
		&& classic_glue_find24(0xA9A0) && !strcmp(classic_glue_find24(0xA9A0)->name, "GetResource"));
	CHECK("NewHandle is the same trap in both modes", classic_glue_find24(0xA122) == NULL);
	CHECK("the zone records are in the zone", IN_ZONE(classic_LMGetApplZone(&lm)) && IN_ZONE(classic_LMGetSysZone(&lm)));

	/* NewHandle gives a handle of the zone; its master pointer holds the block's address */
	t = os(0xA122, 100, 0, 0);
	h = A0(t);
	CHECK("NewHandle gives a handle in the zone, no error", h != 0 && IN_ZONE(h) && D0(t) == 0);
	d = MASTER(h) & MASK24;
	CHECK("the master pointer holds the address of a block in the zone, no flags", IN_ZONE(d) && (MASTER(h) >> 24) == 0);
	memcpy(gm(d), "0123456789", 10);
	t = os(0xA025, 0, h, 0);
	CHECK("GetHandleSize is the zone's", D0(t) == 100);

	/* HLock and HGetState: the lock bit is bit 7 of the master pointer's high byte */
	os(0xA029, 0, h, 0);
	CHECK("HLock sets bit 7 of the master pointer", (MASTER(h) >> 24) == 0x80 && (MASTER(h) & MASK24) == d);
	t = os(0xA069, 0, h, 0);
	CHECK("HGetState reports it", (D0(t) & 0xFF) == 0x80);
	os(0xA02A, 0, h, 0);
	CHECK("HUnlock clears it", (MASTER(h) >> 24) == 0);

	/* the program's own BSET and BCLR on the master pointer's high byte */
	gm(h)[0] |= 0x40;  /* BSET #6,(A0): purgeable */
	t = os(0xA069, 0, h, 0);
	CHECK("a bit set with BSET is seen by HGetState", (D0(t) & 0xFF) == 0x40);
	CHECK("and stays in the master pointer", (MASTER(h) >> 24) == 0x40 && (MASTER(h) & MASK24) == d);
	gm(h)[0] |= 0x80;  /* BSET #7,(A0): locked */
	t = os(0xA069, 0, h, 0);
	CHECK("BSET of the lock bit", (D0(t) & 0xFF) == 0xC0);
	gm(h)[0] &= (uint8_t)~0x40;  /* BCLR #6,(A0) */
	t = os(0xA069, 0, h, 0);
	CHECK("BCLR of the purge bit", (D0(t) & 0xFF) == 0x80);
	os(0xA06A, 0x20, h, 0);  /* HSetState with the resource bit alone */
	CHECK("HSetState replaces the flag byte", (MASTER(h) >> 24) == 0x20);
	os(0xA067, 0, h, 0);
	CHECK("HSetRBit sets bit 5", (MASTER(h) >> 24) == 0x20);
	os(0xA068, 0, h, 0);
	CHECK("HClrRBit clears it", (MASTER(h) >> 24) == 0);
	os(0xA049, 0, h, 0);
	CHECK("HPurge sets bit 6", (MASTER(h) >> 24) == 0x40);
	os(0xA04A, 0, h, 0);
	CHECK("HNoPurge clears it", (MASTER(h) >> 24) == 0);

	/* dereferencing a locked handle gives a pointer with the flag byte, which the Toolbox ignores */
	os(0xA029, 0, h, 0);
	d = MASTER(h);
	CHECK("a dereferenced locked handle has the lock bit in its high byte", (d >> 24) == 0x80);
	t = os(0xA11E, 16, 0, 0);
	p = A0(t);
	CHECK("NewPtr gives a pointer in the zone", IN_ZONE(p));
	memcpy(gm(p), "................", 16);
	t = os(0xA02E, 4, d, p);  /* BlockMove(src with the flag byte, dst, 4) */
	CHECK("BlockMove with a flagged source pointer copies the bytes", !memcmp(gm(p), "0123", 4) && !memcmp(gm(p) + 4, "....", 4));
	memcpy(gm(d & MASK24), "zzzz", 4);
	t = os(0xA02E, 4, p, d);
	CHECK("and with a flagged destination", !memcmp(gm(d & MASK24), "0123", 4));
	memcpy(gm(d & MASK24), "0123", 4);
	t = os(0xA055, 0xFF123456u, 0, 0);
	CHECK("StripAddress clears the high byte", D0(t) == 0x00123456u);
	os(0xA02A, 0, h, 0);
	t = os(0xA021, 0, p, 0);
	CHECK("GetPtrSize is the zone's", D0(t) == 16);
	t = os(0xA01F, 0, p, 0);
	CHECK("DisposePtr", D0(t) == 0);
	(void)one;

	/* SetHandleSize and RecoverHandle */
	t = os(0xA024, 4000, h, 0);
	CHECK("SetHandleSize grows the handle", D0(t) == 0);
	t = os(0xA025, 0, h, 0);
	CHECK("GetHandleSize", D0(t) == 4000);
	CHECK("the bytes are kept", !memcmp(gm(MASTER(h) & MASK24), "0123", 4));
	t = os(0xA128, 0, MASTER(h) & MASK24, 0);
	CHECK("RecoverHandle finds the handle of a block", A0(t) == h);

	/* purging: a purgeable block goes when the zone needs the room, and its master pointer is NIL */
	t = os(0xA122, 0x6000, 0, 0);
	h2 = A0(t);
	os(0xA049, 0, h2, 0);
	CHECK("a big purgeable handle", h2 != 0 && (MASTER(h2) >> 24) == 0x40);
	t = os(0xA122, 0x9000, 0, 0);
	CHECK("a request that needs the room purges it", A0(t) != 0 && D0(t) == 0);
	CHECK("its master pointer is NIL", MASTER(h2) == 0);
	t = os(0xA069, 0, h2, 0);
	CHECK("it is still purgeable", (D0(t) & 0xFF) == 0x40);
	t = os(0xA122, 0x20000, 0, 0);
	CHECK("a request over the whole zone is memFullErr", A0(t) == 0 && (int32_t)D0(t) == -108);

	/* FreeMem, MaxMem, SetApplLimit, MoreMasters */
	t = os(0xA01C, 0, 0, 0);
	CHECK("FreeMem is the zone's room", (int32_t)D0(t) > 0 && (int32_t)D0(t) < (int32_t)PARTITION);
	t = os(0xA036, 0, 0, 0);
	CHECK("MoreMasters adds master pointers", D0(t) == 0);
	{
		uint32_t limit = classic_LMGetApplLimit(&lm);

		t = os(0xA02D, 0, limit + 0x4000, 0);
		CHECK("SetApplLimit above the partition grows the zone", D0(t) == 0 && mem.zone->size == PARTITION + 0x4000);
		t = os(0xA02D, 0, limit + 0x4000 + ZONE_RESERVE, 0);
		CHECK("SetApplLimit past the address space of the zone is memFullErr", (int32_t)D0(t) == -108);
	}

	/* resource handles */
	fixture24();
	z = get_resource(CLASSIC_FOURCC('T', 'E', 'S', 'T'), 128);
	CHECK("GetResource gives a handle in the zone", z != 0 && IN_ZONE(z));
	d = MASTER(z) & MASK24;
	CHECK("the handle's data is a copy of the resource, in the zone", IN_ZONE(d) && !memcmp(gm(d), "ABCDEFGHIJKLMNOP", 16));
	CHECK("the resource bit is set", (MASTER(z) >> 24) == 0x20);
	CHECK("the same resource is the same handle", get_resource(CLASSIC_FOURCC('T', 'E', 'S', 'T'), 128) == z);
	CHECK("a resource that is not there is NIL, with Carbon's ResError", get_resource(CLASSIC_FOURCC('N', 'O', 'P', 'E'), 1) == 0
		&& carbon_state.res_err == -192);
	/* the program changes the data, and tells the Resource Manager */
	memcpy(gm(d), "abcd", 4);
	carbon_state.res_err = 0;
	pascal_h(0xA9AA, z);
	CHECK("ChangedResource copies the program's bytes into Carbon's handle before it notes the change",
		rcalls.changed == 1 && !memcmp(seen_at_change, "abcdEFGHIJKLMNOP", 16) && !memcmp(fake_data, "abcdEFGHIJKLMNOP", 16));
	pascal_h(0xA9B0, z);
	CHECK("WriteResource writes Carbon's handle", rcalls.written == 1);
	/* a resource that was made smaller or bigger */
	t = os(0xA024, 8, z, 0);
	d = MASTER(z) & MASK24;
	CHECK("a resource handle can be resized by the program", D0(t) == 0 && !memcmp(gm(d), "abcdEFGH", 8));
	pascal_h(0xA9AA, z);
	CHECK("ChangedResource sets Carbon's handle size too", carbon_state.set_size_calls >= 1 && rcalls.changed == 2);
	/* a handle that is not a resource */
	t = os(0xA122, 8, 0, 0);
	h = A0(t);
	carbon_state.res_err = 0;
	pascal_h(0xA9AA, h);
	CHECK("ChangedResource of a handle that is no resource is resNotFound", carbon_state.res_err == -192 && rcalls.changed == 2);
	/* a purgeable resource that the zone purged for room is loaded again by LoadResource */
	fixture24();
	rcalls.attrs = 0x20;  /* resPurgeable */
	z = get_resource(CLASSIC_FOURCC('T', 'E', 'S', 'T'), 128);
	CHECK("a purgeable resource gives a purgeable handle", (MASTER(z) >> 24) == 0x60);
	t = os(0xA01C, 0, 0, 0);
	t = os(0xA122, D0(t) + 8, 0, 0);
	h = A0(t);
	CHECK("a request that needs the room purges the resource handle", h != 0 && MASTER(z) == 0);
	os(0xA023, 0, h, 0);
	pascal_h(0xA9A2, z);
	CHECK("LoadResource of a purged resource handle loads Carbon's and copies it", rcalls.loaded == 1 && MASTER(z) != 0
		&& !memcmp(gm(MASTER(z) & MASK24), "ABCDEFGHIJKLMNOP", 16));
	/* ReleaseResource */
	fixture24();
	z = get_resource(CLASSIC_FOURCC('T', 'E', 'S', 'T'), 128);
	pascal_h(0xA9A3, z);
	CHECK("ReleaseResource releases Carbon's handle", carbon_state.release_calls == 1);
	CHECK("and the zone handle is gone", classic_zone_get_state(mem.zone, z) == -1);
	/* DetachResource: the program keeps the handle */
	fixture24();
	z = get_resource(CLASSIC_FOURCC('T', 'E', 'S', 'T'), 128);
	memcpy(gm(MASTER(z) & MASK24), "xy", 2);
	pascal_h(0xA992, z);
	CHECK("DetachResource detaches Carbon's handle with the program's bytes", rcalls.detached == 1 && !memcmp(fake_data, "xyCD", 4));
	CHECK("the zone handle stays, as an ordinary one", (MASTER(z) >> 24) == 0 && IN_ZONE(MASTER(z) & MASK24)
		&& !memcmp(gm(MASTER(z) & MASK24), "xyCD", 4));
	carbon_state.res_err = 0;
	pascal_h(0xA9AA, z);
	CHECK("a detached handle is no resource any more", carbon_state.res_err == -192 && rcalls.changed == 0);

	/* The heap of the records that Darling's frameworks make for the program (classic_mem_record_heap): the zone, 8-byte aligned records */
	{
		struct classic_record_heap rh;
		uint8_t *p, *q;
		void **h;
		uint32_t z;
		long left;

		fixture24();
		CHECK("a 24-bit heap has a record heap", classic_mem_record_heap(&mem, &rh) == 1);
		p = rh.new_ptr(rh.ctx, 100);
		CHECK("a record is in the zone and 8-byte aligned", p != NULL && IN_ZONE((uint32_t)(p - arena)) && ((p - arena) & 7) == 0);
		CHECK("it is zeroed", p != NULL && p[0] == 0 && p[99] == 0);
		CHECK("the zone owns it", rh.owns_ptr(rh.ctx, p));
		memset(p, 0x55, 100);
		q = rh.new_ptr(rh.ctx, 100);
		CHECK("two records do not overlap", q != NULL && (q >= p + 100 || q + 100 <= p));
		left = classic_zone_free_mem(mem.zone);
		rh.dispose_ptr(rh.ctx, p);
		CHECK("disposing a record gives its room back", classic_zone_free_mem(mem.zone) > left);
		rh.dispose_ptr(rh.ctx, q);
		CHECK("a record that is not the zone's is not owned", !rh.owns_ptr(rh.ctx, arena + 0x20));
		h = rh.new_handle(rh.ctx, 40);
		z = h ? (uint32_t)((uint8_t *)h - arena) : 0;
		CHECK("a record handle is a zone handle with a zeroed block", h != NULL && rh.owns_handle(rh.ctx, h)
			&& classic_zone_deref(mem.zone, z) != 0 && gm(classic_zone_deref(mem.zone, z))[0] == 0 && gm(classic_zone_deref(mem.zone, z))[39] == 0);
		CHECK("it is not locked: HGetState says what it says on a Mac", classic_zone_get_state(mem.zone, z) == 0);
		memset(gm(classic_zone_deref(mem.zone, z)), 0x77, 40);
		CHECK("growing it succeeds", rh.set_handle_size(rh.ctx, h, 200) == 0 && classic_zone_deref(mem.zone, z) != 0);
		CHECK("it keeps its bytes and the new ones are zero", gm(classic_zone_deref(mem.zone, z))[39] == 0x77
			&& gm(classic_zone_deref(mem.zone, z))[40] == 0 && gm(classic_zone_deref(mem.zone, z))[199] == 0);
		CHECK("the heap reports the size of a record handle", rh.handle_size(rh.ctx, h) == 200);
		CHECK("a size no zone can hold fails", rh.set_handle_size(rh.ctx, h, 0x7FFFFFF0) != 0);
		CHECK("a failed resize leaves the size and the state", rh.handle_size(rh.ctx, h) == 200 && classic_zone_get_state(mem.zone, z) == 0);
		/* a block with another right behind it cannot grow in place: Carbon's resize moves it, and it stays unlocked afterwards */
		{
			void **grown = rh.new_handle(rh.ctx, 40);
			uint8_t *behind = rh.new_ptr(rh.ctx, 64);
			uint32_t gz = grown ? (uint32_t)((uint8_t *)grown - arena) : 0;

			CHECK("a handle with a block behind it", grown != NULL && behind != NULL);
			memset(gm(classic_zone_deref(mem.zone, gz)), 0x66, 40);
			memset(behind, 0x44, 64);
			CHECK("it grows by moving", rh.set_handle_size(rh.ctx, grown, 4000) == 0 && rh.handle_size(rh.ctx, grown) == 4000);
			CHECK("the moved handle keeps its bytes, is zero beyond them and is unlocked",
				gm(classic_zone_deref(mem.zone, gz))[39] == 0x66 && gm(classic_zone_deref(mem.zone, gz))[40] == 0
				&& gm(classic_zone_deref(mem.zone, gz))[3999] == 0 && classic_zone_get_state(mem.zone, gz) == 0);
			CHECK("the block behind it is untouched", behind[0] == 0x44 && behind[63] == 0x44);
			rh.dispose_ptr(rh.ctx, behind);
			rh.dispose_handle(rh.ctx, grown);
		}
		/* a program resizes such a handle itself (a TERec, its text): SetHandleSize moves it, and compaction leaves it alone */
		{
			void **text = rh.new_handle(rh.ctx, 40);
			uint8_t *behind = rh.new_ptr(rh.ctx, 64);
			uint32_t tz = text ? (uint32_t)((uint8_t *)text - arena) : 0, before;

			CHECK("a second handle with a block behind it", text != NULL && behind != NULL);
			memset(gm(classic_zone_deref(mem.zone, tz)), 0x55, 40);
			before = classic_zone_deref(mem.zone, tz);
			(void)classic_zone_compact(mem.zone, 0x7FFFFFF0);
			CHECK("compaction does not move it", classic_zone_deref(mem.zone, tz) == before);
			classic_zone_set_handle_size(mem.zone, tz, 4000);
			CHECK("the program's SetHandleSize grows it", mem.zone->err == 0 && classic_zone_handle_size(mem.zone, tz) == 4000
				&& gm(classic_zone_deref(mem.zone, tz))[39] == 0x55);
			rh.dispose_ptr(rh.ctx, behind);
			rh.dispose_handle(rh.ctx, text);
		}
		rh.dispose_handle(rh.ctx, h);
		CHECK("a disposed handle is gone", classic_zone_get_state(mem.zone, z) == -1);
	}

	/* The regions of the record heap: records are the system's memory, so they do not use up the partition when a region is full */
	{
		struct classic_record_heap rh;
		uint8_t *p[4];
		long free_before;
		int i, calls;

		fixture24();
		CHECK("the record heap for the regions", classic_mem_record_heap(&mem, &rh) == 1);
		CHECK("a region is taken", classic_mem_record_region(&mem, REGION_AT, REGION_LENGTH) == 1);
		region_calls = 0;
		region_left = 1;
		classic_mem_record_source(&mem, next_region, &region_left);
		free_before = classic_zone_free_mem(mem.zone);
		for (i = 0; i < 2; i++)
			p[i] = rh.new_ptr(rh.ctx, REGION_LENGTH - 0x1000);
		CHECK("the second record that does not fit asks for one more region", region_calls == 1 && p[0] && p[1]
			&& (uint32_t)(p[1] - arena) >= REGION_AT + REGION_LENGTH);
		CHECK("neither is in the partition", !IN_ZONE((uint32_t)(p[0] - arena)) && !IN_ZONE((uint32_t)(p[1] - arena))
			&& classic_zone_free_mem(mem.zone) == free_before);
		CHECK("both are the heap's, 8-byte aligned and zeroed", rh.owns_ptr(rh.ctx, p[0]) && rh.owns_ptr(rh.ctx, p[1])
			&& ((p[0] - arena) & 7) == 0 && ((p[1] - arena) & 7) == 0 && p[1][0] == 0 && p[1][REGION_LENGTH - 0x1001] == 0);
		calls = region_calls;
		p[2] = rh.new_ptr(rh.ctx, 200);
		CHECK("a small one goes where there is room", p[2] && region_calls == calls && !IN_ZONE((uint32_t)(p[2] - arena)));
		rh.dispose_ptr(rh.ctx, p[0]);
		p[3] = rh.new_ptr(rh.ctx, REGION_LENGTH - 0x1000);
		CHECK("the room of a disposed record is used again", p[3] == p[0] && region_calls == calls);
		p[0] = rh.new_ptr(rh.ctx, 0x2000);
		CHECK("with no more regions the partition takes it", region_calls == calls + 1 && p[0] && IN_ZONE((uint32_t)(p[0] - arena))
			&& classic_zone_free_mem(mem.zone) < free_before);
		rh.dispose_ptr(rh.ctx, p[0]);
		CHECK("and gets its room back", classic_zone_free_mem(mem.zone) == free_before);
		CHECK("a size over 2 GiB fails", rh.new_ptr(rh.ctx, 0x7FFFFFFF) == NULL);
		rh.dispose_ptr(rh.ctx, p[1]);
		rh.dispose_ptr(rh.ctx, p[2]);
		rh.dispose_ptr(rh.ctx, p[3]);
	}

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
