/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_backend.h"

#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sched.h>
#include <dirent.h>
#include <limits.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

enum { CODE = 0x1000, DATA = 0x2000, RENDEZVOUS = 0x3000, DATA_PAIR = 0x4000 };

// The whole test runs twice: with one translation cache for every CPU of a process (the default), and with
// DARLING_EMU_ARM64_PRIVATE_CODE.
static uint32_t code_flags;

struct memory {
	uint32_t code[24];
	_Atomic uint64_t data;
	uint64_t pair[2];
	pthread_barrier_t* barrier;
};

static bool read_memory(void* context, uint64_t address, void* data, size_t size, bool execute)
{
	struct memory* memory = context;
	if (address >= CODE && size <= sizeof(memory->code) &&
		address - CODE <= sizeof(memory->code) - size) {
		memcpy(data, (const char*)memory->code + (address - CODE), size);
		return true;
	}
	if (!execute && address == DATA && size == sizeof(memory->data)) {
		const uint64_t value = atomic_load(&memory->data);
		memcpy(data, &value, size);
		return true;
	}
	return false;
}

static bool write_memory(void* context, uint64_t address, const void* data, size_t size)
{
	struct memory* memory = context;
	if (address == RENDEZVOUS && memory->barrier && size == sizeof(uint64_t)) {
		pthread_barrier_wait(memory->barrier);
		return true;
	}
	if (address != DATA || size != sizeof(uint64_t))
		return false;
	uint64_t value;
	memcpy(&value, data, sizeof(value));
	atomic_store(&memory->data, value);
	return true;
}

static enum darling_emu_arm64_exchange compare_exchange(void* context, uint64_t address,
	void* expected, const void* replacement, size_t size)
{
	struct memory* memory = context;
	if (address == DATA_PAIR && size == sizeof(memory->pair)) {
		/* The pair fixture uses a single CPU. */
		if (memcmp(expected, memory->pair, size) != 0) {
			memcpy(expected, memory->pair, size);
			return DARLING_EMU_ARM64_MISMATCH;
		}
		memcpy(memory->pair, replacement, size);
		return DARLING_EMU_ARM64_EXCHANGED;
	}
	if (address != DATA || size != sizeof(memory->data))
		return DARLING_EMU_ARM64_EXCHANGE_FAULT;
	uint64_t old_value, new_value;
	memcpy(&old_value, expected, size);
	memcpy(&new_value, replacement, size);
	if (atomic_compare_exchange_strong(&memory->data, &old_value, new_value))
		return DARLING_EMU_ARM64_EXCHANGED;
	memcpy(expected, &old_value, size);
	return DARLING_EMU_ARM64_MISMATCH;
}

enum { ATOMIC_ADD = CODE + 68, ATOMIC_CAS = CODE + 76, ATOMIC_CASP = CODE + 84, ADD_ITERATIONS = 4096 };

static void* concurrent_add(void* context)
{
	struct darling_emu_arm64* cpu = context;
	for (unsigned i = 0; i < ADD_ITERATIONS; ++i) {
		struct darling_emu_arm64_state state = {.pc = ATOMIC_ADD, .x = {1, 0, DATA}};
		CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC);
	}
	return NULL;
}

static void test_lse(struct darling_emu_arm64* cpu, struct darling_emu_arm64* second, struct memory* memory)
{
	memory->data = 0;
	pthread_t worker;
	CHECK(pthread_create(&worker, NULL, concurrent_add, second) == 0);
	concurrent_add(cpu);
	CHECK(pthread_join(worker, NULL) == 0);
	CHECK(memory->data == 2 * ADD_ITERATIONS);

	struct darling_emu_arm64_state state = {.pc = ATOMIC_CAS, .x = {0, 9, DATA}};
	CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC);
	CHECK(state.x[0] == 2 * ADD_ITERATIONS && memory->data == state.x[0]);
	state.pc = ATOMIC_CAS;
	CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC);
	CHECK(state.x[0] == 2 * ADD_ITERATIONS && memory->data == 9);

	state = (struct darling_emu_arm64_state){.pc = ATOMIC_CASP, .x = {1, 2, 3, 4, DATA_PAIR}};
	CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC);
	CHECK(state.x[0] == 0 && state.x[1] == 0);
	CHECK(memory->pair[0] == 0 && memory->pair[1] == 0);
	state.pc = ATOMIC_CASP;
	CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC);
	CHECK(state.x[0] == 0 && state.x[1] == 0);
	CHECK(memory->pair[0] == 3 && memory->pair[1] == 4);

	state.pc = ATOMIC_CASP;
	state.x[4] = CODE;
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == CODE && state.pc == ATOMIC_CASP);
}

struct run_args {
	struct darling_emu_arm64* cpu;
	uint64_t exclusive_status;
};

static void* concurrent_exclusive(void* context)
{
	struct run_args* args = context;
	struct darling_emu_arm64_state state = {
		.pc = CODE + 44, .x = {0, 0, DATA, RENDEZVOUS},
	};
	CHECK(darling_emu_arm64_run(args->cpu, &state).reason == DARLING_EMU_ARM64_SVC);
	args->exclusive_status = state.x[4];
	return NULL;
}

static _Thread_local struct darling_emu_arm64* signal_cpu;

static void interrupt_from_signal(int signum)
{
	(void)signum;
	darling_emu_arm64_interrupt(signal_cpu);
}

static void* run_until_interrupted(void* context)
{
	struct darling_emu_arm64* cpu = context;
	signal_cpu = cpu;
	struct darling_emu_arm64_state state = {
		.pc = CODE + 60, .x = {42, 0, DATA, RENDEZVOUS, 0, CODE + 64},
	};
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_INTERRUPTED);
	CHECK(stop.address == CODE + 64 && state.pc == stop.address);
	CHECK(state.x[0] == 42);
	return NULL;
}

// The same, but the loop is a RET that returns to itself, which continues through the return stack buffer or the
// fast dispatch table without leaving translated code.
static void* run_return_loop_until_interrupted(void* context)
{
	struct darling_emu_arm64* cpu = context;
	signal_cpu = cpu;
	struct darling_emu_arm64_state state = {
		.pc = CODE + 60, .x = {42, 0, DATA, RENDEZVOUS, 0, CODE + 92, [30] = CODE + 92},
	};
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_INTERRUPTED);
	CHECK(stop.address == CODE + 92 && state.pc == stop.address);
	CHECK(state.x[0] == 42 && state.x[30] == CODE + 92);
	return NULL;
}

/*
 * Destroying a CPU while another CPU is in an exclusive store. The store callback runs with Dynarmic's exclusive
 * monitor locked and, in mldr, takes the VM lock; an unmap holds the VM lock while it invalidates the CPUs' code,
 * which takes the CPU list's lock. So destroying a CPU must not lock the monitor while it holds the CPU list's
 * lock, or the three threads wait on each other for ever.
 */
struct lock_order {
	uint32_t code[4];
	_Atomic uint64_t data;
	pthread_rwlock_t vm;
	sem_t in_store;
	struct darling_emu_arm64_process* process;
	struct darling_emu_arm64* storing;
	struct darling_emu_arm64* doomed;
	uint64_t status;
};

static bool lock_order_read(void* context, uint64_t address, void* data, size_t size, bool execute)
{
	struct lock_order* order = context;
	if (address >= CODE && size <= sizeof(order->code) && address - CODE <= sizeof(order->code) - size) {
		memcpy(data, (const char*)order->code + (address - CODE), size);
		return true;
	}
	if (!execute && address == DATA && size == sizeof(uint64_t)) {
		const uint64_t value = atomic_load(&order->data);
		memcpy(data, &value, size);
		return true;
	}
	return false;
}

static bool lock_order_write(void* context, uint64_t address, const void* data, size_t size)
{
	(void)context; (void)address; (void)data; (void)size;
	return false;
}

static enum darling_emu_arm64_exchange lock_order_exchange(void* context, uint64_t address,
	void* expected, const void* replacement, size_t size)
{
	struct lock_order* order = context;
	if (address != DATA || size != sizeof(uint64_t))
		return DARLING_EMU_ARM64_EXCHANGE_FAULT;
	sem_post(&order->in_store);
	pthread_rwlock_wrlock(&order->vm);
	uint64_t old_value, new_value;
	memcpy(&old_value, expected, size);
	memcpy(&new_value, replacement, size);
	const bool exchanged = atomic_compare_exchange_strong(&order->data, &old_value, new_value);
	pthread_rwlock_unlock(&order->vm);
	if (exchanged)
		return DARLING_EMU_ARM64_EXCHANGED;
	memcpy(expected, &old_value, size);
	return DARLING_EMU_ARM64_MISMATCH;
}

static void* lock_order_store(void* context)
{
	struct lock_order* order = context;
	struct darling_emu_arm64_state state = {.pc = CODE, .x = {0, 0, DATA}};
	CHECK(darling_emu_arm64_run(order->storing, &state).reason == DARLING_EMU_ARM64_SVC);
	order->status = state.x[4];
	return NULL;
}

static void* lock_order_destroy(void* context)
{
	struct lock_order* order = context;
	darling_emu_arm64_destroy(order->doomed);
	return NULL;
}

static void* lock_order_watchdog(void* context)
{
	(void)context;
	sleep(20);
	fprintf(stderr, "%s: destroying a CPU during an exclusive store deadlocked\n", __FILE__);
	_exit(1);
}

static void test_destroy_during_exclusive_store(void)
{
	struct lock_order order = {
		.code = {
			0xc85f7c40, // ldxr x0, [x2]
			0x91000400, // add x0, x0, #1
			0xc8047c40, // stxr w4, x0, [x2]
			0xd4000001, // svc #0
		},
		.data = 5,
		.status = 2,
	};
	CHECK(pthread_rwlock_init(&order.vm, NULL) == 0);
	CHECK(sem_init(&order.in_store, 0, 0) == 0);
	const struct darling_emu_arm64_memory callbacks = {&order, lock_order_read, lock_order_write, lock_order_exchange};
	order.process = darling_emu_arm64_create_process(2, code_flags, 0);
	CHECK(order.process);
	order.storing = darling_emu_arm64_create(order.process, &callbacks);
	order.doomed = darling_emu_arm64_create(order.process, &callbacks);
	CHECK(order.storing && order.doomed);

	pthread_t watchdog, storer, destroyer;
	CHECK(pthread_create(&watchdog, NULL, lock_order_watchdog, NULL) == 0);
	// an unmap in progress: it holds the VM lock
	CHECK(pthread_rwlock_wrlock(&order.vm) == 0);
	CHECK(pthread_create(&storer, NULL, lock_order_store, &order) == 0);
	// the store is in its callback, with the monitor locked, waiting for the VM lock
	CHECK(sem_wait(&order.in_store) == 0);
	CHECK(pthread_create(&destroyer, NULL, lock_order_destroy, &order) == 0);
	usleep(200 * 1000);
	// the unmap invalidates the CPUs' code before it lets the VM lock go
	darling_emu_arm64_invalidate(order.process, CODE, sizeof(order.code));
	CHECK(pthread_rwlock_unlock(&order.vm) == 0);
	CHECK(pthread_join(storer, NULL) == 0);
	CHECK(pthread_join(destroyer, NULL) == 0);
	// sleep() is a cancellation point
	CHECK(pthread_cancel(watchdog) == 0 && pthread_join(watchdog, NULL) == 0);
	CHECK(order.status == 0 && order.data == 6);

	darling_emu_arm64_destroy(order.storing);
	darling_emu_arm64_destroy_process(order.process);
	CHECK(sem_destroy(&order.in_store) == 0);
	CHECK(pthread_rwlock_destroy(&order.vm) == 0);
}

/*
 * DARLING_EMU_ARM64_DIRECT_MEMORY: guest addresses are host addresses. The callbacks below stand in for mldr's VM: a
 * table of page protections, kept equal to the host protections, under a read-write lock that unmaps and
 * protection changes take for writing.
 */
enum { DIRECT_PAGES = 8, DIRECT_PAGE = 16384, RACE_ROUNDS = 64 };

struct direct {
	uint32_t* code;
	uint8_t* pages;
	int prot[DIRECT_PAGES];
	pthread_rwlock_t lock;
	_Atomic unsigned long data_calls;
};

static struct direct direct;

static bool direct_allowed(uint64_t address, size_t size, int prot)
{
	const uint64_t base = (uintptr_t)direct.pages;
	if (address < base || size > DIRECT_PAGES * DIRECT_PAGE || address - base > DIRECT_PAGES * DIRECT_PAGE - size)
		return false;
	for (uint64_t page = (address - base) / DIRECT_PAGE; page <= (address - base + size - 1) / DIRECT_PAGE; ++page) {
		if ((direct.prot[page] & prot) != prot)
			return false;
	}
	return true;
}

static bool direct_read(void* context, uint64_t address, void* data, size_t size, bool execute)
{
	(void)context;
	const uint64_t code = (uintptr_t)direct.code;
	if (execute) {
		if (address < code || address - code > DIRECT_PAGE - size)
			return false;
		memcpy(data, (const void*)(uintptr_t)address, size);
		return true;
	}
	// Not counted: the backend reads the TPIDRRO_EL0 word (in the last page) when a run ends.
	if (address - (uintptr_t)direct.pages < (DIRECT_PAGES - 1) * DIRECT_PAGE)
		atomic_fetch_add(&direct.data_calls, 1);
	pthread_rwlock_rdlock(&direct.lock);
	const bool allowed = direct_allowed(address, size, PROT_READ);
	if (allowed)
		memcpy(data, (const void*)(uintptr_t)address, size);
	pthread_rwlock_unlock(&direct.lock);
	return allowed;
}

static bool direct_write(void* context, uint64_t address, const void* data, size_t size)
{
	(void)context;
	atomic_fetch_add(&direct.data_calls, 1);
	pthread_rwlock_rdlock(&direct.lock);
	const bool allowed = direct_allowed(address, size, PROT_WRITE);
	if (allowed)
		memcpy((void*)(uintptr_t)address, data, size);
	pthread_rwlock_unlock(&direct.lock);
	return allowed;
}

static enum darling_emu_arm64_exchange direct_exchange(void* context, uint64_t address,
	void* expected, const void* replacement, size_t size)
{
	(void)context;
	atomic_fetch_add(&direct.data_calls, 1);
	if (size != sizeof(uint64_t))
		return DARLING_EMU_ARM64_EXCHANGE_FAULT;
	pthread_rwlock_rdlock(&direct.lock);
	enum darling_emu_arm64_exchange result = DARLING_EMU_ARM64_EXCHANGE_FAULT;
	if (direct_allowed(address, size, PROT_READ | PROT_WRITE)) {
		uint64_t old_value, new_value;
		memcpy(&old_value, expected, size);
		memcpy(&new_value, replacement, size);
		if (__atomic_compare_exchange_n((uint64_t*)(uintptr_t)address, &old_value, new_value, false,
				__ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
			result = DARLING_EMU_ARM64_EXCHANGED;
		} else {
			memcpy(expected, &old_value, size);
			result = DARLING_EMU_ARM64_MISMATCH;
		}
	}
	pthread_rwlock_unlock(&direct.lock);
	return result;
}

static uint8_t* direct_page(unsigned index)
{
	return direct.pages + (size_t)index * DIRECT_PAGE;
}

// Changes a page's protection, or unmaps it (prot < 0), like an mprotect or munmap of another guest thread.
static void direct_protect(unsigned index, int prot)
{
	pthread_rwlock_wrlock(&direct.lock);
	direct.prot[index] = prot < 0 ? PROT_NONE : prot;
	if (prot < 0)
		CHECK(munmap(direct_page(index), DIRECT_PAGE) == 0);
	else
		CHECK(mprotect(direct_page(index), DIRECT_PAGE, prot) == 0);
	pthread_rwlock_unlock(&direct.lock);
}

static void direct_restore(unsigned index)
{
	pthread_rwlock_wrlock(&direct.lock);
	CHECK(mmap(direct_page(index), DIRECT_PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED,
		-1, 0) == direct_page(index));
	direct.prot[index] = PROT_READ | PROT_WRITE;
	pthread_rwlock_unlock(&direct.lock);
}

// Guest registers written twice in one block, with a load, a store and a forward conditional branch (a side exit) in
// between. Translated code may drop the first write of each (a later one replaces it), but wherever the block is left,
// the state must hold the value each register had there: x9 and x11 (a W write, so its upper half is zero), and x1,
// which translated code keeps in a host register.
#define DEFERRED_CODE \
	0xd2800029, /* movz x9, #1 */ \
	0x1280000b, /* mov w11, #-1 */ \
	0xd28000e1, /* movz x1, #7 */ \
	0xf9400004, /* ldr x4, [x0]: x9 = 1, x11 = 0xffffffff, x1 = 7 (+12) */ \
	0xd2800069, /* movz x9, #3 */ \
	0xd280012b, /* movz x11, #9 */ \
	0xd2800101, /* movz x1, #8 */ \
	0xf9000049, /* str x9, [x2]: x9 = 3, x11 = 9, x1 = 8 (+28) */ \
	0xb5000083, /* cbnz x3, +16: to the svc #1 with x9 = 3, x11 = 9 */ \
	0xd28000a9, /* movz x9, #5 */ \
	0xd28000cb, /* movz x11, #6 */ \
	0xd4000001, /* svc #0 (+44) */ \
	0xd4000021, /* svc #1 (+48) */
enum { DEFERRED_LOAD = 12, DEFERRED_STORE = 28, DEFERRED_SVC0 = 48, DEFERRED_SVC1 = 52 };

enum {
	DIRECT_LOAD_LOOP = 0,  // x2 += [x0], x3 times
	DIRECT_STORE = 20,     // [x0] = x1
	DIRECT_LDADD = 28,     // x2 = [x0], [x0] += x1
	DIRECT_CAS = 36,       // compare [x0] with x1, store x2
	DIRECT_TPIDRRO = 44,   // x1 = TPIDRRO_EL0
	DIRECT_SPIN = 52,      // b .
	DIRECT_STORE_LOOP = 56, // [x0] = x1, x3 times
	DIRECT_MOV = 72,       // x1 = 1 (rewritten by the test)
	DIRECT_IC = 80,        // IC IVAU of x0
	DIRECT_EXCLUSIVE = 88, // [x0] += x1 with LDXR/STXR, x2 = the sum
	DIRECT_PRECISE = 108,  // x2 += 1, load from [x0], x2 += 1
	DIRECT_BARRIERS = 124, // DMB ISHLD, DMB ISHST, DMB ISH
	DIRECT_REGISTERS = 140, // x0 += 1, x1 += 1, sp -= 16, cmp, bl, load from [x2]
	DIRECT_DEFERRED = 172, // deferred_code: registers written twice around a load, a store and a side exit
};

static const uint32_t direct_code[] = {
	0xf9400001, // ldr x1, [x0]
	0x8b010042, // add x2, x2, x1
	0xf1000463, // subs x3, x3, #1
	0x54ffffa1, // b.ne -12
	0xd4000001, // svc #0
	0xf9000001, // str x1, [x0]
	0xd4000001, // svc #0
	0xf8e10002, // ldaddal x1, x2, [x0]
	0xd4000001, // svc #0
	0xc8e1fc02, // casal x1, x2, [x0]
	0xd4000001, // svc #0
	0xd53bd061, // mrs x1, tpidrro_el0
	0xd4000001, // svc #0
	0x14000000, // b .
	0xf9000001, // str x1, [x0]
	0xf1000463, // subs x3, x3, #1
	0x54ffffc1, // b.ne -8
	0xd4000001, // svc #0
	0xd2800021, // movz x1, #1
	0xd4000001, // svc #0
	0xd50b7520, // ic ivau, x0
	0xd4000001, // svc #0
	0xc85f7c02, // ldxr x2, [x0]
	0x8b010042, // add x2, x2, x1
	0xc8047c02, // stxr w4, x2, [x0]
	0x35ffffa4, // cbnz w4, -12
	0xd4000001, // svc #0
	0x91000442, // add x2, x2, #1
	0xf9400006, // ldr x6, [x0]
	0x91000442, // add x2, x2, #1
	0xd4000001, // svc #0
	0xd50339bf, // dmb ishld
	0xd5033abf, // dmb ishst
	0xd5033bbf, // dmb ish
	0xd4000001, // svc #0
	0x91000400, // add x0, x0, #1
	0x91000421, // add x1, x1, #1
	0xd10043ff, // sub sp, sp, #0x10
	0xeb00001f, // cmp x0, x0
	0x94000002, // bl +8
	0xd4200000, // brk #0
	0xf9400046, // ldr x6, [x2]
	0xd4000001, // svc #0
	DEFERRED_CODE
};

// Runs DEFERRED_CODE at pc: a load from bad, a store to read_only, and with good both paths of the side exit.
// swap_good replaces the word at good and returns what it held.
static void deferred_check(struct darling_emu_arm64* cpu, uint64_t pc, uint64_t bad, uint64_t good, uint64_t read_only,
	uint64_t (*swap_good)(uint64_t good, uint64_t value))
{
	for (int round = 0; round < 2; ++round) {
		struct darling_emu_arm64_state state = {.x = {bad, 0, good, 1, 0x44, [9] = ~UINT64_C(0), [11] = ~UINT64_C(0)},
			.pc = pc};
		struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == bad && state.pc == pc + DEFERRED_LOAD);
		CHECK(state.x[9] == 1 && state.x[11] == UINT64_C(0xffffffff) && state.x[1] == 7 && state.x[4] == 0x44);

		state = (struct darling_emu_arm64_state){.x = {good, 0, read_only, 1, [11] = ~UINT64_C(0)}, .pc = pc};
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == read_only &&
			state.pc == pc + DEFERRED_STORE);
		CHECK(state.x[9] == 3 && state.x[11] == 9 && state.x[1] == 8);

		swap_good(good, 0);
		state = (struct darling_emu_arm64_state){.x = {good, 0, good, 1}, .pc = pc};
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && stop.immediate == 1 && state.pc == pc + DEFERRED_SVC1);
		CHECK(state.x[9] == 3 && state.x[11] == 9 && state.x[1] == 8 && swap_good(good, 0) == 3);

		state = (struct darling_emu_arm64_state){.x = {good, 0, good, 0}, .pc = pc};
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && stop.immediate == 0 && state.pc == pc + DEFERRED_SVC0);
		CHECK(state.x[9] == 5 && state.x[11] == 6 && state.x[1] == 8);
	}
}

