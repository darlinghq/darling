/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See cfm_appheap.h. Sources: Inside Macintosh: Memory (the routines, their C prototypes and result codes, the grow-zone
   function). */
#include "cfm_appheap.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "cfm_host.h"
#include "cfm_mixedmode.h"
#include "cfm_upp.h"
#include "classic_be.h"
#include "classic_zone.h"

#define SETTINGS_DOMAIN "org.darlinghq.classic"
#define SETTINGS_KEY "ClassicPartition"
#define CF_UTF8 0x08000100u
#define CF_NUMBER_LONG_LONG 11  /* kCFNumberLongLongType */
/* The blocks that old programs compare as signed addresses lie below 2 GiB, as they do on Mac OS X for a 32-bit process */
#define ADDRESS_LIMIT 0x80000000u
#define HINT_STEP (16u << 20)
#define HINT_FLOOR (64u << 20)

#define ERR_PARAM (-50)

/* CarbonCore's routines for the blocks that are not the zone's */
#define CARBON_ROUTINES(X) \
	X(void, DisposePtr, (void *)) \
	X(void, DisposeHandle, (void *)) \
	X(int32_t, GetPtrSize, (void *)) \
	X(int32_t, GetHandleSize, (void *)) \
	X(void, SetPtrSize, (void *, int32_t)) \
	X(void, SetHandleSize, (void *, int32_t)) \
	X(void, ReallocateHandle, (void *, int32_t)) \
	X(void, EmptyHandle, (void *)) \
	X(void, HLock, (void *)) \
	X(void, HUnlock, (void *)) \
	X(void, HPurge, (void *)) \
	X(void, HNoPurge, (void *)) \
	X(void, HSetRBit, (void *)) \
	X(void, HClrRBit, (void *)) \
	X(int8_t, HGetState, (void *)) \
	X(void, HSetState, (void *, int8_t)) \
	X(void, MoveHHi, (void *)) \
	X(void *, RecoverHandle, (void *)) \
	X(void, LMSetMemErr, (int16_t))

#define DECLARE(type, name, params) static type (*carbon_##name) params;
CARBON_ROUTINES(DECLARE)

/* CarbonCore's struct MemoryRecordHeap (MacRecordHeap.h), which the launcher does not link */
struct record_heap {
	void *ctx;
	void *(*newPtr)(void *ctx, long size);
	void (*disposePtr)(void *ctx, void *p);
	void **(*newHandle)(void *ctx, long size);
	long (*setHandleSize)(void *ctx, void **h, long size);
	void (*disposeHandle)(void *ctx, void **h);
	int (*ownsPtr)(void *ctx, const void *p);
	int (*ownsHandle)(void *ctx, void **h);
	long (*handleSize)(void *ctx, void **h);
};
static void (*carbon_set_record_heap)(const struct record_heap *);

static struct classic_zone zone;
static struct classic_glue_env env;  /* a guest address is a host address */
static pthread_mutex_t lock;
static int active;
static uint32_t partition;
static const struct cfm_host *the_host;
static uint32_t grow_proc;   /* the program's grow-zone function: a transition vector */
static void *saved_handle;   /* GZSaveHnd: the handle whose block is being resized */
static int warned_full;
static pthread_key_t growing; /* set on the thread on which the grow-zone function runs */

static uint32_t at(const void *p)
{
	return (uint32_t)(uintptr_t)p;
}

static void *ptr(uint32_t address)
{
	return (void *)(uintptr_t)address;
}

/* Ends a zone call: MemError is what the zone says, and so is the result, read while the lock is held */
static int16_t done(void)
{
	int16_t err = zone.err;

	pthread_mutex_unlock(&lock);
	carbon_LMSetMemErr(err);
	return err;
}

static void enter(void)
{
	pthread_mutex_lock(&lock);
}

static int ours(const void *p)
{
	int owned;

	enter();
	owned = classic_zone_owns(&zone, at(p));
	pthread_mutex_unlock(&lock);
	return owned;
}

static int read_memory(void *ctx, uint32_t address, unsigned size, uint32_t *value)
{
	const uint8_t *p = ptr(address);

	(void)ctx;
	*value = size == 4 ? classic_get32(p) : size == 2 ? classic_get16(p) : p[0];
	return address != 0;
}

