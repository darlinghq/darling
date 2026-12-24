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
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

enum { CODE = 0x1000, DATA = 0x2000, RENDEZVOUS = 0x3000, DATA_PAIR = 0x4000 };

struct memory {
	uint32_t code[23];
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
	order.process = darling_emu_arm64_create_process(2);
	CHECK(order.process);
	order.storing = darling_emu_arm64_create(order.process, &callbacks);
	order.doomed = darling_emu_arm64_create(order.process, &callbacks);
	CHECK(order.storing && order.doomed);

	pthread_t watchdog, storer, destroyer;
	CHECK(pthread_create(&watchdog, NULL, lock_order_watchdog, NULL) == 0);
	CHECK(pthread_detach(watchdog) == 0);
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
	CHECK(order.status == 0 && order.data == 6);

	darling_emu_arm64_destroy(order.storing);
	darling_emu_arm64_destroy_process(order.process);
	CHECK(sem_destroy(&order.in_store) == 0);
	CHECK(pthread_rwlock_destroy(&order.vm) == 0);
}

int main(void)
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
		},
	};
	const struct darling_emu_arm64_memory callbacks = {&memory, read_memory, write_memory, compare_exchange};
	CHECK(darling_emu_arm64_abi_version() == DARLING_EMU_ARM64_ABI_VERSION);
	CHECK(!darling_emu_arm64_create_process(0));
	struct darling_emu_arm64_process* process = darling_emu_arm64_create_process(2);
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

	darling_emu_arm64_destroy(cpu);
	cpu = darling_emu_arm64_create(process, &callbacks);
	CHECK(cpu);
	darling_emu_arm64_destroy(cpu);
	darling_emu_arm64_destroy(second);
	darling_emu_arm64_destroy_process(process);
	return 0;
}