static uint64_t direct_swap(uint64_t address, uint64_t value)
{
	return __atomic_exchange_n((uint64_t*)(uintptr_t)address, value, __ATOMIC_SEQ_CST);
}

static struct darling_emu_arm64_exit direct_run(struct darling_emu_arm64* cpu, uint64_t offset,
	uint64_t x0, uint64_t x1, uint64_t x2, uint64_t x3, struct darling_emu_arm64_state* out)
{
	struct darling_emu_arm64_state state = {
		.pc = (uintptr_t)direct.code + offset, .x = {x0, x1, x2, x3},
	};
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	if (out)
		*out = state;
	return stop;
}

struct direct_race {
	struct darling_emu_arm64* cpu;
	uint64_t offset;
	uint64_t address;
	_Atomic bool started;
	struct darling_emu_arm64_exit stop;
};

static void* direct_race_run(void* context)
{
	struct direct_race* race = context;
	atomic_store(&race->started, true);
	// Loops until the access faults (a count this large does not run out first).
	race->stop = direct_run(race->cpu, race->offset, race->address, 1, 0, UINT64_C(1) << 62, NULL);
	return NULL;
}

// One CPU loops over a page while this thread takes the page away. The loop's direct access then faults in the
// host, which must end in the callback's fault for the guest, not in a crash. A fresh CPU every round, because a
// faulting access is retranslated to use the callbacks (in a shared cache, for every CPU).
static void test_direct_race(struct darling_emu_arm64_process* process, const struct darling_emu_arm64_memory* callbacks,
	uint64_t offset, int prot, enum darling_emu_arm64_stop expected)
{
	for (unsigned round = 0; round < RACE_ROUNDS; ++round) {
		const unsigned index = 4 + round % 2;
		struct direct_race race = {.offset = offset, .address = (uintptr_t)direct_page(index) + 8 * (round % 64)};
		race.cpu = darling_emu_arm64_create(process, callbacks);
		CHECK(race.cpu);
		const unsigned long calls = atomic_load(&direct.data_calls);
		pthread_t worker;
		CHECK(pthread_create(&worker, NULL, direct_race_run, &race) == 0);
		while (!atomic_load(&race.started))
			sched_yield();
		usleep(1000 + 100 * (round % 8));
		direct_protect(index, prot);
		CHECK(pthread_join(worker, NULL) == 0);
		CHECK(race.stop.reason == expected && race.stop.address == race.address);
		// The loop itself ran without the callbacks; only the fault reached them. With a shared cache the loop
		// retranslated in the first round is what later CPUs run, so only private caches start every round anew.
		if (code_flags & DARLING_EMU_ARM64_PRIVATE_CODE)
			CHECK(atomic_load(&direct.data_calls) - calls <= 1);
		darling_emu_arm64_destroy(race.cpu);
		direct_restore(index);
	}
}

static _Atomic unsigned sent_faults;

static void direct_fault_handler(int signum, siginfo_t* info, void* context)
{
	(void)context;
	if (info->si_code > 0) {
		// A fault the backend did not take as its own.
		static const char message[] = "dynarmic test: unexpected host fault\n";
		write(2, message, sizeof(message) - 1);
		_exit(3);
	}
	(void)signum;
	atomic_fetch_add(&sent_faults, 1);
	if (signal_cpu)
		darling_emu_arm64_interrupt(signal_cpu);
}

static void* direct_spin(void* context)
{
	struct direct_race* race = context;
	signal_cpu = race->cpu;
	atomic_store(&race->started, true);
	race->stop = direct_run(race->cpu, DIRECT_SPIN, 0, 0, 0, 0, NULL);
	return NULL;
}

static void test_direct_memory(void)
{
	struct darling_emu_arm64_process* process =
		darling_emu_arm64_create_process(4, DARLING_EMU_ARM64_DIRECT_MEMORY | code_flags, 0);
	CHECK(process);
	// It runs once with a shared and once with private translation caches.
	atomic_store(&direct.data_calls, 0);
	atomic_store(&sent_faults, 0);
	CHECK(pthread_rwlock_init(&direct.lock, NULL) == 0);
	direct.code = mmap(NULL, DIRECT_PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	direct.pages = mmap(NULL, DIRECT_PAGES * DIRECT_PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(direct.code != MAP_FAILED && direct.pages != MAP_FAILED);
	memcpy(direct.code, direct_code, sizeof(direct_code));
	for (unsigned i = 0; i < DIRECT_PAGES; ++i)
		direct.prot[i] = PROT_READ | PROT_WRITE;
	uint64_t* tsd = (uint64_t*)direct_page(7);
	*tsd = 0x1234;
	const struct darling_emu_arm64_memory callbacks = {NULL, direct_read, direct_write, direct_exchange,
		(uintptr_t)tsd};
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);

	// Plain loads and stores do not call back.
	uint64_t* data = (uint64_t*)direct_page(0);
	*data = 5;
	struct darling_emu_arm64_state state;
	struct darling_emu_arm64_exit stop = direct_run(cpu, DIRECT_LOAD_LOOP, (uintptr_t)data, 0, 0, 1000, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[2] == 5000);
	stop = direct_run(cpu, DIRECT_STORE, (uintptr_t)data, 9, 0, 0, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && *data == 9);
	CHECK(atomic_load(&direct.data_calls) == 0);

	// Atomics do not call back either.
	stop = direct_run(cpu, DIRECT_LDADD, (uintptr_t)data, 3, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[2] == 9 && *data == 12);
	stop = direct_run(cpu, DIRECT_CAS, (uintptr_t)data, 12, 20, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[1] == 12 && *data == 20);
	stop = direct_run(cpu, DIRECT_CAS, (uintptr_t)data, 12, 30, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[1] == 20 && *data == 20);
	CHECK(atomic_load(&direct.data_calls) == 0);

	// Barriers of each access type.
	stop = direct_run(cpu, DIRECT_BARRIERS, 0, 0, 0, 0, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC);

	// Exclusive loads and stores do not call back either.
	const unsigned long before_exclusive = atomic_load(&direct.data_calls);
	stop = direct_run(cpu, DIRECT_EXCLUSIVE, (uintptr_t)data, 5, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[2] == 25 && *data == 25);
	CHECK(atomic_load(&direct.data_calls) == before_exclusive);

	// Loads, stores and atomics ignore the top byte of the address: Darwin has top-byte-ignore on for data.
	const uint64_t with_tag = (uintptr_t)data | UINT64_C(0xc0) << 56;
	*data = 5;
	stop = direct_run(cpu, DIRECT_LOAD_LOOP, with_tag, 0, 0, 1000, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[2] == 5000);
	stop = direct_run(cpu, DIRECT_STORE, with_tag, 9, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && *data == 9 && state.x[0] == with_tag);
	stop = direct_run(cpu, DIRECT_LDADD, with_tag, 3, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[2] == 9 && *data == 12);
	stop = direct_run(cpu, DIRECT_CAS, with_tag, 12, 20, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[1] == 12 && *data == 20);
	stop = direct_run(cpu, DIRECT_EXCLUSIVE, with_tag, 5, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[2] == 25 && *data == 25);

	// A page without read access, a read-only page and an unmapped page: the host refuses the direct access and
	// the callbacks report the guest fault.
	uint8_t* none = direct_page(1);
	uint8_t* read_only = direct_page(2);
	uint8_t* unmapped = direct_page(3);
	*(uint64_t*)read_only = 77;
	direct_protect(1, PROT_NONE);
	direct_protect(2, PROT_READ);
	direct_protect(3, -1);
	stop = direct_run(cpu, DIRECT_LOAD_LOOP, (uintptr_t)none + 16, 0, 0, 1, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == (uintptr_t)none + 16);
	stop = direct_run(cpu, DIRECT_STORE, (uintptr_t)read_only, 1, 0, 0, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == (uintptr_t)read_only);
	CHECK(*(uint64_t*)read_only == 77);
	// An atomic the host refuses is done again through the callback, which reports the fault, at the atomic, with
	// the state before it.
	stop = direct_run(cpu, DIRECT_LDADD, (uintptr_t)read_only, 1, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == (uintptr_t)read_only);
	CHECK(state.pc == (uintptr_t)direct.code + DIRECT_LDADD && state.x[2] == 0);
	CHECK(*(uint64_t*)read_only == 77);
	stop = direct_run(cpu, DIRECT_CAS, (uintptr_t)unmapped, 0, 1, 0, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == (uintptr_t)unmapped);
	// A register written before a faulting load is in the state, although a later write would replace it.
	stop = direct_run(cpu, DIRECT_PRECISE, (uintptr_t)unmapped, 0, 10, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == (uintptr_t)unmapped);
	CHECK(state.pc == (uintptr_t)direct.code + DIRECT_PRECISE + 4 && state.x[2] == 11);
	// The same with registers translated code keeps in host registers across blocks (NZCV, X0, X1; SP and LR too):
	// the state at the fault is the one the instructions before it left.
	stop = direct_run(cpu, DIRECT_REGISTERS, 40, 50, (uintptr_t)unmapped, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == (uintptr_t)unmapped);
	CHECK(state.pc == (uintptr_t)direct.code + DIRECT_REGISTERS + 24 && state.x[0] == 41 && state.x[1] == 51);
	CHECK(state.sp == (uint64_t)-16 && state.x[30] == (uintptr_t)direct.code + DIRECT_REGISTERS + 20);
	CHECK(state.pstate >> 28 == 6);
	// Registers written again after a faulting load or store or a taken side exit hold their values from before it.
	const uint64_t deferred_pc = (uintptr_t)direct.code + DIRECT_DEFERRED;
	const uint64_t data_before = *data;
	deferred_check(cpu, deferred_pc, (uintptr_t)unmapped, (uintptr_t)data, (uintptr_t)read_only, direct_swap);
	*data = data_before;
	stop = direct_run(cpu, DIRECT_STORE_LOOP, (uintptr_t)unmapped + 8, 1, 0, 1, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == (uintptr_t)unmapped + 8);
	// The exclusive load faults on the page without read access; on the read-only page the load succeeds and the
	// exclusive store faults, leaving the word as it was.
	struct darling_emu_arm64* exclusive = darling_emu_arm64_create(process, &callbacks);
	CHECK(exclusive);
	stop = direct_run(exclusive, DIRECT_EXCLUSIVE, (uintptr_t)none + 8, 1, 0, 0, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == (uintptr_t)none + 8);
	darling_emu_arm64_destroy(exclusive);
	exclusive = darling_emu_arm64_create(process, &callbacks);
	CHECK(exclusive);
	stop = direct_run(exclusive, DIRECT_EXCLUSIVE, (uintptr_t)read_only, 1, 0, 0, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == (uintptr_t)read_only);
	CHECK(*(uint64_t*)read_only == 77);
	// An address with a bit set between the 47 of a user address and the top byte faults in the host as well, and so
	// does a tagged address of an unmapped page; the fault's address has the tag (a fresh CPU: the loop's load above
	// now calls back).
	struct darling_emu_arm64* fresh = darling_emu_arm64_create(process, &callbacks);
	CHECK(fresh);
	const uint64_t high_address = (uintptr_t)data | (UINT64_C(1) << 50);
	stop = direct_run(fresh, DIRECT_LOAD_LOOP, high_address, 0, 0, 1, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == high_address);
	const uint64_t tagged_unmapped = (uintptr_t)unmapped | (UINT64_C(0x5a) << 56);
	stop = direct_run(fresh, DIRECT_LOAD_LOOP, tagged_unmapped, 0, 0, 1, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == tagged_unmapped);
	darling_emu_arm64_destroy(fresh);
	// The page is usable again once mapped, through the retranslated access.
	direct_restore(1);
	*(uint64_t*)none = 4;
	stop = direct_run(cpu, DIRECT_LOAD_LOOP, (uintptr_t)none, 0, 0, 2, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[2] == 8);
	direct_restore(2);
	direct_restore(3);
	// The atomic, retranslated to use the callback, works on the page once it is writable.
	*(uint64_t*)read_only = 77;
	stop = direct_run(cpu, DIRECT_LDADD, (uintptr_t)read_only, 3, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[2] == 77 && *(uint64_t*)read_only == 80);
	// The retranslated exclusive access works on the page once it is writable.
	*(uint64_t*)read_only = 77;
	stop = direct_run(exclusive, DIRECT_EXCLUSIVE, (uintptr_t)read_only, 3, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[2] == 80 && *(uint64_t*)read_only == 80);
	darling_emu_arm64_destroy(exclusive);

	// TPIDRRO_EL0 is the word the guest maintains.
	stop = direct_run(cpu, DIRECT_TPIDRRO, 0, 0, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[1] == 0x1234 && state.tpidrro == 0x1234);
	stop = direct_run(cpu, DIRECT_STORE, (uintptr_t)tsd, 0x5678, 0, 0, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC);
	stop = direct_run(cpu, DIRECT_TPIDRRO, 0, 0, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[1] == 0x5678 && state.tpidrro == 0x5678);

	// Instruction cache invalidation by one CPU applies to all of them.
	struct darling_emu_arm64* other = darling_emu_arm64_create(process, &callbacks);
	CHECK(other);
	stop = direct_run(cpu, DIRECT_MOV, 0, 0, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[1] == 1);
	direct.code[DIRECT_MOV / 4] = 0xd2800041; // movz x1, #2
	stop = direct_run(other, DIRECT_IC, (uintptr_t)direct.code + DIRECT_MOV, 0, 0, 0, NULL);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC);
	stop = direct_run(cpu, DIRECT_MOV, 0, 0, 0, 0, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[1] == 2);
	darling_emu_arm64_destroy(other);

	// Unmaps and protection changes racing with direct loads and stores of another CPU.
	test_direct_race(process, &callbacks, DIRECT_LOAD_LOOP, -1, DARLING_EMU_ARM64_READ_FAULT);
	test_direct_race(process, &callbacks, DIRECT_LOAD_LOOP, PROT_NONE, DARLING_EMU_ARM64_READ_FAULT);
	test_direct_race(process, &callbacks, DIRECT_STORE_LOOP, PROT_READ, DARLING_EMU_ARM64_WRITE_FAULT);
	test_direct_race(process, &callbacks, DIRECT_STORE_LOOP, -1, DARLING_EMU_ARM64_WRITE_FAULT);

	// A SIGSEGV sent (not raised by a fault) while translated code runs goes to the program's handler.
	struct direct_race spin = {.cpu = darling_emu_arm64_create(process, &callbacks)};
	CHECK(spin.cpu);
	pthread_t worker;
	CHECK(pthread_create(&worker, NULL, direct_spin, &spin) == 0);
	while (!atomic_load(&spin.started))
		sched_yield();
	usleep(20 * 1000);
	CHECK(pthread_kill(worker, SIGSEGV) == 0);
	CHECK(pthread_join(worker, NULL) == 0);
	CHECK(spin.stop.reason == DARLING_EMU_ARM64_INTERRUPTED && atomic_load(&sent_faults) == 1);
	darling_emu_arm64_destroy(spin.cpu);

	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
	CHECK(munmap(direct.pages, DIRECT_PAGES * DIRECT_PAGE) == 0);
	CHECK(munmap(direct.code, DIRECT_PAGE) == 0);
	CHECK(pthread_rwlock_destroy(&direct.lock) == 0);
}

// Loads and stores with an offset or an index, which translated code has in the host instruction's address. The registers
// hold what they held before an access that faults, and the fault has the whole address.
static const uint32_t folded_code[] = {
	0xf9400804, // ldr x4, [x0, #16]
	0xf9000c24, // str x4, [x1, #24]
	0xf86a7925, // ldr x5, [x9, x10, lsl #3]
	0xa97f9d26, // ldp x6, x7, [x9, #-8]
	0x3cc08120, // ldur q0, [x9, #8]
	0xf8008d25, // str x5, [x9, #8]!
	0xd4000001, // svc #0
};

// Runs folded_code in a new process, twice, so that nothing is left of an access that faulted before, and the second time
// it has. at: the instruction that faults at `address`, or that of the svc.
static void folded_check(uint64_t x0, uint64_t x1, uint64_t x9, uint64_t x10, unsigned at,
	enum darling_emu_arm64_stop reason, uint64_t address)
{
	struct darling_emu_arm64_process* process =
		darling_emu_arm64_create_process(1, DARLING_EMU_ARM64_DIRECT_MEMORY | code_flags, 0);
	CHECK(process);
	const struct darling_emu_arm64_memory callbacks = {NULL, direct_read, direct_write, direct_exchange,
		(uintptr_t)direct_page(7)};
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	const uint64_t untagged = UINT64_C(0x00ffffffffffffff);
	for (int round = 0; round < 2; ++round) {
		struct darling_emu_arm64_state state = {.x = {x0, x1, [4] = 4, 5, 6, 7, [9] = x9, x10},
			.pc = (uintptr_t)direct.code, .pstate = UINT32_C(9) << 28};
		const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == reason && (reason == DARLING_EMU_ARM64_SVC || stop.address == address));
		CHECK(state.pc == (uintptr_t)direct.code + 4 * (at + (reason == DARLING_EMU_ARM64_SVC)));
		CHECK(state.x[0] == x0 && state.x[1] == x1 && state.x[10] == x10 && state.pstate == UINT32_C(9) << 28);
		CHECK(state.x[9] == x9 + (at > 5 ? 8 : 0));
		const uint64_t* const base = (const uint64_t*)(uintptr_t)(x9 & untagged);
		CHECK(state.x[4] == (at > 0 ? *(const uint64_t*)(uintptr_t)((x0 & untagged) + 16) : 4));
		CHECK(at < 2 || *(const uint64_t*)(uintptr_t)((x1 & untagged) + 24) == state.x[4]);
		CHECK(state.x[5] == (at > 2 ? *(const uint64_t*)((uintptr_t)base + x10 * 8) : 5));
		if (at > 3)
			CHECK(state.x[6] == base[-1] && (at > 5 || state.x[7] == base[0]));
		if (at > 4)
			CHECK(state.v[0][1] == base[2] && (at > 5 || state.v[0][0] == base[1]));
		CHECK(at < 6 || base[1] == state.x[5]);
	}
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