/* The program's grow-zone function is a universal procedure pointer: a thunk that NewRoutineDescriptor made, a routine
   descriptor of the program's own, or a bare transition vector */
static int32_t call_grow_zone(int32_t need)
{
	struct cfm_rd_record r;
	uint32_t first = classic_get32(ptr(grow_proc));

	if (first >> 16 == CFM_RD_TRAP_WORD)
		return cfm_rd_parse(read_memory, NULL, grow_proc, CFM_ISA_POWERPC, &r) && r.isa == CFM_ISA_POWERPC
			? (int32_t)the_host->call(the_host->ctx, cfm_rd_proc_address(grow_proc, &r), (uint32_t)need) : 0;
	if ((first & 0xFFFF0000u) == CFM_THUNK_MARKER)
		return ((int32_t (*)(int32_t))ptr(grow_proc))(need);
	return (int32_t)the_host->call(the_host->ctx, grow_proc, (uint32_t)need);
}

/* After an allocation of need bytes that found no room: 1 to try again, when the grow-zone function freed something. It is
   called without the lock, since it calls the Memory Manager itself. A request that the function makes and that does not
   fit fails at once: the function is not entered again while it runs. */
static int grown(int32_t need)
{
	int32_t freed = 0;

	if (pthread_getspecific(growing) != NULL)
		return 0;
	if (grow_proc != 0) {
		pthread_setspecific(growing, &growing);
		freed = call_grow_zone(need);
		pthread_setspecific(growing, NULL);
	}
	if (freed > 0)
		return 1;
	if (!warned_full) {
		warned_full = 1;
		fprintf(stderr, "LaunchCFMApp: the application's partition of %u KB is full (a request for %d bytes failed); for more: defaults write "
			SETTINGS_DOMAIN " " SETTINGS_KEY " -dict-add \"<bundle identifier or path>\" -int <kilobytes>\n", partition >> 10, (int)need);
	}
	return 0;
}

/* One allocation, or one change of size, tried again for as long as the grow-zone function helps; err gets the outcome */
#define WITH_ROOM(err, need, call) \
	do { \
		int tries = 16; \
\
		for (;;) { \
			enter(); \
			call; \
			if (zone.err != CLASSIC_ERR_MEMFULL || tries-- == 0) \
				break; \
			pthread_mutex_unlock(&lock); \
			if (!grown(need)) { \
				enter(); \
				zone.err = CLASSIC_ERR_MEMFULL; \
				break; \
			} \
		} \
		err = done(); \
	} while (0)

static void *new_handle(int32_t size, int clear)
{
	uint32_t h = 0;
	int16_t err;

	WITH_ROOM(err, size, h = classic_zone_new_handle(&zone, size, clear));
	(void)err;
	return ptr(h);
}

static void *new_ptr(int32_t size, int clear)
{
	uint32_t p = 0;
	int16_t err;

	WITH_ROOM(err, size, p = classic_zone_new_ptr(&zone, size, clear));
	(void)err;
	return ptr(p);
}

static void *app_NewHandle(int32_t size) { return new_handle(size, 0); }
static void *app_NewHandleClear(int32_t size) { return new_handle(size, 1); }
static void *app_NewPtr(int32_t size) { return new_ptr(size, 0); }
static void *app_NewPtrClear(int32_t size) { return new_ptr(size, 1); }

static void *app_NewEmptyHandle(void)
{
	uint32_t h;

	enter();
	h = classic_zone_new_empty_handle(&zone);
	done();
	return ptr(h);
}

/* A routine on a block: the zone's for a block of the zone, else CarbonCore's */
#define BLOCK(name, params, block, args, call) \
	static void app_##name params \
	{ \
		if (!ours(block)) { \
			carbon_##name args; \
			return; \
		} \
		enter(); \
		call; \
		done(); \
	}
#define BLOCK_VALUE(type, name, params, block, args, value) \
	static type app_##name params \
	{ \
		type result; \
\
		if (!ours(block)) \
			return carbon_##name args; \
		enter(); \
		result = value; \
		done(); \
		return result; \
	}

static int32_t at_least_zero(int32_t size)
{
	return size < 0 ? 0 : size;
}

static int8_t state_of(void *h)
{
	int flags = classic_zone_get_state(&zone, at(h));

	return flags < 0 ? 0 : (int8_t)flags;
}