static void test_folded_addresses(void)
{
	CHECK(pthread_rwlock_init(&direct.lock, NULL) == 0);
	direct.code = mmap(NULL, DIRECT_PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	direct.pages = mmap(NULL, DIRECT_PAGES * DIRECT_PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(direct.code != MAP_FAILED && direct.pages != MAP_FAILED);
	memcpy(direct.code, folded_code, sizeof(folded_code));
	for (unsigned i = 0; i < DIRECT_PAGES; ++i)
		direct.prot[i] = PROT_READ | PROT_WRITE;
	for (size_t i = 0; i < 7 * DIRECT_PAGE / sizeof(uint64_t); ++i)
		((uint64_t*)direct.pages)[i] = UINT64_C(0x9e3779b97f4a7c15) * (i + 1);
	direct_protect(2, PROT_READ);
	direct_protect(3, -1);
	const uint64_t good = (uintptr_t)direct_page(0) + 256, other = good + 512, third = good + 1024;
	const uint64_t read_only = (uintptr_t)direct_page(2), unmapped = (uintptr_t)direct_page(3);
	const uint64_t tag = UINT64_C(0xa5) << 56;

	folded_check(good, other, third, 5, 6, DARLING_EMU_ARM64_SVC, 0);
	// The host refuses a tagged address: the callback does the access, and execution goes on.
	folded_check(good | tag, other, third, 5, 6, DARLING_EMU_ARM64_SVC, 0);
	folded_check(good, other | tag, third, 5, 6, DARLING_EMU_ARM64_SVC, 0);
	folded_check(good, other, third | tag, 5, 6, DARLING_EMU_ARM64_SVC, 0);
	folded_check(good, other, third, (uint64_t)-3, 6, DARLING_EMU_ARM64_SVC, 0);

	folded_check(unmapped, other, third, 5, 0, DARLING_EMU_ARM64_READ_FAULT, unmapped + 16);
	folded_check(unmapped | tag, other, third, 5, 0, DARLING_EMU_ARM64_READ_FAULT, (unmapped + 16) | tag);
	folded_check(good, read_only, third, 5, 1, DARLING_EMU_ARM64_WRITE_FAULT, read_only + 24);
	folded_check(good, other, unmapped - 64, 8, 2, DARLING_EMU_ARM64_READ_FAULT, unmapped);
	folded_check(good, other, read_only + 64, 5, 5, DARLING_EMU_ARM64_WRITE_FAULT, read_only + 72);
	// The second register of the pair, and the second half of the vector, are on the unmapped page.
	folded_check(good, other, unmapped, (uint64_t)-2, 3, DARLING_EMU_ARM64_READ_FAULT, unmapped);
	folded_check(good, other, unmapped - 16, 1, 4, DARLING_EMU_ARM64_READ_FAULT, unmapped - 8);

	CHECK(munmap(direct.pages, DIRECT_PAGES * DIRECT_PAGE) == 0);
	CHECK(munmap(direct.code, DIRECT_PAGE) == 0);
	CHECK(pthread_rwlock_destroy(&direct.lock) == 0);
}

// Cold code runs in the interpreter (DARLING_EMU_ARM64_INTERPRET_COLD) for its first runs and is translated after
// that; every run gives the same result. Interpreted loads and stores go through the memory callbacks, translated ones
// to memory directly, which shows which of the two ran. A load or a store that faults in an interpreted block stops at
// that instruction with the registers from before it, and the floating-point instructions after the loop, which the
// interpreter leaves alone, run translated.
enum { INTERP_COPY = 64, INTERP_RUNS = 64 };
static const uint32_t interp_code[] = {
	0x91000463, // add x3, x3, #1
	0xf9400002, // ldr x2, [x0] (+4)
	0x8b020021, // add x1, x1, x2
	0xf9000401, // str x1, [x0, #8] (+12)
	0xf1000484, // subs x4, x4, #1
	0x54ffff81, // b.ne +4
	0x9e620020, // scvtf d0, x1
	0x1e602800, // fadd d0, d0, d0
	0x9e780005, // fcvtzs x5, d0
	0xd4000001, // svc #0 (+36)
};

static void test_interpreter(void)
{
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(1,
		DARLING_EMU_ARM64_DIRECT_MEMORY | DARLING_EMU_ARM64_INTERPRET_COLD, 0);
	CHECK(process);
	atomic_store(&direct.data_calls, 0);
	CHECK(pthread_rwlock_init(&direct.lock, NULL) == 0);
	direct.code = mmap(NULL, DIRECT_PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	direct.pages = mmap(NULL, DIRECT_PAGES * DIRECT_PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(direct.code != MAP_FAILED && direct.pages != MAP_FAILED);
	// Three copies: one run many times, two for the faults (each still cold when it faults).
	for (unsigned i = 0; i < 3; ++i)
		memcpy((char*)direct.code + i * INTERP_COPY, interp_code, sizeof(interp_code));
	for (unsigned i = 0; i < DIRECT_PAGES; ++i)
		direct.prot[i] = PROT_READ | PROT_WRITE;
	const struct darling_emu_arm64_memory callbacks = {NULL, direct_read, direct_write, direct_exchange,
		(uintptr_t)direct_page(7)};
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);

	uint64_t* data = (uint64_t*)direct_page(0);
	data[0] = 5;
	struct darling_emu_arm64_state state;
	unsigned long calls_first = 0, calls_last = 0;
	for (unsigned run = 0; run < INTERP_RUNS; ++run) {
		state = (struct darling_emu_arm64_state){.pc = (uintptr_t)direct.code, .x = {(uintptr_t)data, 0, 0, 0, 3}};
		data[1] = 0;
		const unsigned long before = atomic_load(&direct.data_calls);
		const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
		const unsigned long calls = atomic_load(&direct.data_calls) - before;
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.pc == (uintptr_t)direct.code + 40);
		CHECK(state.x[1] == 15 && state.x[2] == 5 && state.x[3] == 1 && state.x[4] == 0 && state.x[5] == 30);
		CHECK(data[1] == 15);
		if (run == 0)
			calls_first = calls;
		if (run == INTERP_RUNS - 1)
			calls_last = calls;
	}
	// Interpreted: three loads and three stores through the callbacks. Translated: none.
	CHECK(calls_first == 6 && calls_last == 0);

	// A load that faults: x3 was incremented, nothing else changed, pc is at the load.
	uint8_t* unmapped = direct_page(3);
	direct_protect(3, -1);
	state = (struct darling_emu_arm64_state){
		.pc = (uintptr_t)direct.code + INTERP_COPY, .x = {(uintptr_t)unmapped, 40, 41, 0, 3},
	};
	struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == (uintptr_t)unmapped);
	CHECK(state.pc == (uintptr_t)direct.code + INTERP_COPY + 4);
	CHECK(state.x[1] == 40 && state.x[2] == 41 && state.x[3] == 1 && state.x[4] == 3);

	// A store that faults: the load before it is done, the word is not written, pc is at the store.
	uint64_t* read_only = (uint64_t*)direct_page(2);
	read_only[0] = 7;
	read_only[1] = 77;
	direct_protect(2, PROT_READ);
	state = (struct darling_emu_arm64_state){
		.pc = (uintptr_t)direct.code + 2 * INTERP_COPY, .x = {(uintptr_t)read_only, 10, 0, 0, 3},
	};
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == (uintptr_t)read_only + 8);
	CHECK(state.pc == (uintptr_t)direct.code + 2 * INTERP_COPY + 12);
	CHECK(state.x[1] == 17 && state.x[2] == 7 && state.x[3] == 1 && state.x[4] == 3 && read_only[1] == 77);

	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
	direct_restore(2);
	direct_restore(3);
	CHECK(munmap(direct.pages, DIRECT_PAGES * DIRECT_PAGE) == 0);
	CHECK(munmap(direct.code, DIRECT_PAGE) == 0);
	CHECK(pthread_rwlock_destroy(&direct.lock) == 0);
}

// The CPU has pointer authentication with its address keys off, the state mldr gives an arm64e program: signing and
// authenticating leave a pointer as it is, the combined loads and branches work like the plain ones, and stripping a
// pointer clears the bits above the address (but not the tag in the top byte of a data pointer).
static void test_pointer_authentication(void)
{
	static const uint32_t code[] = {
		0xdac10020, // pacia x0, x1
		0xdac11820, // autda x0, x1
		0xdac143e2, // xpaci x2
		0xdac147e3, // xpacd x3
		0xf8200485, // ldraa x5, [x4]
		0xd73f08c7, // blraa x6, x7
		0xd4000001, // svc #0 (+24)
		0xd503233f, // paciasp (+28)
		0x91000508, // add x8, x8, #1
		0xd65f0bff, // retaa
	};
	struct memory memory = {.data = UINT64_C(0x1122334455667788)};
	memcpy(memory.code, code, sizeof(code));
	const struct darling_emu_arm64_memory callbacks = {&memory, read_memory, write_memory, compare_exchange, 0};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(1, code_flags, 0);
	CHECK(process);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	struct darling_emu_arm64_state state = {
		.pc = CODE, .x = {
			UINT64_C(0x00007123456789a0), 42, UINT64_C(0xab2d7123456789a0), UINT64_C(0xab2d7123456789a0),
			DATA, 0, CODE + 28, 7, 1,
		},
	};
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.pc == CODE + 28);
	CHECK(state.x[0] == UINT64_C(0x00007123456789a0));
	CHECK(state.x[2] == UINT64_C(0x00007123456789a0));
	CHECK(state.x[3] == UINT64_C(0xab007123456789a0));
	CHECK(state.x[5] == UINT64_C(0x1122334455667788));
	CHECK(state.x[8] == 2 && state.x[30] == CODE + 24);
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

/*
 * Code shared by several CPUs: a chain of blocks (each adds one to x0 and branches to the next), a function that
 * loads an immediate, and a function that rewrites that immediate and does the cache maintenance a guest JIT does.
 */
enum {
	CHAIN_BLOCKS = 65536,
	CHAIN_END = 2 * CHAIN_BLOCKS,      // svc #0
	LOAD_FUNCTION = CHAIN_END + 4,     // movz x0, #imm; svc #0
	PATCH_FUNCTION = CHAIN_END + 8,    // str w1, [x2]; dc cvau; dsb; ic ivau; dsb; isb; svc #0
	SHARED_WORDS = CHAIN_END + 16,
};

// The processes use DARLING_EMU_ARM64_DIRECT_MEMORY (shared translations need it), so the guest addresses of the code
// are its host addresses. Instruction fetches still go through shared_read.
static _Atomic uint32_t shared_code[SHARED_WORDS];
#define SHARED_BASE ((uint64_t)(uintptr_t)shared_code)

static uint64_t shared_address(size_t word)
{
	return SHARED_BASE + 4 * word;
}

static uint32_t movz_x0(uint16_t value)
{
	return 0xd2800000 | ((uint32_t)value << 5);
}

static bool shared_word(uint64_t address, size_t size, size_t* word)
{
	if (address < SHARED_BASE || size != 4 || (address & 3) || (address - SHARED_BASE) / 4 >= SHARED_WORDS)
		return false;
	*word = (address - SHARED_BASE) / 4;
	return true;
}

static bool shared_read(void* context, uint64_t address, void* data, size_t size, bool execute)
{
	(void)context; (void)execute;
	size_t word;
	if (!shared_word(address, size, &word))
		return false;
	const uint32_t value = atomic_load(&shared_code[word]);
	memcpy(data, &value, size);
	return true;
}

static bool shared_write(void* context, uint64_t address, const void* data, size_t size)
{
	(void)context;
	size_t word;
	if (!shared_word(address, size, &word))
		return false;
	uint32_t value;
	memcpy(&value, data, size);
	atomic_store(&shared_code[word], value);
	return true;
}

static enum darling_emu_arm64_exchange shared_exchange(void* context, uint64_t address,
	void* expected, const void* replacement, size_t size)
{
	(void)context; (void)address; (void)expected; (void)replacement; (void)size;
	return DARLING_EMU_ARM64_EXCHANGE_FAULT;
}

static const struct darling_emu_arm64_memory shared_callbacks = {NULL, shared_read, shared_write, shared_exchange, 0};

static void shared_code_init(void)
{
	for (size_t i = 0; i < CHAIN_BLOCKS; ++i) {
		atomic_store(&shared_code[2 * i], 0x91000400);     // add x0, x0, #1
		atomic_store(&shared_code[2 * i + 1], 0x14000001); // b .+4
	}
	atomic_store(&shared_code[CHAIN_END], 0xd4000001);     // svc #0
	atomic_store(&shared_code[LOAD_FUNCTION], movz_x0(1));
	atomic_store(&shared_code[LOAD_FUNCTION + 1], 0xd4000001);
	static const uint32_t patch[] = {
		0xb9000041, // str w1, [x2]
		0xd50b7b22, // dc cvau, x2
		0xd5033b9f, // dsb ish
		0xd50b7522, // ic ivau, x2
		0xd5033b9f, // dsb ish
		0xd5033fdf, // isb
		0xd4000001, // svc #0
	};
	for (size_t i = 0; i < sizeof(patch) / sizeof(patch[0]); ++i)
		atomic_store(&shared_code[PATCH_FUNCTION + i], patch[i]);
}

static uint64_t run_chain(struct darling_emu_arm64* cpu, size_t first_block, uint32_t fpcr)
{
	struct darling_emu_arm64_state state = {.pc = shared_address(2 * first_block), .fpcr = fpcr};
	CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC);
	CHECK(state.pc == shared_address(CHAIN_END + 1));
	return state.x[0];
}

static uint64_t run_load(struct darling_emu_arm64* cpu)
{
	struct darling_emu_arm64_state state = {.pc = shared_address(LOAD_FUNCTION)};
	CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC);
	return state.x[0];
}

// The guest's own path: the store and the instruction cache invalidation are guest instructions.
static void run_patch(struct darling_emu_arm64* cpu, uint16_t value)
{
	struct darling_emu_arm64_state state = {
		.pc = shared_address(PATCH_FUNCTION), .x = {0, movz_x0(value), shared_address(LOAD_FUNCTION)},
	};
	CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC);
}

/*
 * Threads come and go while others run: every CPU is created on, runs on and is destroyed by its own thread,
 * like mldr's guest threads.
 */
enum { CHURN_THREADS = 6, CHURN_ROUNDS = 40 };

struct churn {
	struct darling_emu_arm64_process* process;
	unsigned index;
};

static void* churn_thread(void* context)
{
	const struct churn* churn = context;
	for (unsigned round = 0; round < CHURN_ROUNDS; ++round) {
		struct darling_emu_arm64* cpu = darling_emu_arm64_create(churn->process, &shared_callbacks);
		CHECK(cpu);
		const size_t first = (churn->index * 977 + round * 131) % CHAIN_BLOCKS;
		CHECK(run_chain(cpu, CHAIN_BLOCKS - 64 + first % 64, 0) == 64 - first % 64);
		CHECK(run_load(cpu) == 1);
		darling_emu_arm64_destroy(cpu);
	}
	return NULL;
}

static void test_cpu_churn(void)
{
	shared_code_init();
	struct darling_emu_arm64_process* process =
		darling_emu_arm64_create_process(CHURN_THREADS, DARLING_EMU_ARM64_DIRECT_MEMORY | code_flags, 0);
	CHECK(process);
	pthread_t threads[CHURN_THREADS];
	struct churn churn[CHURN_THREADS];
	for (unsigned i = 0; i < CHURN_THREADS; ++i) {
		churn[i] = (struct churn){process, i};
		CHECK(pthread_create(&threads[i], NULL, churn_thread, &churn[i]) == 0);
	}
	for (unsigned i = 0; i < CHURN_THREADS; ++i)
		CHECK(pthread_join(threads[i], NULL) == 0);
	darling_emu_arm64_destroy_process(process);
}

/*
 * One CPU keeps rewriting a function that other CPUs keep running. A run sees either value while the code changes,
 * and once the writer's last change is complete (its run returned), every later run sees the last value.
 */
enum { READERS = 4, PATCHES = 2000, LAST_VALUE = 3 };

struct code_change {
	struct darling_emu_arm64_process* process;
	_Atomic bool done;
	_Atomic unsigned long runs;
};

static void* code_change_reader(void* context)
{
	struct code_change* change = context;
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(change->process, &shared_callbacks);
	CHECK(cpu);
	while (!atomic_load(&change->done)) {
		const uint64_t value = run_load(cpu);
		CHECK(value == 1 || value == 2 || value == LAST_VALUE);
		atomic_fetch_add(&change->runs, 1);
	}
	CHECK(run_load(cpu) == LAST_VALUE);
	darling_emu_arm64_destroy(cpu);
	return NULL;
}

static void test_concurrent_code_changes(void)
{
	shared_code_init();
	struct code_change change = {
		.process = darling_emu_arm64_create_process(READERS + 1, DARLING_EMU_ARM64_DIRECT_MEMORY | code_flags, 0),
	};
	CHECK(change.process);
	struct darling_emu_arm64* writer = darling_emu_arm64_create(change.process, &shared_callbacks);
	CHECK(writer && run_load(writer) == 1);
	pthread_t readers[READERS];
	for (unsigned i = 0; i < READERS; ++i)
		CHECK(pthread_create(&readers[i], NULL, code_change_reader, &change) == 0);
	for (unsigned i = 0; i < PATCHES; ++i) {
		run_patch(writer, 1 + (i & 1));
		CHECK(run_load(writer) == 1 + (i & 1));
	}
	run_patch(writer, LAST_VALUE);
	atomic_store(&change.done, true);
	for (unsigned i = 0; i < READERS; ++i)
		CHECK(pthread_join(readers[i], NULL) == 0);
	CHECK(atomic_load(&change.runs) > 0);
	CHECK(run_load(writer) == LAST_VALUE);

	// The host changes the code (an unmap or a protection change) and invalidates it.
	atomic_store(&shared_code[LOAD_FUNCTION], movz_x0(7));
	darling_emu_arm64_invalidate(change.process, shared_address(LOAD_FUNCTION), 4);
	CHECK(run_load(writer) == 7);
	darling_emu_arm64_destroy(writer);
	darling_emu_arm64_destroy_process(change.process);
}

/*
 * More code than the smallest cache holds: every rounding mode is a separate translation of the chain, run by four
 * CPUs at once. The shared cache is reset while the others run; without that the translator gives up.
 */
enum { FULL_CACHE_CPUS = 4, FULL_CACHE_PASSES = 2 };

struct full_cache {
	struct darling_emu_arm64* cpu;
	uint32_t fpcr;
};

static void* full_cache_run(void* context)
{
	const struct full_cache* run = context;
	for (unsigned pass = 0; pass < FULL_CACHE_PASSES; ++pass)
		CHECK(run_chain(run->cpu, 0, run->fpcr) == CHAIN_BLOCKS);
	return NULL;
}

static void test_full_cache(void)
{
	shared_code_init();
	struct darling_emu_arm64_process* process =
		darling_emu_arm64_create_process(FULL_CACHE_CPUS, DARLING_EMU_ARM64_DIRECT_MEMORY | code_flags,
			8 * 1024 * 1024);
	CHECK(process);
	pthread_t threads[FULL_CACHE_CPUS];
	struct full_cache runs[FULL_CACHE_CPUS];
	for (unsigned i = 0; i < FULL_CACHE_CPUS; ++i) {
		runs[i] = (struct full_cache){darling_emu_arm64_create(process, &shared_callbacks), i << 22};
		CHECK(runs[i].cpu);
		CHECK(pthread_create(&threads[i], NULL, full_cache_run, &runs[i]) == 0);
	}
	for (unsigned i = 0; i < FULL_CACHE_CPUS; ++i)
		CHECK(pthread_join(threads[i], NULL) == 0);
	// The code still runs, and still sees invalidations, after the resets.
	CHECK(run_load(runs[0].cpu) == 1);
	atomic_store(&shared_code[LOAD_FUNCTION], movz_x0(5));
	darling_emu_arm64_invalidate(process, shared_address(LOAD_FUNCTION), 4);
	CHECK(run_load(runs[1].cpu) == 5);
	for (unsigned i = 0; i < FULL_CACHE_CPUS; ++i)
		darling_emu_arm64_destroy(runs[i].cpu);
	darling_emu_arm64_destroy_process(process);
}

/*
 * CPUs that make one supervisor call after another, which stops and starts them each time, while another thread stops all
 * of them as a fork does. None may run guest code until they are released, and all go on then.
 */
enum { STOP_CPUS = 6, STOP_ROUNDS = 3000 };

struct stopped_cpu {
	struct darling_emu_arm64* cpu;
	_Alignas(64) _Atomic uint64_t count; // the guest writes it
};

static _Atomic bool stop_done;

static void* count_calls(void* context)
{
	struct stopped_cpu* run = context;
	struct darling_emu_arm64_state state = {.pc = shared_address(PATCH_FUNCTION), .x = {[2] = (uintptr_t)&run->count}};
	while (!atomic_load(&stop_done)) {
		const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(run->cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC || stop.reason == DARLING_EMU_ARM64_INTERRUPTED);
		if (stop.reason == DARLING_EMU_ARM64_SVC)
			state.pc = shared_address(PATCH_FUNCTION);
	}
	return NULL;
}

static void test_stop_between_calls(void)
{
	shared_code_init();
	// add x1, x1, #1; str x1, [x2]; svc #0
	static const uint32_t code[] = { 0x91000421, 0xf9000041, 0xd4000001 };
	for (unsigned i = 0; i < 3; ++i)
		atomic_store(&shared_code[PATCH_FUNCTION + i], code[i]);
	struct darling_emu_arm64_process* process =
		darling_emu_arm64_create_process(STOP_CPUS, DARLING_EMU_ARM64_DIRECT_MEMORY | code_flags, 0);
	CHECK(process);
	static struct stopped_cpu runs[STOP_CPUS];
	pthread_t threads[STOP_CPUS];
	atomic_store(&stop_done, false);
	for (unsigned i = 0; i < STOP_CPUS; ++i) {
		runs[i].cpu = darling_emu_arm64_create(process, &shared_callbacks);
		atomic_store(&runs[i].count, 0);
		CHECK(runs[i].cpu);
		CHECK(pthread_create(&threads[i], NULL, count_calls, &runs[i]) == 0);
	}
	for (unsigned round = 0; round < STOP_ROUNDS; ++round) {
		uint64_t before[STOP_CPUS];
		darling_emu_arm64_fork_prepare(process);
		darling_emu_arm64_fork_lock(process);
		for (unsigned i = 0; i < STOP_CPUS; ++i)
			before[i] = atomic_load(&runs[i].count);
		for (unsigned i = 0; i < 200; ++i)
			sched_yield();
		for (unsigned i = 0; i < STOP_CPUS; ++i)
			CHECK(atomic_load(&runs[i].count) == before[i]);
		darling_emu_arm64_fork_finish(runs[0].cpu, false);
		if (round % 100 == 0) {
			// every CPU goes on
			for (unsigned i = 0; i < STOP_CPUS; ++i) {
				while (atomic_load(&runs[i].count) == before[i])
					sched_yield();
			}
		}
	}
	atomic_store(&stop_done, true);
	for (unsigned i = 0; i < STOP_CPUS; ++i) {
		CHECK(pthread_join(threads[i], NULL) == 0);
		darling_emu_arm64_destroy(runs[i].cpu);
	}
	darling_emu_arm64_destroy_process(process);
}