BLOCK(DisposePtr, (void *p), p, (p), classic_zone_dispose_ptr(&zone, at(p)))
BLOCK(DisposeHandle, (void *h), h, (h), classic_zone_dispose_handle(&zone, at(h)))
BLOCK(EmptyHandle, (void *h), h, (h), classic_zone_empty_handle(&zone, at(h)))
BLOCK(HLock, (void *h), h, (h), classic_zone_set_flags(&zone, at(h), CLASSIC_FLAG_LOCKED, CLASSIC_FLAG_LOCKED))
BLOCK(HUnlock, (void *h), h, (h), classic_zone_set_flags(&zone, at(h), CLASSIC_FLAG_LOCKED, 0))
BLOCK(HPurge, (void *h), h, (h), classic_zone_set_flags(&zone, at(h), CLASSIC_FLAG_PURGEABLE, CLASSIC_FLAG_PURGEABLE))
BLOCK(HNoPurge, (void *h), h, (h), classic_zone_set_flags(&zone, at(h), CLASSIC_FLAG_PURGEABLE, 0))
BLOCK(HSetRBit, (void *h), h, (h), classic_zone_set_flags(&zone, at(h), CLASSIC_FLAG_RESOURCE, CLASSIC_FLAG_RESOURCE))
BLOCK(HClrRBit, (void *h), h, (h), classic_zone_set_flags(&zone, at(h), CLASSIC_FLAG_RESOURCE, 0))
BLOCK(HSetState, (void *h, int8_t state), h, (h, state), classic_zone_set_state(&zone, at(h), (uint8_t)state))
BLOCK(MoveHHi, (void *h), h, (h), classic_zone_move_hhi(&zone, at(h)))
BLOCK_VALUE(int8_t, HGetState, (void *h), h, (h), state_of(h))
BLOCK_VALUE(void *, RecoverHandle, (void *p), p, (p), ptr(classic_zone_recover_handle(&zone, at(p))))
BLOCK_VALUE(int32_t, GetPtrSize, (void *p), p, (p), at_least_zero(classic_zone_ptr_size(&zone, at(p))))
BLOCK_VALUE(int32_t, GetHandleSize, (void *h), h, (h), at_least_zero(classic_zone_handle_size(&zone, at(h))))

/* MoveHHi, then HLock */
static void app_HLockHi(void *h)
{
	app_MoveHHi(h);
	app_HLock(h);
}

static void app_SetPtrSize(void *p, int32_t size)
{
	int16_t err;

	if (!ours(p)) {
		carbon_SetPtrSize(p, size);
		return;
	}
	WITH_ROOM(err, size, classic_zone_set_ptr_size(&zone, at(p), size));
	(void)err;
}

/* SetHandleSize on a handle of the zone: the outcome is returned, for callers that need it whatever other threads do */
static int16_t set_handle_size(void *h, int32_t size)
{
	void *before = saved_handle;
	int16_t err;

	saved_handle = h;
	WITH_ROOM(err, size, classic_zone_set_handle_size(&zone, at(h), size));
	saved_handle = before;
	return err;
}

static void app_SetHandleSize(void *h, int32_t size)
{
	if (!ours(h)) {
		carbon_SetHandleSize(h, size);
		return;
	}
	set_handle_size(h, size);
}

static void app_ReallocateHandle(void *h, int32_t size)
{
	void *before = saved_handle;
	int16_t err;

	if (!ours(h)) {
		carbon_ReallocateHandle(h, size);
		return;
	}
	saved_handle = h;
	WITH_ROOM(err, size, classic_zone_reallocate_handle(&zone, at(h), size));
	saved_handle = before;
	(void)err;
}

static int32_t app_FreeMem(void)
{
	int32_t result;

	enter();
	zone.err = 0;
	result = classic_zone_free_mem(&zone);
	done();
	return result;
}

static int32_t app_MaxBlock(void)
{
	int32_t result;

	enter();
	zone.err = 0;
	result = classic_zone_max_block(&zone);
	done();
	return result;
}

/* MaxMem(&grow): the zone does not grow of itself */
static int32_t app_MaxMem(int32_t *grow)
{
	int32_t result;

	if (grow != NULL)
		*grow = 0;
	enter();
	zone.err = 0;
	result = classic_zone_max_mem(&zone);
	done();
	return result;
}

static int32_t app_CompactMem(int32_t need)
{
	int32_t result;

	enter();
	zone.err = 0;
	result = classic_zone_compact(&zone, need);
	done();
	return result;
}