/*
 * A CPU can be in the middle of an instruction when it is told to stop. Whoever stops the CPUs has to wait for it: here
 * each store takes a millisecond, in a callback that is part of running the guest.
 */
enum { SLOW_ROUNDS = 100 };

struct slow_cpu {
	struct darling_emu_arm64* cpu;
	struct darling_emu_arm64_memory memory;
	_Atomic bool storing;
	_Atomic uint64_t stores;
};

static bool slow_write(void* context, uint64_t address, const void* data, size_t size)
{
	(void)address; (void)data; (void)size;
	struct slow_cpu* run = context;
	atomic_store(&run->storing, true);
	nanosleep(&(struct timespec){0, 1000000}, NULL);
	atomic_fetch_add(&run->stores, 1);
	atomic_store(&run->storing, false);
	return true;
}

static void* store_slowly(void* context)
{
	struct slow_cpu* run = context;
	struct darling_emu_arm64_state state = {.pc = shared_address(PATCH_FUNCTION), .x = {[2] = SHARED_BASE}};
	while (!atomic_load(&stop_done)) {
		const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(run->cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC || stop.reason == DARLING_EMU_ARM64_INTERRUPTED);
		if (stop.reason == DARLING_EMU_ARM64_SVC)
			state.pc = shared_address(PATCH_FUNCTION);
	}
	return NULL;
}

static void test_stop_waits_for_running(void)
{
	shared_code_init();
	atomic_store(&shared_code[PATCH_FUNCTION], 0xf9000041);     // str x1, [x2]
	atomic_store(&shared_code[PATCH_FUNCTION + 1], 0xd4000001); // svc #0
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(STOP_CPUS, code_flags, 0);
	CHECK(process);
	static struct slow_cpu runs[STOP_CPUS];
	pthread_t threads[STOP_CPUS];
	atomic_store(&stop_done, false);
	for (unsigned i = 0; i < STOP_CPUS; ++i) {
		runs[i].memory = shared_callbacks;
		runs[i].memory.context = &runs[i];
		runs[i].memory.write = slow_write;
		runs[i].cpu = darling_emu_arm64_create(process, &runs[i].memory);
		CHECK(runs[i].cpu);
		CHECK(pthread_create(&threads[i], NULL, store_slowly, &runs[i]) == 0);
	}
	for (unsigned round = 0; round < SLOW_ROUNDS; ++round) {
		const uint64_t stores = atomic_load(&runs[round % STOP_CPUS].stores);
		while (atomic_load(&runs[round % STOP_CPUS].stores) == stores)
			sched_yield();
		darling_emu_arm64_fork_prepare(process);
		darling_emu_arm64_fork_lock(process);
		for (unsigned i = 0; i < STOP_CPUS; ++i)
			CHECK(!atomic_load(&runs[i].storing));
		darling_emu_arm64_fork_finish(runs[0].cpu, false);
	}
	atomic_store(&stop_done, true);
	for (unsigned i = 0; i < STOP_CPUS; ++i) {
		CHECK(pthread_join(threads[i], NULL) == 0);
		darling_emu_arm64_destroy(runs[i].cpu);
	}
	darling_emu_arm64_destroy_process(process);
}

/*
 * The persistent translation cache: translations of code mapped from a file are saved, and a later process that maps
 * the same file at the same address uses them instead of translating the code again.
 */
enum { CACHE_BLOCKS = 96, CACHE_CODE_SIZE = 16384 };
static size_t cache_code_size = CACHE_CODE_SIZE; // of the code in cache_code

static uint32_t* cache_code;

static uint64_t* cache_cells; // a page the callbacks also read (the memory test below), and how often they did
static unsigned cache_cell_reads;

static bool cache_read(void* context, uint64_t address, void* data, size_t size, bool execute)
{
	(void)context;
	const uint64_t cells = (uintptr_t)cache_cells;
	if (!execute && cache_cells && address >= cells && address - cells <= 4096 - size) {
		memcpy(data, (const void*)(uintptr_t)address, size);
		cache_cell_reads++;
		return true;
	}
	const uint64_t code = (uintptr_t)cache_code;
	if (address < code || address - code > cache_code_size - size)
		return false;
	memcpy(data, (const void*)(uintptr_t)address, size);
	return true;
}

static bool cache_write(void* context, uint64_t address, const void* data, size_t size)
{
	(void)context;
	(void)address;
	(void)data;
	(void)size;
	return false;
}

static enum darling_emu_arm64_exchange cache_exchange(void* context, uint64_t address, void* expected,
	const void* replacement, size_t size)
{
	(void)context;
	(void)address;
	(void)expected;
	(void)replacement;
	(void)size;
	return DARLING_EMU_ARM64_EXCHANGE_FAULT;
}

// CACHE_BLOCKS blocks of "add x0, x0, #step; b next", then svc #0: x0 = the sum of the steps.
static void cache_write_code(unsigned first_step)
{
	for (unsigned i = 0; i < CACHE_BLOCKS; ++i) {
		const unsigned step = i == 0 ? first_step : 1;
		cache_code[2 * i] = 0x91000000 | (step << 10); // add x0, x0, #step
		cache_code[2 * i + 1] = 0x14000001;            // b .+4
	}
	cache_code[2 * CACHE_BLOCKS] = 0xd4000001; // svc #0
}

static uint32_t cache_extra_flags;

struct cache_process {
	struct darling_emu_arm64_process* process;
	struct darling_emu_arm64* cpu;
	long loaded;
};

static struct cache_process cache_start(const char* directory, const struct darling_emu_arm64_image* main_image,
	const struct darling_emu_arm64_image* mapped)
{
	static const struct darling_emu_arm64_memory callbacks = {NULL, cache_read, cache_write, cache_exchange, 0};
	struct cache_process p = {0};
	p.process = darling_emu_arm64_create_process(2, DARLING_EMU_ARM64_DIRECT_MEMORY | cache_extra_flags, 0);
	CHECK(p.process);
	p.loaded = darling_emu_arm64_cache_open(p.process, directory, main_image);
	CHECK(p.loaded >= 0);
	if (mapped)
		darling_emu_arm64_map_image(p.process, mapped);
	p.cpu = darling_emu_arm64_create(p.process, &callbacks);
	CHECK(p.cpu);
	return p;
}

static uint64_t cache_run(struct cache_process* p)
{
	struct darling_emu_arm64_state state = {.pc = (uintptr_t)cache_code};
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(p->cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC);
	return state.x[0];
}

// Runs the code at word CACHE_MEMORY + at of cache_code with x1 = address and x3 = 1; x2 afterwards in *value.
enum { CACHE_MEMORY = 1024 };
static struct darling_emu_arm64_exit cache_run_memory(struct cache_process* p, unsigned at, uint64_t address,
	uint64_t* value)
{
	struct darling_emu_arm64_state state = {.pc = (uintptr_t)&cache_code[CACHE_MEMORY + at]};
	state.x[1] = address;
	state.x[3] = 1;
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(p->cpu, &state);
	*value = state.x[2];
	return stop;
}

static struct darling_emu_arm64_cache_stats cache_stats(struct cache_process* p)
{
	struct darling_emu_arm64_cache_stats stats;
	darling_emu_arm64_cache_get_stats(p->process, &stats);
	return stats;
}

static void cache_stop(struct cache_process* p)
{
	darling_emu_arm64_destroy(p->cpu);
	darling_emu_arm64_destroy_process(p->process);
}

// The cache files in directory (names not starting with a dot), and whether a temporary file is left.
static unsigned cache_files(const char* directory, char* name, size_t name_size, bool* temporary)
{
	DIR* dir = opendir(directory);
	CHECK(dir);
	unsigned count = 0;
	*temporary = false;
	for (struct dirent* d; (d = readdir(dir));) {
		if (strcmp(d->d_name, ".") == 0 || strcmp(d->d_name, "..") == 0)
			continue;
		if (d->d_name[0] == '.') {
			*temporary = true;
			continue;
		}
		if (name)
			snprintf(name, name_size, "%s/%s", directory, d->d_name);
		count++;
	}
	closedir(dir);
	return count;
}

static void copy_file(const char* from, const char* to, long truncate_to, long flip_at)
{
	FILE* in = fopen(from, "rb");
	CHECK(in);
	CHECK(fseek(in, 0, SEEK_END) == 0);
	long size = ftell(in);
	CHECK(size > 0 && fseek(in, 0, SEEK_SET) == 0);
	uint8_t* data = malloc((size_t)size);
	CHECK(data && fread(data, 1, (size_t)size, in) == (size_t)size);
	fclose(in);
	// flip_at: a byte to change, -2 for the middle one, -1 for none
	if (flip_at != -1)
		data[flip_at >= 0 && flip_at < size ? flip_at : size / 2] ^= 0x40;
	const int fd = open(to, O_WRONLY | O_CREAT | O_TRUNC, 0600);
	CHECK(fd >= 0);
	const size_t length = truncate_to >= 0 ? (size_t)truncate_to : (size_t)size;
	CHECK(write(fd, data, length) == (ssize_t)length);
	close(fd);
	free(data);
}