static void app_PurgeMem(int32_t need)
{
	enter();
	zone.err = 0;
	classic_zone_purge(&zone, need);
	done();
}

static void app_PurgeSpace(int32_t *total, int32_t *contig)
{
	enter();
	zone.err = 0;
	classic_zone_purge_space(&zone, total, contig);
	done();
}

static void app_ReserveMem(int32_t need)
{
	enter();
	zone.err = 0;
	classic_zone_reserve(&zone, need);
	done();
}

static void app_MoreMasters(void)
{
	enter();
	zone.err = 0;
	classic_zone_more_masters(&zone);
	done();
}

/* The partition is the zone's size from the start */
static void app_MaxApplZone(void)
{
	carbon_LMSetMemErr(0);
}

static void *app_GetApplLimit(void)
{
	return ptr(zone.base + zone.size);
}

/* The heap ends at ApplLimit: a higher one is a larger partition, within the headroom */
static void app_SetApplLimit(void *limit)
{
	uint32_t size = at(limit) - zone.base;

	enter();
	zone.err = CLASSIC_ERR_MEMFULL;
	if (at(limit) > zone.base && size <= zone.reserve && classic_zone_resize(&zone, size))
		zone.err = 0;
	done();
}

static void app_SetGrowZone(uint32_t proc)
{
	grow_proc = proc;
	carbon_LMSetMemErr(0);
}

static uint32_t app_GetGrowZone(void)
{
	return grow_proc;
}

static void *app_GZSaveHnd(void)
{
	return saved_handle;
}

/* The Memory Manager Utilities (Inside Macintosh: Memory, "Memory Manager Utilities"): the copies are the zone's blocks */
static int16_t copy_to_new(const void *from, int32_t size, void **made)
{
	void *h = new_handle(size, 0);

	*made = h;
	if (h == NULL)
		return size < 0 ? ERR_PARAM : CLASSIC_ERR_MEMFULL;
	if (size > 0 && from != NULL)
		memmove(ptr(classic_get32((const uint8_t *)h)), from, (size_t)size);
	return 0;
}

static int16_t set_contents(const void *from, void *h, int32_t offset, int32_t size)
{
	int16_t err;

	if (h == NULL)
		return CLASSIC_ERR_NILHANDLE;
	if (size < 0)
		return CLASSIC_ERR_MEMFULL;
	if (ours(h)) {
		err = set_handle_size(h, offset + size);
	} else {
		carbon_SetHandleSize(h, offset + size);
		err = carbon_GetHandleSize(h) == offset + size ? 0 : CLASSIC_ERR_MEMFULL;
	}
	if (err == 0 && size > 0 && from != NULL)
		memmove((uint8_t *)ptr(classic_get32((const uint8_t *)h)) + offset, from, (size_t)size);
	return err;
}

static int16_t result(int16_t err)
{
	carbon_LMSetMemErr(err);
	return err;
}

static int16_t app_HandToHand(void **h)
{
	void *from = *h;

	if (from == NULL || *(void **)from == NULL)
		return result(CLASSIC_ERR_NILHANDLE);
	return result(copy_to_new(*(void **)from, app_GetHandleSize(from), h));
}

static int16_t app_PtrToHand(const void *p, void **h, int32_t size)
{
	return result(copy_to_new(p, size, h));
}

static int16_t app_PtrToXHand(const void *p, void *h, int32_t size)
{
	return result(set_contents(p, h, 0, size));
}

static int16_t app_HandAndHand(void *from, void *h)
{
	int32_t size, offset;

	if (from == NULL || *(void **)from == NULL || h == NULL)
		return result(CLASSIC_ERR_NILHANDLE);
	size = app_GetHandleSize(from);
	offset = app_GetHandleSize(h);
	/* the source's block stays where it is while the other handle grows: the zone moves only the block that changes size */
	return result(set_contents(*(void **)from, h, offset, size));
}

static int16_t app_PtrAndHand(const void *p, void *h, int32_t size)
{
	if (h == NULL)
		return result(CLASSIC_ERR_NILHANDLE);
	return result(set_contents(p, h, app_GetHandleSize(h), size));
}