// Part of a mapped image is mapped over (as mach_vm_remap does with a range of a library's code) or invalidated:
// the rest of the image keeps its translations, they are saved, and they are used again when the whole file is
// mapped in a later process.
static void test_persistent_cache_partial_remap(void)
{
	const char* tmp = getenv("TMPDIR");
	char directory[PATH_MAX];
	snprintf(directory, sizeof(directory), "%s/mldr-dynarmic-cache-XXXXXX", tmp && *tmp ? tmp : "/tmp");
	CHECK(mkdtemp(directory));
	cache_code = mmap(NULL, CACHE_CODE_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(cache_code != MAP_FAILED);
	cache_write_code(1);
	const struct darling_emu_arm64_image image = {
		.address = (uintptr_t)cache_code, .size = CACHE_CODE_SIZE,
		.uuid = {2, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16},
		.cputype = 0x0100000c, .file_offset = 0, .inode = 43, .file_size = CACHE_CODE_SIZE, .mtime_sec = 1000,
	};
	// The blocks are in the first page; the second half of the image is replaced by other memory.
	const uint64_t tail = CACHE_CODE_SIZE / 2;
	struct cache_process p = cache_start(directory, &image, &image);
	CHECK(cache_run(&p) == CACHE_BLOCKS);
	darling_emu_arm64_invalidate(p.process, image.address + tail, CACHE_CODE_SIZE - tail);
	darling_emu_arm64_cache_save(p.process);
	CHECK(cache_stats(&p).saved > 0);
	cache_stop(&p);

	// Another file mapped over the tail keeps the head too.
	struct darling_emu_arm64_image over = image;
	over.address += tail;
	over.size = CACHE_CODE_SIZE - tail;
	over.inode = 44;
	over.uuid[0] = 3;
	p = cache_start(directory, &image, &image);
	CHECK(cache_stats(&p).activated >= CACHE_BLOCKS);
	darling_emu_arm64_map_image(p.process, &over);
	CHECK(cache_run(&p) == CACHE_BLOCKS);
	CHECK(cache_stats(&p).translated == 0);
	cache_stop(&p);

	// The whole file mapped again: the saved part's translations run.
	p = cache_start(directory, &image, &image);
	CHECK(p.loaded >= CACHE_BLOCKS);
	CHECK(cache_stats(&p).activated >= CACHE_BLOCKS);
	CHECK(cache_run(&p) == CACHE_BLOCKS);
	CHECK(cache_stats(&p).translated == 0);
	cache_stop(&p);

	char file[PATH_MAX];
	bool temporary;
	while (cache_files(directory, file, sizeof(file), &temporary) > 0)
		CHECK(unlink(file) == 0);
	CHECK(rmdir(directory) == 0);
	CHECK(munmap(cache_code, CACHE_CODE_SIZE) == 0);
}

struct aot_process {
	struct darling_emu_arm64_process* process;
	struct darling_emu_arm64* cpu;
};

static struct aot_process aot_start(const char* directory, const struct darling_emu_arm64_image* mapped)
{
	static const struct darling_emu_arm64_memory callbacks = {NULL, cache_read, cache_write, cache_exchange, 0};
	struct aot_process p = {0};
	p.process = darling_emu_arm64_create_process(2, DARLING_EMU_ARM64_DIRECT_MEMORY | cache_extra_flags, 0);
	CHECK(p.process);
	CHECK(darling_emu_arm64_aot_open(p.process, directory) == 0);
	if (mapped)
		darling_emu_arm64_map_image(p.process, mapped);
	p.cpu = darling_emu_arm64_create(p.process, &callbacks);
	CHECK(p.cpu);
	return p;
}

static uint64_t aot_run(struct aot_process* p)
{
	struct darling_emu_arm64_state state = {.pc = (uintptr_t)cache_code};
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(p->cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC);
	return state.x[0];
}

static struct darling_emu_arm64_aot_stats aot_stats(struct aot_process* p)
{
	struct darling_emu_arm64_aot_stats stats;
	darling_emu_arm64_aot_get_stats(p->process, &stats);
	return stats;
}

static void aot_stop(struct aot_process* p)
{
	darling_emu_arm64_destroy(p->cpu);
	darling_emu_arm64_destroy_process(p->process);
}

// Translates image (the code in cache_code) ahead of time into the region at region_offset; returns the blocks.
static long aot_build(const char* directory, const struct darling_emu_arm64_image* image, uint64_t region_offset,
	uint64_t pool_offset)
{
	static const struct darling_emu_arm64_memory callbacks = {NULL, cache_read, cache_write, cache_exchange, 0};
	struct darling_emu_arm64_process* process =
		darling_emu_arm64_create_process(1, DARLING_EMU_ARM64_DIRECT_MEMORY | cache_extra_flags, 0);
	CHECK(process);
	uint64_t area, pool_begin, pool_end;
	darling_emu_arm64_aot_layout(process, &area, &pool_begin, &pool_end);
	CHECK(area >= ((uint64_t)64 << 20) && pool_begin < pool_end);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	const uint64_t seed = image->address;
	struct darling_emu_arm64_aot_region region = {
		.region_offset = region_offset, .region_size = (uint64_t)16 << 20,
		.pool_offset = pool_begin + pool_offset, .pool_size = 4096,
	};
	const long blocks = darling_emu_arm64_aot_translate(cpu, image, image->address, image->address + image->size,
		&seed, 1, &region, directory);
	if (blocks > 0)
		CHECK(region.region_used > 0 && region.file_size > region.region_used && region.blocks == (uint64_t)blocks);
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
	return blocks;
}

// The store's file for image (directory/<build>/<UUID>-<CPU type>.aot).
static void aot_file(const char* directory, const struct darling_emu_arm64_image* image, char* path, size_t size)
{
	char build[32];
	CHECK(darling_emu_arm64_aot_build_name(build, sizeof(build)) > 0);
	int n = snprintf(path, size, "%s/%s/", directory, build);
	for (int i = 0; i < 16; i++)
		n += snprintf(path + n, size - n, "%02x", image->uuid[i]);
	snprintf(path + n, size - n, "-%x.aot", image->cputype);
}

// Ahead-of-time translations: made without running the code, used by any later process that maps the same file at the
// same address, without translating; never for another mapping, a changed file or a damaged one, and withdrawn when
// the code changes while the process runs.
static void test_aot_translations(void)
{
	const char* tmp = getenv("TMPDIR");
	char directory[PATH_MAX];
	snprintf(directory, sizeof(directory), "%s/mldr-dynarmic-aot-XXXXXX", tmp && *tmp ? tmp : "/tmp");
	CHECK(mkdtemp(directory));
	cache_code = mmap(NULL, CACHE_CODE_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(cache_code != MAP_FAILED);
	cache_write_code(1);
	const struct darling_emu_arm64_image image = {
		.address = (uintptr_t)cache_code, .size = CACHE_CODE_SIZE,
		.uuid = {7, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16},
		.cputype = 0x0100000c, .file_offset = 0, .inode = 52, .file_size = CACHE_CODE_SIZE, .mtime_sec = 1000,
	};

	// A process whose CPUs have their own translation caches has no place for them.
	struct darling_emu_arm64_process* private_process =
		darling_emu_arm64_create_process(1, DARLING_EMU_ARM64_DIRECT_MEMORY | DARLING_EMU_ARM64_PRIVATE_CODE, 0);
	CHECK(private_process);
	CHECK(darling_emu_arm64_aot_open(private_process, directory) == -1);
	darling_emu_arm64_destroy_process(private_process);

	// Every block reachable from the entry point, through the branches between them, is translated.
	CHECK(aot_build(directory, &image, 0, 0) > CACHE_BLOCKS);
	char file[PATH_MAX];
	aot_file(directory, &image, file, sizeof(file));
	struct stat st;
	CHECK(stat(file, &st) == 0 && S_ISREG(st.st_mode));

	// A process mapping the image runs it without translating.
	struct aot_process p = aot_start(directory, &image);
	CHECK(aot_stats(&p).regions == 1 && aot_stats(&p).activated > CACHE_BLOCKS);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	CHECK(aot_stats(&p).translated == 0);
	// The code changes: its translations are withdrawn, the new code runs.
	cache_write_code(5);
	darling_emu_arm64_invalidate(p.process, image.address, CACHE_CODE_SIZE);
	CHECK(aot_run(&p) == CACHE_BLOCKS + 4);
	CHECK(aot_stats(&p).translated > 0);
	aot_stop(&p);
	cache_write_code(1);

	// A cache file of a program that ran without the store holds the same translations. With the store, code that
	// changes runs neither copy, whether or not it ran before.
	char cache_directory[PATH_MAX];
	snprintf(cache_directory, sizeof(cache_directory), "%s/mldr-dynarmic-cache-XXXXXX", tmp && *tmp ? tmp : "/tmp");
	CHECK(mkdtemp(cache_directory));
	struct cache_process c = cache_start(cache_directory, &image, &image);
	CHECK(cache_run(&c) == CACHE_BLOCKS);
	darling_emu_arm64_cache_save(c.process);
	CHECK(cache_stats(&c).saved > 0);
	cache_stop(&c);
	for (int run_first = 0; run_first < 2; ++run_first) {
		c = cache_start(cache_directory, &image, NULL);
		CHECK(c.loaded >= CACHE_BLOCKS);
		CHECK(darling_emu_arm64_aot_open(c.process, directory) == 0);
		darling_emu_arm64_map_image(c.process, &image);
		if (run_first) {
			CHECK(cache_run(&c) == CACHE_BLOCKS);
			CHECK(cache_stats(&c).translated == 0);
		}
		cache_write_code(5);
		darling_emu_arm64_invalidate(c.process, image.address, CACHE_CODE_SIZE);
		CHECK(cache_run(&c) == CACHE_BLOCKS + 4);
		CHECK(cache_stats(&c).translated >= CACHE_BLOCKS);
		cache_stop(&c);
		cache_write_code(1);
	}
	bool cache_temporary;
	while (cache_files(cache_directory, file, sizeof(file), &cache_temporary) > 0)
		CHECK(unlink(file) == 0);
	CHECK(rmdir(cache_directory) == 0);
	aot_file(directory, &image, file, sizeof(file));

	// Another file at the same address, or the same one elsewhere in the file, is translated as usual.
	struct darling_emu_arm64_image other = image;
	other.mtime_sec = 1001;
	p = aot_start(directory, &other);
	CHECK(aot_stats(&p).regions == 0);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	CHECK(aot_stats(&p).translated >= CACHE_BLOCKS);
	aot_stop(&p);
	other = image;
	other.file_offset = 4096;
	p = aot_start(directory, &other);
	CHECK(aot_stats(&p).regions == 0);
	aot_stop(&p);
	// A copy of the file (another inode, as where an installation comes from a package) is the same file.
	other = image;
	other.inode = 53;
	p = aot_start(directory, &other);
	CHECK(aot_stats(&p).regions == 1);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	CHECK(aot_stats(&p).translated == 0);
	aot_stop(&p);

	// Not before the library is mapped: a process that does not map it never uses its translations.
	p = aot_start(directory, NULL);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	CHECK(aot_stats(&p).regions == 0 && aot_stats(&p).translated >= CACHE_BLOCKS);
	aot_stop(&p);

	// The file is removed while a process has it (darling-aot does that with another build's): the process goes on with
	// it, also in code it runs for the first time. A process that starts later translates.
	char saved[PATH_MAX + 8];
	snprintf(saved, sizeof(saved), "%s.good", file);
	copy_file(file, saved, -1, -1);
	p = aot_start(directory, &image);
	CHECK(aot_stats(&p).regions == 1);
	CHECK(unlink(file) == 0);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	CHECK(aot_stats(&p).translated == 0);
	aot_stop(&p);
	p = aot_start(directory, &image);
	CHECK(aot_stats(&p).regions == 0);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	aot_stop(&p);
	CHECK(rename(saved, file) == 0);

	// A damaged or truncated file, or one others can write, is not loaded.
	CHECK(rename(file, saved) == 0);
	for (int variant = 0; variant < 3; variant++) {
		copy_file(saved, file, variant == 1 ? (long)(st.st_size / 2) : -1, variant == 0 ? 4096 + 8 : -1);
		CHECK(chmod(file, variant == 2 ? 0666 : 0644) == 0);
		p = aot_start(directory, &image);
		CHECK(aot_stats(&p).regions == 0);
		CHECK(aot_run(&p) == CACHE_BLOCKS);
		aot_stop(&p);
		CHECK(unlink(file) == 0);
	}
	CHECK(rename(saved, file) == 0);

	// Two libraries' translations in one process side by side; one made for a place another one holds is not loaded.
	uint32_t* const first_code = cache_code;
	uint32_t* const second_code = mmap(NULL, CACHE_CODE_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(second_code != MAP_FAILED);
	cache_code = second_code;
	cache_write_code(3);
	struct darling_emu_arm64_image second = image;
	second.address = (uintptr_t)second_code;
	second.uuid[0] = 8;
	second.inode = 54;
	CHECK(aot_build(directory, &second, (uint64_t)32 << 20, 1024) > CACHE_BLOCKS);
	struct darling_emu_arm64_image third = image;
	third.address = (uintptr_t)second_code;
	third.uuid[0] = 9;
	third.inode = 55;
	cache_code = first_code;
	p = aot_start(directory, &image);
	darling_emu_arm64_map_image(p.process, &second);
	CHECK(aot_stats(&p).regions == 2);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	cache_code = second_code;
	CHECK(aot_run(&p) == CACHE_BLOCKS + 2);
	CHECK(aot_stats(&p).translated == 0);
	aot_stop(&p);
	CHECK(aot_build(directory, &third, 0, 2048) > CACHE_BLOCKS);
	cache_code = first_code;
	p = aot_start(directory, &image);
	darling_emu_arm64_map_image(p.process, &third);
	CHECK(aot_stats(&p).regions == 1);
	cache_code = second_code;
	CHECK(aot_run(&p) == CACHE_BLOCKS + 2);
	aot_stop(&p);
	cache_code = first_code;

	char build[32];
	CHECK(darling_emu_arm64_aot_build_name(build, sizeof(build)) > 0);
	char sub[PATH_MAX + 40];
	snprintf(sub, sizeof(sub), "%s/%s", directory, build);
	bool temporary;
	while (cache_files(sub, file, sizeof(file), &temporary) > 0)
		CHECK(unlink(file) == 0);
	CHECK(!temporary);
	CHECK(rmdir(sub) == 0 && rmdir(directory) == 0);
	CHECK(munmap(second_code, CACHE_CODE_SIZE) == 0);
	CHECK(munmap(cache_code, CACHE_CODE_SIZE) == 0);
}

// Memory accesses that need the slow path work in ahead-of-time translations too: a load ignores the top byte of an
// address, which the host's does not.
static void test_aot_tagged_addresses(void)
{
	const char* tmp = getenv("TMPDIR");
	char directory[PATH_MAX];
	snprintf(directory, sizeof(directory), "%s/mldr-dynarmic-aot-XXXXXX", tmp && *tmp ? tmp : "/tmp");
	CHECK(mkdtemp(directory));
	cache_code = mmap(NULL, CACHE_CODE_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(cache_code != MAP_FAILED);
	cache_code[0] = 0xf9400002; // ldr x2, [x0]
	cache_code[1] = 0xf9400403; // ldr x3, [x0, #8]
	cache_code[2] = 0xd4000001; // svc #0
	const struct darling_emu_arm64_image image = {
		.address = (uintptr_t)cache_code, .size = CACHE_CODE_SIZE,
		.uuid = {0xcd, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16},
		.cputype = 0x0100000c, .file_offset = 0, .inode = 72, .file_size = CACHE_CODE_SIZE, .mtime_sec = 1000,
	};
	CHECK(aot_build(directory, &image, 0, 0) > 0);
	struct aot_process p = aot_start(directory, &image);
	CHECK(aot_stats(&p).regions == 1);
	uint64_t* const data = (uint64_t*)cache_code + 256;
	// Often enough for a site that keeps faulting to be translated again.
	for (uint64_t i = 1; i <= 32; i++) {
		data[0] = i;
		data[1] = ~i;
		struct darling_emu_arm64_state state = {.pc = image.address};
		state.x[0] = (uintptr_t)data | (uint64_t)0xc0 << 56;
		CHECK(darling_emu_arm64_run(p.cpu, &state).reason == DARLING_EMU_ARM64_SVC);
		CHECK(state.x[2] == i && state.x[3] == ~i);
		if (i == 1)
			CHECK(aot_stats(&p).translated == 0);
	}
	aot_stop(&p);

	char file[PATH_MAX], build[32], sub[PATH_MAX + 40];
	aot_file(directory, &image, file, sizeof(file));
	CHECK(unlink(file) == 0);
	CHECK(darling_emu_arm64_aot_build_name(build, sizeof(build)) > 0);
	snprintf(sub, sizeof(sub), "%s/%s", directory, build);
	CHECK(rmdir(sub) == 0 && rmdir(directory) == 0);
	CHECK(munmap(cache_code, CACHE_CODE_SIZE) == 0);
}

// A process that maps a shared cache, with the records and translations in directory.
static struct aot_process shared_cache_start(const char* directory, const struct darling_emu_arm64_image* cache,
	const struct darling_emu_arm64_image* program)
{
	static const struct darling_emu_arm64_memory callbacks = {NULL, cache_read, cache_write, cache_exchange, 0};
	struct aot_process p = {0};
	p.process = darling_emu_arm64_create_process(2, DARLING_EMU_ARM64_DIRECT_MEMORY | cache_extra_flags, 0);
	CHECK(p.process);
	CHECK(darling_emu_arm64_shared_cache_open(p.process, directory) == -1);
	CHECK(darling_emu_arm64_aot_open(p.process, directory) == 0);
	CHECK(darling_emu_arm64_shared_cache_open(p.process, directory) == 0);
	CHECK(darling_emu_arm64_cache_open(p.process, directory, program) >= 0);
	darling_emu_arm64_map_shared_cache(p.process, cache);
	p.cpu = darling_emu_arm64_create(p.process, &callbacks);
	CHECK(p.cpu);
	return p;
}

// Shared caches: what a process translates of one is recorded, the recorded blocks are translated once, and every
// process that maps the cache uses these translations.
static void test_shared_cache_translations(void)
{
	const char* tmp = getenv("TMPDIR");
	char directory[PATH_MAX];
	snprintf(directory, sizeof(directory), "%s/mldr-dynarmic-shared-XXXXXX", tmp && *tmp ? tmp : "/tmp");
	CHECK(mkdtemp(directory));
	cache_code = mmap(NULL, CACHE_CODE_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(cache_code != MAP_FAILED);
	cache_write_code(1);
	const struct darling_emu_arm64_image cache = {
		.address = (uintptr_t)cache_code, .size = CACHE_CODE_SIZE,
		.uuid = {0xab, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16},
		.cputype = 0x0100000c, .inode = 62, .file_size = 2 * CACHE_CODE_SIZE, .mtime_sec = 1000,
	};
	const struct darling_emu_arm64_image program = {
		.address = 0x100000000, .size = 0x4000, .uuid = {1}, .cputype = 0x0100000c, .inode = 63, .file_size = 0x4000,
	};
	char record[PATH_MAX + 80], name[64];
	CHECK(darling_emu_arm64_shared_cache_record_name(&cache, name, 20) == -1);
	CHECK(darling_emu_arm64_shared_cache_record_name(&cache, name, sizeof(name)) > 0);
	CHECK(strcmp(name, "ab02030405060708090a0b0c0d0e0f10-100000c.used") == 0);
	snprintf(record, sizeof(record), "%s/%s", directory, name);

	// Nothing recorded yet: the process translates what it runs and records it, each block once.
	uint64_t blocks[4 * CACHE_BLOCKS];
	size_t count = 0;
	for (int round = 0; round < 2; round++) {
		struct aot_process p = shared_cache_start(directory, &cache, &program);
		CHECK(aot_stats(&p).regions == 0);
		CHECK(aot_run(&p) == CACHE_BLOCKS);
		CHECK(aot_run(&p) == CACHE_BLOCKS);
		darling_emu_arm64_cache_save(p.process);
		aot_stop(&p);
		FILE* f = fopen(record, "rb");
		CHECK(f);
		const size_t n = fread(blocks, sizeof(blocks[0]), 4 * CACHE_BLOCKS, f);
		fclose(f);
		CHECK(n >= CACHE_BLOCKS && (round == 0 || n == count));
		count = n;
		for (size_t i = 0; i < n; i++)
			CHECK(blocks[i] >= cache.address && blocks[i] < cache.address + cache.size);
	}
	struct stat st;
	CHECK(stat(record, &st) == 0 && (st.st_mode & 077) == 0);

	// They are also recorded while the process runs, a few seconds after it mapped a cache without translations.
	CHECK(unlink(record) == 0);
	struct aot_process running = shared_cache_start(directory, &cache, &program);
	CHECK(aot_run(&running) == CACHE_BLOCKS);
	CHECK(aot_run(&running) == CACHE_BLOCKS);
	CHECK(stat(record, &st) == -1);
	usleep(3200 * 1000);
	CHECK(aot_run(&running) == CACHE_BLOCKS);
	CHECK(stat(record, &st) == 0 && st.st_size == (off_t)(count * sizeof(blocks[0])));
	aot_stop(&running);

	// The recorded blocks are translated, and nothing else.
	static const struct darling_emu_arm64_memory callbacks = {NULL, cache_read, cache_write, cache_exchange, 0};
	struct darling_emu_arm64_process* process =
		darling_emu_arm64_create_process(1, DARLING_EMU_ARM64_DIRECT_MEMORY | cache_extra_flags, 0);
	CHECK(process);
	uint64_t area, pool_begin, pool_end;
	darling_emu_arm64_aot_layout(process, &area, &pool_begin, &pool_end);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	struct darling_emu_arm64_aot_region region = {
		.region_offset = area - ((uint64_t)16 << 20), .region_size = (uint64_t)16 << 20,
		.pool_offset = pool_end - 4096, .pool_size = 4096, .seeds_only = 1,
	};
	CHECK(darling_emu_arm64_aot_translate(cpu, &cache, cache.address, cache.address + cache.size, blocks, 1, &region,
		directory) == 1);
	CHECK(darling_emu_arm64_aot_translate(cpu, &cache, cache.address, cache.address + cache.size, blocks, count, &region,
		directory) == (long)count);
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);

	// Every process that maps this cache runs them without translating; one that maps another cache there does not.
	struct aot_process p = shared_cache_start(directory, &cache, &program);
	CHECK(aot_stats(&p).regions == 1 && aot_stats(&p).activated == count);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	CHECK(aot_stats(&p).translated == 0);
	aot_stop(&p);
	struct darling_emu_arm64_image other = cache;
	other.uuid[1]++;
	p = shared_cache_start(directory, &other, &program);
	CHECK(aot_stats(&p).regions == 0);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	CHECK(aot_stats(&p).translated >= CACHE_BLOCKS);
	aot_stop(&p);

	// Where the cache file is, for darling-aot --update: a link next to the record, renewed when the file moves.
	char link[PATH_MAX + 80], known[PATH_MAX];
	snprintf(link, sizeof(link), "%s/%.*sfile", directory, (int)(strchr(name, '.') + 1 - name), name);
	CHECK(symlink("/an/older/place", link) == 0);
	p = shared_cache_start(directory, &cache, &program);
	const int fd = open("/dev/zero", O_RDONLY);
	CHECK(fd >= 0);
	for (int i = 0; i < 2; i++) {
		darling_emu_arm64_shared_cache_remember_file(p.process, &cache, fd);
		const ssize_t length = readlink(link, known, sizeof(known));
		CHECK(length == 9 && memcmp(known, "/dev/zero", 9) == 0);
		CHECK(i || unlink(link) == 0);
	}
	darling_emu_arm64_shared_cache_remember_file(p.process, &cache, -1);
	CHECK(readlink(link, known, sizeof(known)) == 9);
	close(fd);
	aot_stop(&p);
	CHECK(unlink(link) == 0);

	char file[PATH_MAX], build[32], sub[PATH_MAX + 40];
	aot_file(directory, &cache, file, sizeof(file));
	CHECK(unlink(file) == 0);
	// A long record of other blocks, whose addresses end as ours do, and half of ours: only the other half is added.
	enum { OTHERS = 20000 };
	FILE* long_record = fopen(record, "wb");
	CHECK(long_record);
	for (size_t i = 0; i < OTHERS; i++) {
		const uint64_t block = blocks[i % count] + ((uint64_t)(1 + i / count) << 20);
		CHECK(fwrite(&block, sizeof(block), 1, long_record) == 1);
	}
	CHECK(fwrite(blocks, sizeof(blocks[0]), count / 2, long_record) == count / 2);
	CHECK(fclose(long_record) == 0);
	p = shared_cache_start(directory, &cache, &program);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	CHECK(aot_run(&p) == CACHE_BLOCKS);
	darling_emu_arm64_cache_save(p.process);
	aot_stop(&p);
	uint64_t added[4 * CACHE_BLOCKS];
	long_record = fopen(record, "rb");
	CHECK(long_record && fseek(long_record, (OTHERS + count / 2) * sizeof(uint64_t), SEEK_SET) == 0);
	CHECK(fread(added, sizeof(added[0]), 4 * CACHE_BLOCKS, long_record) == count - count / 2);
	fclose(long_record);
	for (size_t i = 0; i < count - count / 2; i++) {
		size_t at = count / 2;
		while (at < count && blocks[at] != added[i])
			at++;
		CHECK(at < count);
	}

	CHECK(unlink(record) == 0);
	CHECK(darling_emu_arm64_aot_build_name(build, sizeof(build)) > 0);
	snprintf(sub, sizeof(sub), "%s/%s", directory, build);
	CHECK(rmdir(sub) == 0);
	bool temporary;
	while (cache_files(directory, file, sizeof(file), &temporary) > 0)
		CHECK(unlink(file) == 0);
	CHECK(rmdir(directory) == 0);
	CHECK(munmap(cache_code, CACHE_CODE_SIZE) == 0);
}

enum { ADOPTED_BLOCKS = 6000, ADOPTED_CODE_SIZE = 0x14000, PROGRAM_BLOCKS = 200, PROGRAM_SIZE = 0x4000 };

// Translates the first count of the blocks in code: an addition to x0 and a load, each in a block of its own.
static void adoption_build(const char* directory, const struct darling_emu_arm64_image* cache, size_t count)
{
	static const struct darling_emu_arm64_memory callbacks = {NULL, cache_read, cache_write, cache_exchange, 0};
	static uint64_t blocks[ADOPTED_BLOCKS];
	for (size_t i = 0; i < count; i++)
		blocks[i] = cache->address + 12 * i;
	struct darling_emu_arm64_process* process =
		darling_emu_arm64_create_process(1, DARLING_EMU_ARM64_DIRECT_MEMORY | cache_extra_flags, 0);
	CHECK(process);
	uint64_t area, pool_begin, pool_end;
	darling_emu_arm64_aot_layout(process, &area, &pool_begin, &pool_end);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	struct darling_emu_arm64_aot_region region = {
		.region_offset = area - ((uint64_t)16 << 20), .region_size = (uint64_t)16 << 20,
		.pool_offset = pool_end - 4096, .pool_size = 4096, .seeds_only = 1,
	};
	CHECK(darling_emu_arm64_aot_translate(cpu, cache, cache->address, cache->address + cache->size, blocks, count,
		&region, directory) == (long)count);
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

static void adoption_write_block(uint32_t* code)
{
	code[0] = 0x91000400; // add x0, x0, #1
	code[1] = 0xf9400083; // ldr x3, [x4]
	code[2] = 0x14000001; // b to the next instruction
}

static uint64_t adoption_run(struct aot_process* p, bool program)
{
	struct darling_emu_arm64_state state = {.pc = (uintptr_t)cache_code + (program ? ADOPTED_CODE_SIZE : 0)};
	state.x[4] = (uintptr_t)cache_code;
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(p->cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC);
	return state.x[0];
}

static void* adoption_loop(void* cpu)
{
	// The loop after the program's blocks: it ends when x1 is set through memory.
	static struct darling_emu_arm64_state state;
	state.pc = (uintptr_t)cache_code + ADOPTED_CODE_SIZE + 0x2000;
	state.x[2] = (uintptr_t)cache_code + ADOPTED_CODE_SIZE + 0x3000;
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[1] == 1 && state.x[0] > 0);
	return NULL;
}

// A process that runs when the translations of its shared cache are made takes them in place of its own, also while
// another of its threads runs. It keeps its own when the file has too few of its blocks, and when code of the cache
// was changed.
static void test_shared_cache_adoption(void)
{
	static const struct darling_emu_arm64_memory callbacks = {NULL, cache_read, cache_write, cache_exchange, 0};
	const char* tmp = getenv("TMPDIR");
	char directories[2][PATH_MAX], record[PATH_MAX + 80], name[64], file[PATH_MAX], build[32], sub[PATH_MAX + 40];
	cache_code_size = ADOPTED_CODE_SIZE + PROGRAM_SIZE;
	cache_code = mmap(NULL, cache_code_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(cache_code != MAP_FAILED);
	uint32_t* const code = (uint32_t*)cache_code;
	uint32_t* const program_code = code + ADOPTED_CODE_SIZE / 4;
	for (size_t i = 0; i < ADOPTED_BLOCKS + PROGRAM_BLOCKS; i++)
		adoption_write_block(i < ADOPTED_BLOCKS ? &code[3 * i] : &program_code[3 * (i - ADOPTED_BLOCKS)]);
	code[3 * ADOPTED_BLOCKS] = program_code[3 * PROGRAM_BLOCKS] = 0xd4000001; // svc #0
	uint32_t* const loop = program_code + 0x2000 / 4;
	loop[0] = 0x91000400; // add x0, x0, #1
	loop[1] = 0xf9400041; // ldr x1, [x2]
	loop[2] = 0xb4ffffc1; // cbz x1, loop
	loop[3] = 0xd4000001; // svc #0
	_Atomic uint64_t* const done = (_Atomic uint64_t*)((uint8_t*)program_code + 0x3000);
	const struct darling_emu_arm64_image cache = {
		.address = (uintptr_t)cache_code, .size = ADOPTED_CODE_SIZE, .uuid = {0xac, 2}, .cputype = 0x0100000c,
		.inode = 72, .file_size = 2 * ADOPTED_CODE_SIZE, .mtime_sec = 1000,
	};
	const struct darling_emu_arm64_image program = {
		.address = cache.address + cache.size, .size = PROGRAM_SIZE, .uuid = {2}, .cputype = 0x0100000c, .inode = 73,
		.file_size = PROGRAM_SIZE,
	};
	for (int i = 0; i < 2; i++) {
		snprintf(directories[i], sizeof(directories[i]), "%s/mldr-dynarmic-adopt-XXXXXX", tmp && *tmp ? tmp : "/tmp");
		CHECK(mkdtemp(directories[i]));
	}

	// A process before them, and translations of a few blocks: the first two start with a file of each kind.
	struct aot_process earlier = shared_cache_start(directories[0], &cache, &program);
	darling_emu_arm64_map_image(earlier.process, &program);
	CHECK(adoption_run(&earlier, true) == PROGRAM_BLOCKS);
	darling_emu_arm64_cache_save(earlier.process);
	aot_stop(&earlier);
	adoption_build(directories[0], &cache, ADOPTED_BLOCKS / 10);

	// The first takes the new translations, the second has changed code, the third finds a part of its blocks only.
	struct aot_process p[3];
	for (int i = 0; i < 3; i++) {
		p[i] = shared_cache_start(directories[i == 2], &cache, &program);
		darling_emu_arm64_map_image(p[i].process, &program);
		CHECK(adoption_run(&p[i], true) == PROGRAM_BLOCKS);
		CHECK(adoption_run(&p[i], false) == ADOPTED_BLOCKS);
		CHECK(aot_stats(&p[i]).regions == (i < 2) && aot_stats(&p[i]).translated > ADOPTED_BLOCKS * 9 / 10);
	}
	struct darling_emu_arm64* const second = darling_emu_arm64_create(p[0].process, &callbacks);
	CHECK(second);
	pthread_t thread;
	CHECK(pthread_create(&thread, NULL, adoption_loop, second) == 0);
	darling_emu_arm64_invalidate(p[1].process, cache.address, 4);
	adoption_build(directories[0], &cache, ADOPTED_BLOCKS);
	adoption_build(directories[1], &cache, ADOPTED_BLOCKS * 3 / 4);
	usleep(10200 * 1000);
	for (int i = 0; i < 3; i++)
		CHECK(adoption_run(&p[i], false) == ADOPTED_BLOCKS); // looks after the run
	CHECK(aot_stats(&p[0]).regions == 2 && aot_stats(&p[1]).regions == 1 && aot_stats(&p[2]).regions == 0);
	for (int i = 0; i < 3; i++)
		CHECK(adoption_run(&p[i], false) == ADOPTED_BLOCKS && adoption_run(&p[i], true) == PROGRAM_BLOCKS);
	// The program's own translations come from its file, which was written just before. Neither file has the supervisor
	// call, and the loop is translated again.
	CHECK(aot_stats(&p[0]).translated < 20);
	CHECK(aot_stats(&p[1]).translated > ADOPTED_BLOCKS * 9 / 10 && aot_stats(&p[2]).translated > ADOPTED_BLOCKS);
	*done = 1;
	CHECK(pthread_join(thread, NULL) == 0);

	// What the program translates afterwards is saved with the rest.
	for (size_t i = 0; i < PROGRAM_BLOCKS; i++)
		adoption_write_block(&program_code[0x1000 / 4 + 3 * i]);
	program_code[0x1000 / 4 + 3 * PROGRAM_BLOCKS] = 0xd4000001; // svc #0
	struct darling_emu_arm64_state state = {.pc = program.address + 0x1000};
	state.x[4] = cache.address;
	CHECK(darling_emu_arm64_run(p[0].cpu, &state).reason == DARLING_EMU_ARM64_SVC && state.x[0] == PROGRAM_BLOCKS);
	darling_emu_arm64_cache_save(p[0].process);
	CHECK(adoption_run(&p[0], false) == ADOPTED_BLOCKS && adoption_run(&p[0], true) == PROGRAM_BLOCKS);
	struct aot_process later = shared_cache_start(directories[0], &cache, &program);
	darling_emu_arm64_map_image(later.process, &program);
	state = (struct darling_emu_arm64_state){.pc = program.address + 0x1000};
	state.x[4] = cache.address;
	CHECK(darling_emu_arm64_run(later.cpu, &state).reason == DARLING_EMU_ARM64_SVC && state.x[0] == PROGRAM_BLOCKS);
	CHECK(adoption_run(&later, false) == ADOPTED_BLOCKS && adoption_run(&later, true) == PROGRAM_BLOCKS);
	CHECK(aot_stats(&later).translated < 20);
	aot_stop(&later);

	// Code that changes afterwards is translated again.
	code[0] = 0x91000c00; // add x0, x0, #3
	darling_emu_arm64_invalidate(p[0].process, cache.address, 4);
	CHECK(adoption_run(&p[0], false) == ADOPTED_BLOCKS + 2);
	darling_emu_arm64_destroy(second);
	for (int i = 0; i < 3; i++)
		aot_stop(&p[i]);

	CHECK(darling_emu_arm64_shared_cache_record_name(&cache, name, sizeof(name)) > 0);
	CHECK(darling_emu_arm64_aot_build_name(build, sizeof(build)) > 0);
	for (int i = 0; i < 2; i++) {
		snprintf(record, sizeof(record), "%s/%s", directories[i], name);
		CHECK(unlink(record) == 0);
		aot_file(directories[i], &cache, file, sizeof(file));
		CHECK(unlink(file) == 0);
		snprintf(sub, sizeof(sub), "%s/%s", directories[i], build);
		CHECK(rmdir(sub) == 0);
		bool temporary;
		while (cache_files(directories[i], file, sizeof(file), &temporary) > 0)
			CHECK(unlink(file) == 0);
		CHECK(rmdir(directories[i]) == 0);
	}
	CHECK(munmap(cache_code, cache_code_size) == 0);
	cache_code_size = CACHE_CODE_SIZE;
}

static void test_persistent_cache(void)
{
	// A process whose CPUs have their own translation caches keeps no persistent one.
	struct darling_emu_arm64_process* private_process =
		darling_emu_arm64_create_process(1, DARLING_EMU_ARM64_DIRECT_MEMORY | DARLING_EMU_ARM64_PRIVATE_CODE, 0);
	CHECK(private_process);
	const char* tmp = getenv("TMPDIR");
	char directory[PATH_MAX];
	snprintf(directory, sizeof(directory), "%s/mldr-dynarmic-cache-XXXXXX", tmp && *tmp ? tmp : "/tmp");
	CHECK(mkdtemp(directory));
	cache_code = mmap(NULL, CACHE_CODE_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(cache_code != MAP_FAILED);
	cache_write_code(1);
	const struct darling_emu_arm64_image image = {
		.address = (uintptr_t)cache_code, .size = CACHE_CODE_SIZE,
		.uuid = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16},
		.cputype = 0x0100000c, .file_offset = 0, .inode = 42, .file_size = CACHE_CODE_SIZE, .mtime_sec = 1000,
	};
	CHECK(darling_emu_arm64_cache_open(private_process, directory, &image) == -1);
	darling_emu_arm64_destroy_process(private_process);

	// Cold: nothing to load; the translations are saved (privately to the user).
	struct cache_process p = cache_start(directory, &image, &image);
	CHECK(p.loaded == 0);
	CHECK(cache_run(&p) == CACHE_BLOCKS);
	CHECK(cache_stats(&p).translated >= CACHE_BLOCKS);
	darling_emu_arm64_cache_save(p.process);
	CHECK(cache_stats(&p).saved > 0);
	cache_stop(&p);
	char file[PATH_MAX];
	bool temporary;
	CHECK(cache_files(directory, file, sizeof(file), &temporary) == 1 && !temporary);
	struct stat st;
	CHECK(stat(file, &st) == 0 && (st.st_mode & 077) == 0);

	// Warm: the same image at the same address runs the saved translations, nothing is translated.
	p = cache_start(directory, &image, &image);
	CHECK(p.loaded >= CACHE_BLOCKS);
	CHECK(cache_stats(&p).activated >= CACHE_BLOCKS);
	CHECK(cache_run(&p) == CACHE_BLOCKS);
	CHECK(cache_stats(&p).translated == 0);
	// Nothing new to save: the file stays as it is.
	darling_emu_arm64_cache_save(p.process);
	CHECK(cache_stats(&p).saved == 0);
	cache_stop(&p);

	// Nor when the process translated much code that is in no image: that is not saved.
	uint32_t* const image_code = cache_code;
	uint32_t* const generated_code =
		mmap(NULL, CACHE_CODE_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(generated_code != MAP_FAILED);
	p = cache_start(directory, &image, &image);
	CHECK(cache_run(&p) == CACHE_BLOCKS);
	cache_code = generated_code;
	cache_write_code(3);
	CHECK(cache_run(&p) == CACHE_BLOCKS + 2);
	CHECK(cache_stats(&p).translated >= CACHE_BLOCKS);
	darling_emu_arm64_cache_save(p.process);
	CHECK(cache_stats(&p).saved == 0);
	cache_stop(&p);
	cache_code = image_code;
	CHECK(munmap(generated_code, CACHE_CODE_SIZE) == 0);

	// Loaded translations are not used before their image is mapped: other code at the address runs.
	cache_write_code(2);
	p = cache_start(directory, &image, NULL);
	CHECK(p.loaded >= CACHE_BLOCKS);
	CHECK(cache_run(&p) == CACHE_BLOCKS + 1);
	CHECK(cache_stats(&p).activated == 0);
	cache_stop(&p);

	// A file that changed (same UUID, other modification time) at the address: the translations are not used.
	struct darling_emu_arm64_image changed = image;
	changed.mtime_nsec = 1;
	p = cache_start(directory, &image, &changed);
	CHECK(cache_stats(&p).activated == 0);
	CHECK(cache_run(&p) == CACHE_BLOCKS + 1);
	cache_stop(&p);
	// Nor when it is mapped elsewhere (it is the image at the address that matters).
	struct darling_emu_arm64_image moved = image;
	moved.address += CACHE_CODE_SIZE;
	p = cache_start(directory, &image, &moved);
	CHECK(cache_stats(&p).activated == 0);
	// Once the file was seen at its new address, its translations for the old one are dropped.
	darling_emu_arm64_map_image(p.process, &image);
	CHECK(cache_stats(&p).activated == 0);
	CHECK(cache_run(&p) == CACHE_BLOCKS + 1);
	cache_stop(&p);
	cache_write_code(1);

	// The range is reserved (its translations invalidated) before the image is mapped there, as dyld does: the
	// image's translations are used once it is mapped.
	p = cache_start(directory, &image, NULL);
	darling_emu_arm64_invalidate(p.process, (uintptr_t)cache_code, CACHE_CODE_SIZE);
	darling_emu_arm64_map_image(p.process, &image);
	CHECK(cache_stats(&p).activated >= CACHE_BLOCKS);
	CHECK(cache_run(&p) == CACHE_BLOCKS);
	CHECK(cache_stats(&p).translated == 0);
	cache_stop(&p);

	// Code that changes after the image was mapped (made writable and written, then its translations invalidated)
	// runs as changed, and the image's translations are not saved any more.
	p = cache_start(directory, &image, &image);
	CHECK(cache_run(&p) == CACHE_BLOCKS);
	cache_write_code(2);
	darling_emu_arm64_invalidate(p.process, (uintptr_t)cache_code, CACHE_CODE_SIZE);
	CHECK(cache_run(&p) == CACHE_BLOCKS + 1);
	CHECK(cache_stats(&p).translated >= CACHE_BLOCKS);
	darling_emu_arm64_cache_save(p.process);
	CHECK(cache_stats(&p).saved == 0);
	cache_stop(&p);
	cache_write_code(1);

	// The process forks with the loaded translations in use; the child runs and saves them too.
	p = cache_start(directory, &image, &image);
	darling_emu_arm64_fork_prepare(p.process);
	darling_emu_arm64_fork_lock(p.process);
	pid_t child = fork();
	darling_emu_arm64_fork_finish(p.cpu, child == 0);
	CHECK(child >= 0);
	if (child == 0) {
		CHECK(cache_run(&p) == CACHE_BLOCKS);
		CHECK(cache_stats(&p).translated == 0);
		_exit(0);
	}
	int status;
	CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	CHECK(cache_run(&p) == CACHE_BLOCKS);
	cache_stop(&p);

	// A damaged or truncated file is not used.
	char saved[PATH_MAX + 8];
	snprintf(saved, sizeof(saved), "%s.good", file);
	CHECK(rename(file, saved) == 0);
	const long sizes[] = {-1, 100, 4096};
	for (size_t i = 0; i < 3; ++i) {
		copy_file(saved, file, sizes[i], i == 0 ? -2 : -1);
		p = cache_start(directory, &image, &image);
		CHECK(p.loaded == 0 && cache_stats(&p).activated == 0);
		CHECK(cache_run(&p) == CACHE_BLOCKS);
		cache_stop(&p);
	}
	// Nor one that others than the user may write.
	copy_file(saved, file, -1, -1);
	CHECK(chmod(file, 0620) == 0);
	p = cache_start(directory, &image, &image);
	CHECK(p.loaded == 0);
	cache_stop(&p);
	CHECK(unlink(saved) == 0 && unlink(file) == 0);

	// Processes of another program have another file. Several of them save at once: one complete file is left.
	struct darling_emu_arm64_image other = image;
	other.uuid[0] = 0xff;
	pid_t children[4];
	// Every child reads (finds no file) and translates before any of them saves.
	int ready[2], go[2];
	CHECK(pipe(ready) == 0 && pipe(go) == 0);
	for (size_t i = 0; i < 4; ++i) {
		children[i] = fork();
		CHECK(children[i] >= 0);
		if (children[i] == 0) {
			struct cache_process c = cache_start(directory, &other, &image);
			CHECK(c.loaded == 0);
			CHECK(cache_run(&c) == CACHE_BLOCKS);
			char byte = 0;
			CHECK(write(ready[1], &byte, 1) == 1 && read(go[0], &byte, 1) == 1);
			darling_emu_arm64_cache_save(c.process);
			CHECK(cache_stats(&c).saved > 0);
			_exit(0);
		}
	}
	for (size_t i = 0; i < 4; ++i) {
		char byte;
		CHECK(read(ready[0], &byte, 1) == 1);
	}
	CHECK(write(go[1], "gogo", 4) == 4);
	close(ready[0]);
	close(ready[1]);
	close(go[0]);
	close(go[1]);
	for (size_t i = 0; i < 4; ++i)
		CHECK(waitpid(children[i], &status, 0) == children[i] && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	CHECK(cache_files(directory, file, sizeof(file), &temporary) == 1 && !temporary);
	p = cache_start(directory, &other, &image);
	CHECK(p.loaded >= CACHE_BLOCKS && cache_stats(&p).activated >= CACHE_BLOCKS);
	CHECK(cache_run(&p) == CACHE_BLOCKS && cache_stats(&p).translated == 0);
	cache_stop(&p);
	p = cache_start(directory, &image, &image);
	CHECK(p.loaded == 0);
	cache_stop(&p);

	CHECK(unlink(file) == 0);

	// Host memory accesses in loaded translations: a load and an atomic read and write the memory directly, and when
	// the host refuses the access, the fault still reaches the memory callbacks (which report it): the faulting
	// instruction is found in the side tables of the loaded file.
	cache_code[CACHE_MEMORY] = 0xf9400022;     // ldr x2, [x1]
	cache_code[CACHE_MEMORY + 1] = 0xd4000001; // svc #0
	cache_code[CACHE_MEMORY + 2] = 0xf8230022; // ldadd x3, x2, [x1]
	cache_code[CACHE_MEMORY + 3] = 0xd4000001; // svc #0
	struct darling_emu_arm64_image memory_image = image;
	memory_image.uuid[0] = 0xfe;
	uint64_t* const cells = mmap(NULL, 3 * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(cells != MAP_FAILED);
	uint64_t* const none = cells + 512;
	uint64_t* const read_only = cells + 1024;
	cells[0] = 0x1122334455667788;
	cache_cells = cells;
	*read_only = 5;
	CHECK(mprotect(none, 4096, PROT_NONE) == 0 && mprotect(read_only, 4096, PROT_READ) == 0);
	uint64_t value;
	p = cache_start(directory, &memory_image, &memory_image);
	CHECK(p.loaded == 0);
	CHECK(cache_run(&p) == CACHE_BLOCKS); // enough new code for a save
	CHECK(cache_run_memory(&p, 0, (uintptr_t)cells, &value).reason == DARLING_EMU_ARM64_SVC && value == cells[0]);
	CHECK(cache_run_memory(&p, 2, (uintptr_t)&cells[1], &value).reason == DARLING_EMU_ARM64_SVC && value == 0);
	darling_emu_arm64_cache_save(p.process);
	CHECK(cache_stats(&p).saved > 0);
	cache_stop(&p);
	// With cold code interpreted, a block the file holds runs from it, not in the interpreter (whose loads go through
	// the callbacks).
	cache_extra_flags = DARLING_EMU_ARM64_INTERPRET_COLD;
	p = cache_start(directory, &memory_image, &memory_image);
	CHECK(p.loaded > 0);
	CHECK(cache_run_memory(&p, 0, (uintptr_t)cells, &value).reason == DARLING_EMU_ARM64_SVC && value == cells[0]);
	CHECK(cache_cell_reads == 0 && cache_stats(&p).translated == 0);
	cache_stop(&p);
	cache_extra_flags = 0;
	p = cache_start(directory, &memory_image, &memory_image);
	CHECK(p.loaded > 0);
	CHECK(cache_run_memory(&p, 0, (uintptr_t)cells, &value).reason == DARLING_EMU_ARM64_SVC && value == cells[0]);
	CHECK(cache_run_memory(&p, 2, (uintptr_t)&cells[1], &value).reason == DARLING_EMU_ARM64_SVC && value == 1);
	CHECK(cells[1] == 2);
	CHECK(cache_stats(&p).translated == 0 && cache_cell_reads == 0);
	struct darling_emu_arm64_exit stop = cache_run_memory(&p, 0, (uintptr_t)none + 8, &value);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == (uintptr_t)none + 8);
	// The load that faulted is translated again to read through the callbacks.
	CHECK(cache_run_memory(&p, 0, (uintptr_t)cells, &value).reason == DARLING_EMU_ARM64_SVC && value == cells[0]);
	CHECK(cache_cell_reads == 1);
	stop = cache_run_memory(&p, 2, (uintptr_t)read_only, &value);
	CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == (uintptr_t)read_only);
	CHECK(*read_only == 5);
	cache_stop(&p);
	cache_cells = NULL;
	CHECK(munmap(cells, 3 * 4096) == 0);
	CHECK(cache_files(directory, file, sizeof(file), &temporary) == 1 && !temporary);
	CHECK(unlink(file) == 0);

	CHECK(rmdir(directory) == 0);
	CHECK(munmap(cache_code, CACHE_CODE_SIZE) == 0);
}

static unsigned fast_svc_calls;
static uint64_t fast_svc_last_address;
static uint32_t fast_svc_last_immediate;

// Completes `svc #0` with x8 == 1 at CODE + 4 (x0 += 100, x1 = 7) and refuses every other supervisor call.
static bool fast_svc(void* context, uint64_t address, uint32_t immediate, uint64_t x[9])
{
	(void)context;
	fast_svc_calls++;
	fast_svc_last_address = address;
	fast_svc_last_immediate = immediate;
	if (immediate != 0 || x[8] != 1 || address != CODE + 4)
		return false;
	x[0] += 100;
	x[1] = 7;
	return true;
}

// A supervisor call the loader completes in fast_svc does not stop the CPU: the code after it runs with the registers
// the callback changed. A refused one stops the CPU at the call with the registers as they were.
static void test_fast_svc(void)
{
	struct memory memory = {
		.code = {
			0xd2800028, // movz x8, #1
			0xd4000001, // svc #0 (done by fast_svc)
			0x91000402, // add x2, x0, #1
			0xd2800048, // movz x8, #2
			0xd4000001, // svc #0 (refused)
			0xd4001001, // svc #0x80 (refused)
		},
	};
	const struct darling_emu_arm64_memory callbacks = {&memory, read_memory, write_memory, compare_exchange, 0, fast_svc};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(1, code_flags, 0);
	CHECK(process);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	fast_svc_calls = 0;
	struct darling_emu_arm64_state state = {.x = {5, 1, 2, 3}, .pc = CODE};
	struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && stop.immediate == 0 && stop.address == CODE + 16);
	CHECK(state.pc == CODE + 20 && fast_svc_calls == 2 && fast_svc_last_address == CODE + 16);
	CHECK(state.x[0] == 105 && state.x[1] == 7 && state.x[2] == 106 && state.x[3] == 3 && state.x[8] == 2);
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && stop.immediate == 0x80 && stop.address == CODE + 20);
	CHECK(fast_svc_calls == 3 && fast_svc_last_immediate == 0x80);
	CHECK(state.pc == CODE + 24 && state.x[0] == 105 && state.x[1] == 7 && state.x[8] == 2);
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

// The counter registers count CLOCK_MONOTONIC in mach time units (24 MHz, 125/3 ns per tick), and CNTFRQ_EL0 says so.
static void test_counter(void)
{
	struct memory memory = {
		.code = {
			0xd53be000, // mrs x0, cntfrq_el0
			0xd53be041, // mrs x1, cntvct_el0
			0xd53be022, // mrs x2, cntpct_el0
			0xd4000001, // svc #0
		},
	};
	const struct darling_emu_arm64_memory callbacks = {&memory, read_memory, write_memory, compare_exchange, 0};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(1, code_flags, 0);
	CHECK(process);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	struct timespec before, after;
	struct darling_emu_arm64_state state = {.pc = CODE};
	CHECK(clock_gettime(CLOCK_MONOTONIC, &before) == 0);
	struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(clock_gettime(CLOCK_MONOTONIC, &after) == 0);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.pc == CODE + 16);
	const uint64_t first = (uint64_t)before.tv_sec * 24000000 + (uint64_t)before.tv_nsec * 3 / 125;
	const uint64_t last = (uint64_t)after.tv_sec * 24000000 + (uint64_t)after.tv_nsec * 3 / 125;
	CHECK(state.x[0] == 24000000);
	CHECK(first <= state.x[1] && state.x[1] <= state.x[2] && state.x[2] <= last);
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

// Conditional branches forward of a block's start leave the block only when taken (side exits), and the block goes
// on: every path gives the result of the instructions it ran, and a fault after such a branch and after a loop stops
// with the registers and flags as they were at the faulting load.
static void test_forward_branches(void)
{
	struct memory memory = {
		.code = {
			0xd28000a1, // movz x1, #5
			0xf100001f, // cmp x0, #0
			0x54000060, // b.eq CODE + 20
			0x91000421, // add x1, x1, #1
			0xb4000042, // cbz x2, CODE + 24
			0x91002821, // add x1, x1, #10 (CODE + 20)
			0xf1000463, // subs x3, x3, #1 (CODE + 24)
			0x54ffffe1, // b.ne CODE + 24
			0xf94000a4, // ldr x4, [x5]
			0xd4000001, // svc #0
		},
		.data = 77,
	};
	static const struct {
		uint64_t x0, x2, x1;
	} paths[] = {{0, 0, 15}, {1, 0, 6}, {1, 1, 16}};
	const struct darling_emu_arm64_memory callbacks = {&memory, read_memory, write_memory, compare_exchange, 0};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(1, code_flags, 0);
	CHECK(process);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
		struct darling_emu_arm64_state state = {.x = {paths[i].x0, 0, paths[i].x2, 3, 0, DATA}, .pc = CODE};
		struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.pc == CODE + 40);
		CHECK(state.x[1] == paths[i].x1 && state.x[3] == 0 && state.x[4] == 77);

		state = (struct darling_emu_arm64_state){.x = {paths[i].x0, 0, paths[i].x2, 3, 0, DATA + 0x800}, .pc = CODE};
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == DATA + 0x800 && state.pc == CODE + 32);
		// subs of 1 - 1: Z and C set, N and V clear
		CHECK(state.x[1] == paths[i].x1 && state.x[3] == 0 && state.x[4] == 0 && state.pstate >> 28 == 6);
	}
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

static bool registers_fast_svc(void* context, uint64_t address, uint32_t immediate, uint64_t x[9])
{
	(void)context;
	if (immediate != 0 || address != CODE + 24 || x[8] != 1)
		return false;
	x[0] += 100;
	x[1] = 7;
	x[8] = 9;
	return true;
}

// Translated code keeps some guest registers in host registers from one block to the next (NZCV, X0, X1 and X8; SP and
// LR are checked too). Whatever reads or writes the state from outside translated code sees and changes the current
// values: a supervisor call the loader completes, a fault reported through the memory callbacks, the state a run stops
// with, and the state the next run starts from.
static void test_registers_across_blocks(void)
{
	struct memory memory = {
		.code = {
			0xd2800160, // movz x0, #11
			0xd28002c1, // movz x1, #22
			0xd2800028, // movz x8, #1
			0xd10043ff, // sub sp, sp, #0x10
			0xeb00001f, // cmp x0, x0
			0x9400000b, // bl CODE + 64
			0xd4000001, // svc #0 (done by registers_fast_svc)
			0x8b010002, // add x2, x0, x1
			0x54000040, // b.eq CODE + 40
			0xd4200020, // brk #1
			0x10000069, // adr x9, CODE + 52 (CODE + 40)
			0xd61f0120, // br x9
			0xd4200040, // brk #2
			0xf94000a4, // ldr x4, [x5] (CODE + 52)
			0xd4001001, // svc #0x80 (refused)
			0xd4200060, // brk #3
			0x91000400, // add x0, x0, #1 (CODE + 64)
			0xd65f03c0, // ret
		},
		.data = 77,
	};
	const struct darling_emu_arm64_memory callbacks = {&memory, read_memory, write_memory, compare_exchange, 0,
		registers_fast_svc};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(1, code_flags, 0);
	CHECK(process);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	for (int round = 0; round < 2; ++round) {
		struct darling_emu_arm64_state state = {.x = {[5] = DATA + 0x800}, .sp = 0x8000, .pc = CODE};
		struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == DATA + 0x800 && state.pc == CODE + 52);
		CHECK(state.x[0] == 112 && state.x[1] == 7 && state.x[2] == 119 && state.x[8] == 9 && state.x[9] == CODE + 52);
		CHECK(state.x[30] == CODE + 24 && state.sp == 0x8000 - 16 && state.pstate >> 28 == 6);

		state.x[5] = DATA;
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && stop.immediate == 0x80 && state.pc == CODE + 60);
		CHECK(state.x[4] == 77 && state.x[0] == 112 && state.x[1] == 7 && state.x[30] == CODE + 24);
		CHECK(state.sp == 0x8000 - 16 && state.pstate >> 28 == 6);

		// A run starts from the state it is given, not from what the previous run left in host registers.
		state = (struct darling_emu_arm64_state){.x = {1, 2, [8] = 4, [30] = CODE + 56}, .sp = 0x5000, .pc = CODE + 64};
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && stop.immediate == 0x80 && state.pc == CODE + 60);
		CHECK(state.x[0] == 2 && state.x[1] == 2 && state.x[8] == 4 && state.x[30] == CODE + 56 && state.sp == 0x5000);
		CHECK(state.pstate >> 28 == 0);
	}
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

// A compare's flags reach the code that reads them, where other code would let it leave them out: after a fault or a
// breakpoint that the caller handles, after a function that does not return to the instruction after its call, and after a
// change of the code that follows.
static void test_flags_ahead(void)
{
	struct memory memory = {
		.code = {
			0xeb03005f, // cmp x2, x3
			0x14000002, // b CODE + 12
			0xd4200040, // brk #2
			0xf94000a4, // ldr x4, [x5] (CODE + 12)
			0xd4200020, // brk #1
			0x9a9f17e6, // cset x6, eq
			0xf100041f, // cmp x0, #1
			0x9a9f17e7, // cset x7, eq
			0xd4000001, // svc #0
			0xeb03005f, // cmp x2, x3 (CODE + 36)
			0x94000004, // bl CODE + 56
			0xf100041f, // cmp x0, #1: data, which the function skips
			0x9a9f17e6, // cset x6, eq
			0xd4000001, // svc #0
			0x910013de, // add x30, x30, #4 (CODE + 56)
			0xd65f03c0, // ret
			0xeb03005f, // cmp x2, x3 (CODE + 64)
			0x14000001, // b CODE + 72
			0x91000400, // add x0, x0, #1 (CODE + 72)
			0xf100041f, // cmp x0, #1
			0x9a9f17e6, // cset x6, eq
			0xd4000001, // svc #0
		},
		.data = 77,
	};
	const struct darling_emu_arm64_memory callbacks = {&memory, read_memory, write_memory, compare_exchange};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(1, code_flags, 0);
	CHECK(process);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	for (int round = 0; round < 4; ++round) {
		const uint64_t equal = round & 1;
		struct darling_emu_arm64_state state = {.x = {1, [2] = 5, 5 + !equal, [5] = DATA + 0x800}, .pc = CODE};
		struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && state.pc == CODE + 12);
		state.x[5] = DATA;
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_BREAKPOINT);
		state.pc = CODE + 20;
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[4] == 77 && state.x[6] == equal && state.x[7] == 1);

		state = (struct darling_emu_arm64_state){.x = {1, [2] = 5, 5 + !equal}, .pc = CODE + 36};
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.pc == CODE + 56 && state.x[6] == equal);
	}

	struct darling_emu_arm64_state state = {.x = {5, [2] = 5, 5}, .pc = CODE + 64};
	struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[0] == 6 && state.x[6] == 0);
	memory.code[19] = 0xd503201f; // nop: the cset reads the flags of the first compare now
	darling_emu_arm64_invalidate(process, CODE + 76, 4);
	state = (struct darling_emu_arm64_state){.x = {5, [2] = 5, 5}, .pc = CODE + 64};
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[0] == 6 && state.x[6] == 1);
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