/* What CarbonCore asks of the zone when a framework gets a handle of the program's (MacRecordHeap.h) */
static void record_dispose_ptr(void *ctx, void *p) { (void)ctx; app_DisposePtr(p); }
static void record_dispose_handle(void *ctx, void **h) { (void)ctx; app_DisposeHandle(h); }
static int record_owns_ptr(void *ctx, const void *p) { (void)ctx; return ours(p); }
static int record_owns_handle(void *ctx, void **h) { (void)ctx; return ours(h); }
static long record_handle_size(void *ctx, void **h) { (void)ctx; return app_GetHandleSize(h); }

static long record_set_handle_size(void *ctx, void **h, long size)
{
	(void)ctx;
	return set_handle_size(h, (int32_t)size);
}

#define ROUTINE(name) { #name, (void *)app_##name }

static const struct {
	const char *name;
	void *function;
} routines[] = {
	ROUTINE(NewPtr), ROUTINE(NewPtrClear), ROUTINE(NewHandle), ROUTINE(NewHandleClear), ROUTINE(NewEmptyHandle), ROUTINE(DisposePtr),
	ROUTINE(DisposeHandle), ROUTINE(SetPtrSize), ROUTINE(SetHandleSize), ROUTINE(ReallocateHandle), ROUTINE(EmptyHandle),
	ROUTINE(GetPtrSize), ROUTINE(GetHandleSize), ROUTINE(HLock), ROUTINE(HUnlock), ROUTINE(HPurge), ROUTINE(HNoPurge),
	ROUTINE(HSetRBit), ROUTINE(HClrRBit), ROUTINE(HGetState), ROUTINE(HSetState), ROUTINE(MoveHHi), ROUTINE(HLockHi),
	ROUTINE(RecoverHandle), ROUTINE(FreeMem), ROUTINE(MaxBlock), ROUTINE(MaxMem), ROUTINE(CompactMem), ROUTINE(PurgeMem),
	ROUTINE(PurgeSpace), ROUTINE(ReserveMem), ROUTINE(MoreMasters), ROUTINE(MaxApplZone), ROUTINE(SetApplLimit),
	ROUTINE(GetApplLimit), ROUTINE(SetGrowZone), ROUTINE(GetGrowZone), ROUTINE(GZSaveHnd), ROUTINE(HandToHand), ROUTINE(PtrToHand),
	ROUTINE(PtrToXHand), ROUTINE(HandAndHand), ROUTINE(PtrAndHand),
	{ "LMGetApplLimit", (void *)app_GetApplLimit },
};

void *cfm_appheap_routine(const char *name)
{
	size_t i;

	if (!active)
		return NULL;
	for (i = 0; i < sizeof routines / sizeof routines[0]; i++)
		if (strcmp(routines[i].name, name) == 0)
			return routines[i].function;
	return NULL;
}

/* The user's size for the program in bytes, or -1 when there is none */
static int64_t user_size(const struct cfm_host *host, const char *path)
{
	const void *(*string)(const void *, const char *, uint32_t) = (__typeof__(string))host->find_routine(host->ctx, "CFStringCreateWithCString");
	const void *(*copy)(const void *, const void *) = (__typeof__(copy))host->find_routine(host->ctx, "CFPreferencesCopyAppValue");
	const void *(*value_of)(const void *, const void *) = (__typeof__(value_of))host->find_routine(host->ctx, "CFDictionaryGetValue");
	unsigned long (*type_of)(const void *) = (__typeof__(type_of))host->find_routine(host->ctx, "CFGetTypeID");
	unsigned long (*dictionary_type)(void) = (__typeof__(dictionary_type))host->find_routine(host->ctx, "CFDictionaryGetTypeID");
	unsigned long (*number_type)(void) = (__typeof__(number_type))host->find_routine(host->ctx, "CFNumberGetTypeID");
	uint8_t (*number)(const void *, long, void *) = (__typeof__(number))host->find_routine(host->ctx, "CFNumberGetValue");
	const void *(*bundle)(void) = (__typeof__(bundle))host->find_routine(host->ctx, "CFBundleGetMainBundle");
	const void *(*identifier)(const void *) = (__typeof__(identifier))host->find_routine(host->ctx, "CFBundleGetIdentifier");
	void (*release)(const void *) = (__typeof__(release))host->find_routine(host->ctx, "CFRelease");
	const void *key, *domain, *dictionary, *name, *value = NULL;
	long long kilobytes = -1;

	if (!string || !copy || !value_of || !type_of || !dictionary_type || !number_type || !number || !release)
		return -1;
	key = string(NULL, SETTINGS_KEY, CF_UTF8);
	domain = string(NULL, SETTINGS_DOMAIN, CF_UTF8);
	dictionary = key && domain ? copy(key, domain) : NULL;
	if (dictionary != NULL && type_of(dictionary) == dictionary_type()) {
		if (bundle && identifier && bundle() != NULL && (name = identifier(bundle())) != NULL)
			value = value_of(dictionary, name);
		if (value == NULL && (name = string(NULL, path, CF_UTF8)) != NULL) {
			value = value_of(dictionary, name);
			release(name);
		}
		if (value == NULL || type_of(value) != number_type() || !number(value, CF_NUMBER_LONG_LONG, &kilobytes))
			kilobytes = -1;
	}
	if (dictionary != NULL)
		release(dictionary);
	if (key != NULL)
		release(key);
	if (domain != NULL)
		release(domain);
	return kilobytes < 0 || kilobytes > (long long)(ADDRESS_LIMIT >> 10) ? -1 : kilobytes * 1024;
}