static struct memory deferred_memory;

static uint64_t deferred_swap(uint64_t address, uint64_t value)
{
	CHECK(address == DATA);
	return atomic_exchange(&deferred_memory.data, value);
}

// The same as the direct memory test's DEFERRED_CODE run, through the memory callbacks.
static void test_deferred_stores(void)
{
	struct memory* memory = &deferred_memory;
	*memory = (struct memory){.code = {DEFERRED_CODE}};
	const struct darling_emu_arm64_memory callbacks = {memory, read_memory, write_memory, compare_exchange, 0};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(1, code_flags, 0);
	CHECK(process);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	deferred_check(cpu, CODE, DATA + 0x800, DATA, RENDEZVOUS + 8, deferred_swap);
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

// Unconditional direct branches (B, BL) may continue a block at their target, so one block can translate several
// guest code ranges. A fault in a later range is reported at its instruction with the state before it; a change to
// the code of any range (followed by an invalidation, as after IC IVAU) takes effect; the result survives a fork.
static _Atomic bool superblock_spinning;

static void* superblock_spin(void* context)
{
	struct darling_emu_arm64* cpu = context;
	atomic_store(&superblock_spinning, true);
	struct darling_emu_arm64_state state = {.x = {[1] = 0}, .pc = CODE + 64};
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_INTERRUPTED && state.pc == CODE + 64 && stop.address == state.pc);
	CHECK(state.x[1] > 0 && state.x[30] == CODE + 80);
	return NULL;
}

static uint64_t superblock_run(struct darling_emu_arm64* cpu, uint64_t x5)
{
	struct darling_emu_arm64_state state = {.x = {[4] = 0x44, [5] = x5}, .pc = CODE};
	const struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.pc == CODE + 16 && state.x[4] == 77);
	CHECK(state.x[30] == CODE + 8);
	return state.x[0];
}

static void test_superblocks(void)
{
	struct memory memory = {
		.code = {
			0xd2800020, // movz x0, #1
			0x94000007, // bl CODE + 32
			0x91019000, // add x0, x0, #100
			0xd4000001, // svc #0
			0xd4200120, // brk #9
			0xd4200120, // brk #9
			0xd4200120, // brk #9
			0xd4200120, // brk #9
			0x91000800, // add x0, x0, #2 (CODE + 32)
			0x14000003, // b CODE + 48
			0xd4200020, // brk #1
			0xd4200020, // brk #1
			0xf94000a4, // ldr x4, [x5] (CODE + 48)
			0x91001000, // add x0, x0, #4
			0xd65f03c0, // ret
			0xd4200020, // brk #1
			0x14000002, // b CODE + 72 (CODE + 64)
			0xd4200020, // brk #1
			0x91000421, // add x1, x1, #1 (CODE + 72)
			0x94000002, // bl CODE + 84
			0xd4200040, // brk #2
			0x17fffffb, // b CODE + 64 (CODE + 84)
		},
		.data = 77,
	};
	const struct darling_emu_arm64_memory callbacks = {&memory, read_memory, write_memory, compare_exchange, 0};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(2, code_flags, 0);
	CHECK(process);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);

	CHECK(superblock_run(cpu, DATA) == 107);
	struct darling_emu_arm64_state state = {.x = {[4] = 0x44, [5] = DATA + 0x800}, .pc = CODE};
	struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == DATA + 0x800 && state.pc == CODE + 48);
	CHECK(state.x[0] == 3 && state.x[4] == 0x44 && state.x[30] == CODE + 8);

	// The callee's first instruction (the second range), then the instruction after the load (the third range).
	memory.code[8] = 0x91000c00; // add x0, x0, #3
	darling_emu_arm64_invalidate(process, CODE + 32, 4);
	CHECK(superblock_run(cpu, DATA) == 108);
	memory.code[13] = 0x91001400; // add x0, x0, #5
	darling_emu_arm64_invalidate(process, CODE + 52, 4);
	CHECK(superblock_run(cpu, DATA) == 109);
	// A change elsewhere leaves it as it is.
	darling_emu_arm64_invalidate(process, CODE + 16, 16);
	CHECK(superblock_run(cpu, DATA) == 109);

	const pid_t child = fork();
	CHECK(child >= 0);
	if (child == 0) {
		memory.code[1] = 0x94000006; // bl CODE + 28: runs into the brk #9 there
		darling_emu_arm64_invalidate(process, CODE + 4, 4);
		state = (struct darling_emu_arm64_state){.x = {[5] = DATA}, .pc = CODE};
		stop = darling_emu_arm64_run(cpu, &state);
		_exit(stop.reason == DARLING_EMU_ARM64_BREAKPOINT && stop.address == CODE + 28 && state.x[0] == 1 ? 0 : 1);
	}
	int status;
	CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	CHECK(superblock_run(cpu, DATA) == 109);

	// A loop of direct branches only: an interrupt stops it where it links back, with the state of that point.
	pthread_t spinner;
	atomic_store(&superblock_spinning, false);
	CHECK(pthread_create(&spinner, NULL, superblock_spin, cpu) == 0);
	while (!atomic_load(&superblock_spinning))
		sched_yield();
	usleep(20000);
	darling_emu_arm64_interrupt(cpu);
	CHECK(pthread_join(spinner, NULL) == 0);

	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

// Calls and returns: deeper than any stack the backend keeps for them, returns to another place than after the call, and
// calls that never return.
static void test_calls(void)
{
	static const uint32_t instructions[] = {
		0x94000002, // bl CODE + 8
		0xd4000001, // svc #0
		0xb40000c0, // cbz x0, CODE + 32 (CODE + 8)
		0xa9bf7bfd, // stp x29, x30, [sp, #-16]!
		0xd1000400, // sub x0, x0, #1
		0x97fffffd, // bl CODE + 8
		0xa8c17bfd, // ldp x29, x30, [sp], #16
		0x91000421, // add x1, x1, #1
		0xd65f03c0, // ret (CODE + 32)
		0x94000005, // bl CODE + 56 (CODE + 36)
		0x91019021, // add x1, x1, #100
		0xf1000400, // subs x0, x0, #1
		0x54ffffa1, // b.ne CODE + 36
		0xd4000001, // svc #0
		0x910013de, // add x30, x30, #4 (CODE + 56)
		0x91000421, // add x1, x1, #1
		0xd65f03c0, // ret
		0xf1000400, // subs x0, x0, #1 (CODE + 68)
		0x54000080, // b.eq CODE + 88
		0x94000001, // bl CODE + 80
		0x91000421, // add x1, x1, #1 (CODE + 80)
		0xd61f00a0, // br x5
		0xd4000001, // svc #0 (CODE + 88)
	};
	enum { DEPTH = 100000, STACK = (DEPTH + 1) * 16 };
	uint32_t* code = mmap(NULL, CACHE_CODE_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	uint8_t* stack = mmap(NULL, STACK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(code != MAP_FAILED && stack != MAP_FAILED);
	memcpy(code, instructions, sizeof(instructions));
	cache_code = code;
	static const struct darling_emu_arm64_memory callbacks = {NULL, cache_read, cache_write, cache_exchange, 0};
	struct darling_emu_arm64_process* process =
		darling_emu_arm64_create_process(1, DARLING_EMU_ARM64_DIRECT_MEMORY | code_flags, 0);
	CHECK(process);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	const uint64_t base = (uintptr_t)code;
	for (int i = 0; i < 3; ++i) {
		struct darling_emu_arm64_state state = {.x = {DEPTH}, .sp = (uintptr_t)stack + STACK, .pc = base};
		struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.pc == base + 8);
		CHECK(state.x[0] == 0 && state.x[1] == DEPTH && state.sp == (uintptr_t)stack + STACK);

		state = (struct darling_emu_arm64_state){.x = {DEPTH}, .pc = base + 36};
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.pc == base + 56);
		CHECK(state.x[0] == 0 && state.x[1] == DEPTH);

		state = (struct darling_emu_arm64_state){.x = {DEPTH, [5] = base + 68}, .pc = base + 68};
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.pc == base + 92);
		CHECK(state.x[0] == 0 && state.x[1] == DEPTH - 1);
	}
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
	CHECK(munmap(code, CACHE_CODE_SIZE) == 0 && munmap(stack, STACK) == 0);
}

static void test_process(void)
{
	struct memory memory = {
		.code = {
			0x91001c00, // add x0, x0, #7
			0xd53bd061, // mrs x1, tpidrro_el0
			0xf9000040, // str x0, [x2]
			0xd4001001, // svc #0x80
			0xf9400043, // ldr x3, [x2]
			0xd4000001, // svc #0
			0xc85f7c40, // ldxr x0, [x2]
			0x91000400, // add x0, x0, #1
			0xc8047c40, // stxr w4, x0, [x2]
			0xd4000001, // svc #0
			0xd4200000, // brk #0
			0xc85f7c40, // ldxr x0, [x2]
			0xf9000060, // str x0, [x3] (rendezvous after both CPUs load)
			0xc8047c40, // stxr w4, x0, [x2] (store the same value)
			0xd4000001, // svc #0
			0xf9000060, // str x0, [x3] (notify host before entering the loop)
			0xd61f00a0, // br x5 (indirect loop requiring a dispatcher halt check)
			0xf8e00041, // ldaddal x0, x1, [x2]
			0xd4000001, // svc #0
			0xc8e0fc41, // casal x0, x1, [x2]
			0xd4000001, // svc #0
			0x4860fc82, // caspal x0, x1, x2, x3, [x4]
			0xd4000001, // svc #0
			0xd65f03c0, // ret (x30 is this instruction: a loop through the return stack buffer)
		},
	};
	const struct darling_emu_arm64_memory callbacks = {&memory, read_memory, write_memory, compare_exchange};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(2, code_flags, 0);
	CHECK(process && !darling_emu_arm64_create(process, NULL));
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	struct darling_emu_arm64* second = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu && second && !darling_emu_arm64_create(process, &callbacks));

	struct darling_emu_arm64_state state = {.x = {35, 0, DATA}, .pc = CODE, .tpidrro = 0xcafe};
	struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && stop.immediate == 0x80);
	CHECK(stop.address == CODE + 12 && state.pc == CODE + 16);
	CHECK(state.x[0] == 42 && state.x[1] == state.tpidrro && memory.data == 42);

	state.x[2] = 0;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == 0);
	CHECK(state.pc == CODE + 16);

	state.x[2] = DATA;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && stop.immediate == 0);
	CHECK(state.x[3] == 42 && state.pc == CODE + 24);

	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC);
	CHECK(state.x[4] == 0 && memory.data == 43);

	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_BREAKPOINT && stop.address == CODE + 40);
	state.pc = DATA;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_FETCH_FAULT && stop.address == DATA);

	struct darling_emu_arm64_state second_state = {.x = {35, 0, DATA}, .pc = CODE};
	CHECK(darling_emu_arm64_run(second, &second_state).reason == DARLING_EMU_ARM64_SVC);
	CHECK(second_state.x[0] == 42);

	memory.code[0] = 0x91002000; // add x0, x0, #8
	darling_emu_arm64_invalidate(process, CODE, sizeof(memory.code[0]));
	state.pc = CODE;
	state.x[0] = 35;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && memory.data == 43);

	second_state.pc = CODE;
	second_state.x[0] = 35;
	CHECK(darling_emu_arm64_run(second, &second_state).reason == DARLING_EMU_ARM64_SVC);
	CHECK(second_state.x[0] == 43);

	state.pc = CODE + 8;
	state.x[2] = CODE;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == CODE);
	CHECK(state.pc == CODE + 8);

	pthread_barrier_t barrier;
	CHECK(pthread_barrier_init(&barrier, NULL, 2) == 0);
	memory.barrier = &barrier;
	struct run_args first_run = {cpu, 0}, second_run = {second, 0};
	pthread_t worker;
	CHECK(pthread_create(&worker, NULL, concurrent_exclusive, &second_run) == 0);
	concurrent_exclusive(&first_run);
	CHECK(pthread_join(worker, NULL) == 0);
	CHECK(first_run.exclusive_status + second_run.exclusive_status == 1);
	CHECK(first_run.exclusive_status <= 1 && second_run.exclusive_status <= 1);
	CHECK(pthread_barrier_destroy(&barrier) == 0);
	second_state.pc = CODE;
	second_state.x[0] = 35;
	darling_emu_arm64_interrupt(second);
	stop = darling_emu_arm64_run(second, &second_state);
	CHECK(stop.reason == DARLING_EMU_ARM64_INTERRUPTED && stop.address == CODE);
	CHECK(second_state.x[0] == 35);
	stop = darling_emu_arm64_run(second, &second_state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && second_state.x[0] == 43);


	struct sigaction action = { .sa_handler = interrupt_from_signal }, previous;
	CHECK(sigemptyset(&action.sa_mask) == 0);
	CHECK(sigaction(SIGUSR1, &action, &previous) == 0);
	CHECK(pthread_barrier_init(&barrier, NULL, 2) == 0);
	CHECK(pthread_create(&worker, NULL, run_until_interrupted, second) == 0);
	pthread_barrier_wait(&barrier);
	CHECK(pthread_kill(worker, SIGUSR1) == 0);
	CHECK(pthread_join(worker, NULL) == 0);
	CHECK(pthread_barrier_destroy(&barrier) == 0);
	CHECK(pthread_barrier_init(&barrier, NULL, 2) == 0);
	CHECK(pthread_create(&worker, NULL, run_return_loop_until_interrupted, second) == 0);
	pthread_barrier_wait(&barrier);
	usleep(10 * 1000);
	CHECK(pthread_kill(worker, SIGUSR1) == 0);
	CHECK(pthread_join(worker, NULL) == 0);
	CHECK(sigaction(SIGUSR1, &previous, NULL) == 0);
	CHECK(pthread_barrier_destroy(&barrier) == 0);
	CHECK(pthread_barrier_init(&barrier, NULL, 2) == 0);
	CHECK(pthread_create(&worker, NULL, run_until_interrupted, second) == 0);
	pthread_barrier_wait(&barrier);
	darling_emu_arm64_fork_prepare(process);
	darling_emu_arm64_fork_lock(process);
	const pid_t child = fork();
	darling_emu_arm64_fork_finish(cpu, child == 0);
	CHECK(child >= 0);
	if (child == 0) {
		struct darling_emu_arm64_state child_state = {.pc = CODE, .x = {35, 0, DATA}};
		CHECK(darling_emu_arm64_run(cpu, &child_state).reason == DARLING_EMU_ARM64_SVC);
		CHECK(child_state.x[0] == 43 && child_state.pc == CODE + 16);
		struct darling_emu_arm64* replacement = darling_emu_arm64_create(process, &callbacks);
		CHECK(replacement);
		darling_emu_arm64_destroy(replacement);
		_exit(0);
	}
	CHECK(pthread_join(worker, NULL) == 0);
	CHECK(pthread_barrier_destroy(&barrier) == 0);
	int status;
	CHECK(waitpid(child, &status, 0) == child);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
	memory.barrier = NULL;
	test_lse(cpu, second, &memory);
	test_destroy_during_exclusive_store();
	test_direct_memory();
	test_folded_addresses();

	darling_emu_arm64_destroy(cpu);
	cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy(second);
	darling_emu_arm64_destroy_process(process);

	test_cpu_churn();
	test_concurrent_code_changes();
	test_stop_waits_for_running();
	test_stop_between_calls();
	test_full_cache();
	test_fast_svc();
	test_counter();
	test_forward_branches();
	test_registers_across_blocks();
	test_flags_ahead();
	test_deferred_stores();
	test_superblocks();
	test_calls();
	test_pointer_authentication();
}