/* Memory below 2 GiB: where the kernel puts it, else at one of a row of hints downwards from the limit. A hint never
   replaces a mapping that is there. */
static void *map_low(uint64_t length)
{
	uint64_t hint = 0;

	if (length >= ADDRESS_LIMIT)
		return MAP_FAILED;
	for (;;) {
		void *memory = mmap(ptr((uint32_t)hint), (size_t)length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);

		if (memory != MAP_FAILED) {
			if ((uint64_t)at(memory) + length <= ADDRESS_LIMIT)
				return memory;
			munmap(memory, (size_t)length);
		}
		if (hint == 0)
			hint = (ADDRESS_LIMIT - length) & ~(uint64_t)0xFFFFF;
		else if (hint > HINT_FLOOR + HINT_STEP)
			hint -= HINT_STEP;
		else
			return MAP_FAILED;
	}
}

int cfm_appheap_init(const struct cfm_host *host, const char *path, uint32_t size)
{
	static const struct record_heap record = { .disposePtr = record_dispose_ptr, .setHandleSize = record_set_handle_size,
		.disposeHandle = record_dispose_handle, .ownsPtr = record_owns_ptr, .ownsHandle = record_owns_handle,
		.handleSize = record_handle_size };
	pthread_mutexattr_t recursive;
	int64_t user;
	uint64_t length;
	void *memory;

	if (host->find_routine == NULL)
		return 0;
#define FIND(type, name, params) \
	if ((carbon_##name = (__typeof__(carbon_##name))host->find_routine(host->ctx, #name)) == NULL) \
		return 0;
	CARBON_ROUTINES(FIND)
#undef FIND
	carbon_set_record_heap = (__typeof__(carbon_set_record_heap))host->find_routine(host->ctx, "_MemorySetRecordHeap");
	if (carbon_set_record_heap == NULL)
		return 0;
	user = user_size(host, path);
	if (user == 0)
		return 0;
	partition = user > 0 ? (uint32_t)user : size != 0 ? size : CFM_APPHEAP_DEFAULT;
	partition = partition < 4096 ? 4096 : partition & ~3u;
	length = (uint64_t)partition + CFM_APPHEAP_HEADROOM;
	memory = map_low(length);
	if (memory == MAP_FAILED || !classic_zone_init(&zone, &env, at(memory), (uint32_t)length, partition)) {
		fprintf(stderr, "LaunchCFMApp: %s: warning: no room for a partition of %u KB below 2 GiB; the application uses the system's heap\n",
			path, partition >> 10);
		return 0;
	}
	zone.still = 1;
	/* recursive: a callback of the program that runs on the thread that holds the lock must not stop there */
	pthread_mutexattr_init(&recursive);
	pthread_mutexattr_settype(&recursive, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&lock, &recursive);
	pthread_key_create(&growing, NULL);
	the_host = host;
	active = 1;
	carbon_set_record_heap(&record);
	return 1;
}

void cfm_appheap_release(void *p)
{
	if (!active || !ours(p))
		return;
	enter();
	if (classic_zone_ptr_size(&zone, at(p)) >= 0)
		classic_zone_dispose_ptr(&zone, at(p));
	zone.err = 0;
	done();
}