// PSTATE.SS: one instruction, or none when it faults
static void test_single_step(void)
{
	struct memory memory = {.code = {
		0x91000400, // add x0, x0, #1
		0x14000002, // b +8
		0xd4200000, // brk #0
		0xf9400021, // ldr x1, [x1]
		0xd4000001, // svc #0
		0xb4000040, // cbz x0, +8
	}};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(1, code_flags, 0);
	CHECK(process);
	const struct darling_emu_arm64_memory callbacks = {
		.context = &memory, .read = read_memory, .write = write_memory, .compare_exchange = compare_exchange,
	};
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	const uint32_t flags = 0x60000000, step = flags | DARLING_EMU_ARM64_PSTATE_SS;
	for (unsigned i = 0; i < 3; ++i) {
		atomic_store(&memory.data, 5);
		struct darling_emu_arm64_state state = {.pc = CODE, .x = {1, DATA}, .pstate = step};
		struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_STEPPED && stop.address == CODE + 4);
		CHECK(state.pc == CODE + 4 && state.x[0] == 2 && state.pstate == flags);
		state.pstate = step;
		CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_STEPPED && state.pc == CODE + 12);
		state.pstate = step;
		CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_STEPPED && state.x[1] == 5);
		state.pstate = step;
		CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC);
		CHECK(state.pc == CODE + 20 && state.pstate == flags);
		// instructions that do not complete leave the bit
		state.pstate = step;
		state.pc = CODE + 8;
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_BREAKPOINT && stop.address == CODE + 8 && state.pstate == step);
		state.pc = CODE + 12;
		state.x[1] = 0;
		stop = darling_emu_arm64_run(cpu, &state);
		CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && state.pc == CODE + 12 && state.pstate == step);
		// so does an interruption that is there first
		state.pc = CODE;
		darling_emu_arm64_interrupt(cpu);
		CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_INTERRUPTED);
		CHECK(state.pc == CODE && state.x[0] == 2 && state.pstate == step);
		// without the bit the same code runs to the supervisor call
		state.x[1] = DATA;
		state.pstate = flags;
		CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC && state.pc == CODE + 20);
	}
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

// Breakpoint and watchpoint registers: what each kind of instruction accesses, one case per encoding.
enum { LOAD = 1, STORE = 2 };
#define WATCH_BASE 0x7000100000ull
#define WATCH_STACK 0x7000200000ull
static const struct {
	uint32_t instruction;
	uint64_t address;
	uint32_t size;
	int access;
} debug_accesses[] = {
#define BASE WATCH_BASE
#define STACK WATCH_STACK
	{0xf9400040, BASE, 8, LOAD}, // ldr x0, [x2]
	{0xf9002040, BASE + 64, 8, STORE}, // str x0, [x2, #64]
	{0x39400c40, BASE + 3, 1, LOAD}, // ldrb w0, [x2, #3]
	{0x79000c40, BASE + 6, 2, STORE}, // strh w0, [x2, #6]
	{0xb9800440, BASE + 4, 4, LOAD}, // ldrsw x0, [x2, #4]
	{0x38dfb040, BASE - 5, 1, LOAD}, // ldrsb w0, [x2, #-5]
	{0xb81f9040, BASE - 7, 4, STORE}, // stur w0, [x2, #-7]
	{0xf8410440, BASE, 8, LOAD}, // ldr x0, [x2], #16
	{0xf81f0c40, BASE - 16, 8, STORE}, // str x0, [x2, #-16]!
	{0xf8408840, BASE + 8, 8, LOAD}, // ldtr x0, [x2, #8]
	{0x38009840, BASE + 9, 1, STORE}, // sttrb w0, [x2, #9]
	{0xf8636840, BASE - 24, 8, LOAD}, // ldr x0, [x2, x3]
	{0xf8637840, BASE - 192, 8, LOAD}, // ldr x0, [x2, x3, lsl #3]
	{0xb8245840, BASE + 48, 4, STORE}, // str w0, [x2, w4, uxtw #2]
	{0x7865d840, BASE - 32, 2, LOAD}, // ldrh w0, [x2, w5, sxtw #1]
	{0x3823e840, BASE - 24, 1, STORE}, // strb w0, [x2, x3, sxtx]
	{0xf94013e0, STACK + 32, 8, LOAD}, // ldr x0, [sp, #32]
	{0xa9bf07e0, STACK - 16, 16, STORE}, // stp x0, x1, [sp, #-16]!
	{0xa8c107e0, STACK, 16, LOAD}, // ldp x0, x1, [sp], #16
	{0x297f0440, BASE - 8, 8, LOAD}, // ldp w0, w1, [x2, #-8]
	{0x69410440, BASE + 8, 8, LOAD}, // ldpsw x0, x1, [x2, #8]
	{0xa8020440, BASE + 32, 16, STORE}, // stnp x0, x1, [x2, #32]
	{0xac420440, BASE + 64, 32, LOAD}, // ldnp q0, q1, [x2, #64]
	{0x6d008440, BASE + 8, 16, STORE}, // stp d0, d1, [x2, #8]
	{0x2d408440, BASE + 4, 8, LOAD}, // ldp s0, s1, [x2, #4]
	{0xadbf0440, BASE - 32, 32, STORE}, // stp q0, q1, [x2, #-32]!
	{0x3dc00440, BASE + 16, 16, LOAD}, // ldr q0, [x2, #16]
	{0x3c9ff040, BASE - 1, 16, STORE}, // stur q0, [x2, #-1]
	{0xfd400440, BASE + 8, 8, LOAD}, // ldr d0, [x2, #8]
	{0x3d000440, BASE + 1, 1, STORE}, // str b0, [x2, #1]
	{0x7c236840, BASE - 24, 2, STORE}, // str h0, [x2, x3]
	{0x3ce37840, BASE - 384, 16, LOAD}, // ldr q0, [x2, x3, lsl #4]
	{0x58000080, CODE + 16, 8, LOAD}, // ldr x0, .+16
	{0x18ffffc0, CODE - 8, 4, LOAD}, // ldr w0, .-8
	{0x98000020, CODE + 4, 4, LOAD}, // ldrsw x0, .+4
	{0x9c000100, CODE + 32, 16, LOAD}, // ldr q0, .+32
	{0x5c000040, CODE + 8, 8, LOAD}, // ldr d0, .+8
	{0x4c407040, BASE, 16, LOAD}, // ld1 {v0.16b}, [x2]
	{0x0c9fa040, BASE, 16, STORE}, // st1 {v0.8b, v1.8b}, [x2], #16
	{0x4c406c40, BASE, 48, LOAD}, // ld1 {v0.2d, v1.2d, v2.2d}, [x2]
	{0x4c9f2840, BASE, 64, STORE}, // st1 {v0.4s, v1.4s, v2.4s, v3.4s}, [x2], #64
	{0x4c408840, BASE, 32, LOAD}, // ld2 {v0.4s, v1.4s}, [x2]
	{0x0c834040, BASE, 24, STORE}, // st3 {v0.8b, v1.8b, v2.8b}, [x2], x3
	{0x4c400040, BASE, 64, LOAD}, // ld4 {v0.16b, v1.16b, v2.16b, v3.16b}, [x2]
	{0x0d401440, BASE, 1, LOAD}, // ld1 {v0.b}[5], [x2]
	{0x0d005840, BASE, 2, STORE}, // st1 {v0.h}[3], [x2]
	{0x4ddf8040, BASE, 4, LOAD}, // ld1 {v0.s}[2], [x2], #4
	{0x4d008440, BASE, 8, STORE}, // st1 {v0.d}[1], [x2]
	{0x0d609040, BASE, 8, LOAD}, // ld2 {v0.s, v1.s}[1], [x2]
	{0x0d006840, BASE, 6, STORE}, // st3 {v0.h, v1.h, v2.h}[1], [x2]
	{0x4d60a440, BASE, 32, LOAD}, // ld4 {v0.d, v1.d, v2.d, v3.d}[1], [x2]
	{0x4d40c840, BASE, 4, LOAD}, // ld1r {v0.4s}, [x2]
	{0x4d60cc40, BASE, 16, LOAD}, // ld2r {v0.2d, v1.2d}, [x2]
	{0x0d40e040, BASE, 3, LOAD}, // ld3r {v0.8b, v1.8b, v2.8b}, [x2]
	{0x0d60e440, BASE, 8, LOAD}, // ld4r {v0.4h, v1.4h, v2.4h, v3.4h}, [x2]
	{0xc85f7c40, BASE, 8, LOAD}, // ldxr x0, [x2]
	{0x085ffc40, BASE, 1, LOAD}, // ldaxrb w0, [x2]
	{0x88067c40, BASE, 4, STORE}, // stxr w6, w0, [x2]
	{0x4806fc40, BASE, 2, STORE}, // stlxrh w6, w0, [x2]
	{0xc87f0440, BASE, 16, LOAD}, // ldxp x0, x1, [x2]
	{0x887f8440, BASE, 8, LOAD}, // ldaxp w0, w1, [x2]
	{0xc8260440, BASE, 16, STORE}, // stxp w6, x0, x1, [x2]
	{0x88268440, BASE, 8, STORE}, // stlxp w6, w0, w1, [x2]
	{0xc8dffc40, BASE, 8, LOAD}, // ldar x0, [x2]
	{0x089ffc40, BASE, 1, STORE}, // stlrb w0, [x2]
	{0x88df7c40, BASE, 4, LOAD}, // ldlar w0, [x2]
	{0xc89f7c40, BASE, 8, STORE}, // stllr x0, [x2]
	{0xb8bfc040, BASE, 4, LOAD}, // ldapr w0, [x2]
	{0xd95f7040, BASE - 9, 8, LOAD}, // ldapur x0, [x2, #-9]
	{0x59005040, BASE + 5, 2, STORE}, // stlurh w0, [x2, #5]
	{0x19801040, BASE + 1, 1, LOAD}, // ldapursb x0, [x2, #1]
	{0xc8a07c41, BASE, 8, LOAD | STORE}, // cas x0, x1, [x2]
	{0x08e0fc41, BASE, 1, LOAD | STORE}, // casalb w0, w1, [x2]
	{0x48207c46, BASE, 16, LOAD | STORE}, // casp x0, x1, x6, x7, [x2]
	{0x0860fc46, BASE, 8, LOAD | STORE}, // caspal w0, w1, w6, w7, [x2]
	{0xf8208041, BASE, 8, LOAD | STORE}, // swp x0, x1, [x2]
	{0x78e08041, BASE, 2, LOAD | STORE}, // swpalh w0, w1, [x2]
	{0xb8200041, BASE, 4, LOAD | STORE}, // ldadd w0, w1, [x2]
	{0xf820305f, BASE, 8, LOAD | STORE}, // stset x0, [x2]
	{0x38e06041, BASE, 1, LOAD | STORE}, // ldumaxalb w0, w1, [x2]
	{0xf87ff440, BASE - 8, 8, LOAD}, // ldraa x0, [x2, #-8]
	{0xf8bffc40, BASE + 4088, 8, LOAD}, // ldrab x0, [x2, #4088]!
	{0xd50b7428, BASE, 64, STORE}, // dc zva, x8
	{0xf9800040, BASE, 0, 0}, // prfm pldl1keep, [x2]
	{0xf89ff040, BASE, 0, 0}, // prfum pldl1keep, [x2, #-1]
	{0xd8000040, BASE, 0, 0}, // prfm pldl1keep, .+8
	{0xd50b7b22, BASE, 0, 0}, // dc cvau, x2
	{0x91002040, BASE, 0, 0}, // add x0, x2, #8
	{0x1e622820, BASE, 0, 0}, // fadd d0, d1, d2
	{0xd61f0040, BASE, 0, 0}, // br x2
	{0xd503201f, BASE, 0, 0}, // nop
#undef BASE
#undef STACK
};

static struct darling_emu_arm64_debug_registers watch_byte(uint64_t address, int access)
{
	struct darling_emu_arm64_debug_registers registers = {0};
	registers.wvr[3] = address & ~7ull;
	registers.wcr[3] = 1 | (2 << 1) | access << 3 | 1ull << (5 + (address & 7));
	return registers;
}

static struct darling_emu_arm64_state debug_state(uint64_t tag)
{
	return (struct darling_emu_arm64_state){
		.pc = CODE, .sp = WATCH_STACK, .pstate = DARLING_EMU_ARM64_PSTATE_DEBUG | DARLING_EMU_ARM64_PSTATE_SS,
		.x = {[2] = WATCH_BASE | tag, [3] = (uint64_t)-24, [4] = 0xffffffff0000000cull, [5] = 0xfffffff0u,
			[8] = WATCH_BASE + 35},
	};
}

static void test_debug_registers(void)
{
	struct memory memory = {0};
	const struct darling_emu_arm64_memory callbacks = {
		.context = &memory, .read = read_memory, .write = write_memory, .compare_exchange = compare_exchange,
	};
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(1, code_flags, 0);
	CHECK(process);
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	struct darling_emu_arm64_debug_registers registers;
	struct darling_emu_arm64_state state;
	struct darling_emu_arm64_exit stop;

	for (size_t i = 0; i < sizeof(debug_accesses) / sizeof(debug_accesses[0]); ++i) {
		const uint64_t first = debug_accesses[i].address, last = first + debug_accesses[i].size - 1;
		const int access = debug_accesses[i].access;
		memory.code[0] = debug_accesses[i].instruction;
		darling_emu_arm64_invalidate(process, CODE, 4);
		if (!access) {
			// watched: the 2 GiB around the base
			registers = (struct darling_emu_arm64_debug_registers){.wvr = {WATCH_BASE}, .wcr = {31ull << 24 | 0x1ffd}};
			darling_emu_arm64_set_debug_registers(cpu, &registers);
			state = debug_state(0);
			CHECK(darling_emu_arm64_run(cpu, &state).reason != DARLING_EMU_ARM64_DEBUG_HIT);
			continue;
		}
		const uint64_t bytes[] = {first - 1, first, last, last + 1};
		for (int j = 0; j < 4; ++j) {
			const bool inside = j == 1 || j == 2;
			for (int kind = LOAD; kind <= (LOAD | STORE); ++kind) {
				registers = watch_byte(bytes[j], kind);
				darling_emu_arm64_set_debug_registers(cpu, &registers);
				state = debug_state(j == 1 ? 0xab00000000000000ull : 0);
				const struct darling_emu_arm64_state before = state;
				stop = darling_emu_arm64_run(cpu, &state);
				if (inside && (kind & access)) {
					CHECK(stop.reason == DARLING_EMU_ARM64_DEBUG_HIT && stop.address == bytes[j]);
					// nothing has happened yet, and the step is still to be done
					CHECK(memcmp(&state, &before, sizeof(state)) == 0);
				} else {
					CHECK(stop.reason != DARLING_EMU_ARM64_DEBUG_HIT);
				}
			}
		}
	}

	const uint32_t code[] = {
		0x91000400, // add x0, x0, #1
		0xf9400041, // ldr x1, [x2]
		0xf9000043, // str x3, [x2]
		0xd1000484, // sub x4, x4, #1
		0xb5ffff84, // cbnz x4, -16
		0xd4000001, // svc #0
	};
	memcpy(memory.code, code, sizeof(code));
	darling_emu_arm64_invalidate(process, CODE, sizeof(code));
	const struct darling_emu_arm64_state start = {
		.pc = CODE, .x = {0, 0, DATA, 9, 3}, .pstate = DARLING_EMU_ARM64_PSTATE_DEBUG,
	};
	atomic_store(&memory.data, 5);

	// the last breakpoint register, and a store watchpoint next to it
	registers = (struct darling_emu_arm64_debug_registers){
		.bvr = {[15] = CODE + 12}, .bcr = {[15] = 0x1e5},
		.wvr = {[7] = DATA}, .wcr = {[7] = 1 | STORE << 3 | 0xff << 5},
	};
	darling_emu_arm64_set_debug_registers(cpu, &registers);
	state = start;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_DEBUG_HIT && stop.address == DATA && state.pc == CODE + 8);
	CHECK(state.x[0] == 1 && state.x[1] == 5 && atomic_load(&memory.data) == 5);
	CHECK(state.pstate & DARLING_EMU_ARM64_PSTATE_DEBUG);
	// still armed: it hits again without having run the store
	CHECK(darling_emu_arm64_run(cpu, &state).address == DATA && atomic_load(&memory.data) == 5);
	registers.wcr[7] &= ~1ull;
	darling_emu_arm64_set_debug_registers(cpu, &registers);
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_DEBUG_HIT && stop.address == CODE + 12 && state.pc == CODE + 12);
	CHECK(atomic_load(&memory.data) == 9);

	// nothing of the program is hit: it runs to its end, supervisor call included, and stays armed
	registers = watch_byte(DATA + 8, LOAD | STORE);
	darling_emu_arm64_set_debug_registers(cpu, &registers);
	state = start;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && state.x[0] == 3 && state.pc == CODE + 24);
	CHECK(state.pstate & DARLING_EMU_ARM64_PSTATE_DEBUG);

	// the registers do nothing in a state without the bit
	registers = watch_byte(DATA, LOAD | STORE);
	darling_emu_arm64_set_debug_registers(cpu, &registers);
	state = start;
	state.pstate = 0;
	CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC && state.x[0] == 3 && !state.pstate);
	// and the bit does nothing without an enabled register
	registers = (struct darling_emu_arm64_debug_registers){.bvr = {CODE}, .wvr = {DATA}, .wcr = {0xff << 5}};
	darling_emu_arm64_set_debug_registers(cpu, &registers);
	state = start;
	CHECK(darling_emu_arm64_run(cpu, &state).reason == DARLING_EMU_ARM64_SVC && state.x[0] == 3);

	// byte address select: from the word that wvr names, and with a gap
	registers = (struct darling_emu_arm64_debug_registers){.wvr = {DATA + 4}, .wcr = {1 | LOAD << 3 | 0xf4 << 5}};
	darling_emu_arm64_set_debug_registers(cpu, &registers);
	state = start;
	CHECK(darling_emu_arm64_run(cpu, &state).address == DATA + 6);
	registers = (struct darling_emu_arm64_debug_registers){.wvr = {DATA}, .wcr = {1 | LOAD << 3 | 0x88 << 5}};
	darling_emu_arm64_set_debug_registers(cpu, &registers);
	state = start;
	CHECK(darling_emu_arm64_run(cpu, &state).address == DATA + 3);

	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy_process(process);
}

int main(void)
{
	// The program's fault handlers come first; the backend's handler chains to them (DARLING_EMU_ARM64_DIRECT_MEMORY).
	struct sigaction fault_action = {.sa_sigaction = direct_fault_handler, .sa_flags = SA_SIGINFO};
	CHECK(sigemptyset(&fault_action.sa_mask) == 0);
	CHECK(sigaction(SIGSEGV, &fault_action, NULL) == 0 && sigaction(SIGBUS, &fault_action, NULL) == 0);

	CHECK(darling_emu_arm64_abi_version() == DARLING_EMU_ARM64_ABI_VERSION);
	CHECK(!darling_emu_arm64_create_process(0, 0, 0));
	CHECK(!darling_emu_arm64_create_process(1, 8, 0));
	// Too small for Dynarmic's prelude and the space a reset keeps free, and too large for 32-bit displacements.
	CHECK(!darling_emu_arm64_create_process(1, DARLING_EMU_ARM64_DIRECT_MEMORY, 1024 * 1024));
	CHECK(!darling_emu_arm64_create_process(1, DARLING_EMU_ARM64_DIRECT_MEMORY, (size_t)4 << 30));

	code_flags = 0;
	test_process();
	test_single_step();
	test_debug_registers();
	code_flags = DARLING_EMU_ARM64_PRIVATE_CODE;
	test_process();
	test_single_step();
	test_debug_registers();
	test_persistent_cache();
	test_persistent_cache_partial_remap();
	test_aot_translations();
	test_aot_tagged_addresses();
	test_shared_cache_translations();
	test_shared_cache_adoption();
	test_interpreter();
	return 0;
}
