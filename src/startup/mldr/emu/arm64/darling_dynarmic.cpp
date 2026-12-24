/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_backend.h"

#include <cstdlib>
#include <algorithm>
#include <array>
#include <ctime>
#include <mutex>
#include <new>
#include <optional>
#include <pthread.h>
#include <vector>

#include <dynarmic/interface/A64/a64.h>
#include <dynarmic/interface/exclusive_monitor.h>

namespace A64 = Dynarmic::A64;

namespace {

constexpr uint32_t counter_frequency = 1000000000;
constexpr size_t instruction_cache_line = 64;
constexpr auto interrupt_halt = Dynarmic::HaltReason::UserDefined2;

void invalidate_all(darling_emu_arm64_process* process, uint64_t address, size_t size, bool everything);

class Callbacks final : public A64::UserCallbacks {
public:
	explicit Callbacks(const darling_emu_arm64_memory& callbacks) : memory(callbacks) {}

	// The guest-maintained TPIDRRO_EL0 word, if the loader gave one (darling_emu_arm64_memory.tpidrro_address).
	uint64_t* external_tpidrro() const { return reinterpret_cast<uint64_t*>(memory.tpidrro_address); }

	uint64_t read_tpidrro()
	{
		uint64_t value = 0;
		if (!external_tpidrro())
			return tpidrro;
		memory.read(memory.context, memory.tpidrro_address, &value, sizeof(value), false);
		return value;
	}

	A64::Jit* jit = nullptr;
	darling_emu_arm64_process* process = nullptr;
	std::optional<darling_emu_arm64_exit> event;
	uint64_t tpidr = 0;
	uint64_t tpidrro = 0;

	std::optional<uint32_t> MemoryReadCode(uint64_t address) override
	{
		uint32_t instruction;
		if (memory.read(memory.context, address, &instruction, sizeof(instruction), true))
			return instruction;
		return std::nullopt;
	}

	uint8_t MemoryRead8(uint64_t addr) override { return read<uint8_t>(addr); }
	uint16_t MemoryRead16(uint64_t addr) override { return read<uint16_t>(addr); }
	uint32_t MemoryRead32(uint64_t addr) override { return read<uint32_t>(addr); }
	uint64_t MemoryRead64(uint64_t addr) override { return read<uint64_t>(addr); }
	A64::Vector MemoryRead128(uint64_t addr) override { return read<A64::Vector>(addr); }

	void MemoryWrite8(uint64_t addr, uint8_t value) override { write(addr, value); }
	void MemoryWrite16(uint64_t addr, uint16_t value) override { write(addr, value); }
	void MemoryWrite32(uint64_t addr, uint32_t value) override { write(addr, value); }
	void MemoryWrite64(uint64_t addr, uint64_t value) override { write(addr, value); }
	void MemoryWrite128(uint64_t addr, A64::Vector value) override { write(addr, value); }

	bool MemoryWriteExclusive8(uint64_t addr, uint8_t value, uint8_t expected) override
	{
		return exchange(addr, value, expected);
	}
	bool MemoryWriteExclusive16(uint64_t addr, uint16_t value, uint16_t expected) override
	{
		return exchange(addr, value, expected);
	}
	bool MemoryWriteExclusive32(uint64_t addr, uint32_t value, uint32_t expected) override
	{
		return exchange(addr, value, expected);
	}
	bool MemoryWriteExclusive64(uint64_t addr, uint64_t value, uint64_t expected) override
	{
		return exchange(addr, value, expected);
	}
	bool MemoryWriteExclusive128(uint64_t addr, A64::Vector value, A64::Vector expected) override
	{
		return exchange(addr, value, expected);
	}

	A64::AtomicCompareExchangeResult MemoryAtomicCompareExchange(
		uint64_t address, size_t size, void* expected, const void* desired) override
	{
		using Result = A64::AtomicCompareExchangeResult;
		if (event)
			return Result::Abort;
		switch (memory.compare_exchange(memory.context, address, expected, desired, size)) {
		case DARLING_EMU_ARM64_EXCHANGED:
			return Result::Exchanged;
		case DARLING_EMU_ARM64_MISMATCH:
			return Result::Mismatch;
		case DARLING_EMU_ARM64_EXCHANGE_FAULT:
			stop(DARLING_EMU_ARM64_WRITE_FAULT, address, 0, Dynarmic::HaltReason::MemoryAbort);
			return Result::Abort;
		}
		std::abort();
	}

	void CallSVC(uint32_t immediate) override
	{
		stop(DARLING_EMU_ARM64_SVC, jit->GetPC() - 4, immediate);
	}

	void ExceptionRaised(uint64_t pc, A64::Exception exception) override
	{
		switch (exception) {
		case A64::Exception::NoExecuteFault:
			stop(DARLING_EMU_ARM64_FETCH_FAULT, pc);
			break;
		case A64::Exception::Breakpoint:
			stop(DARLING_EMU_ARM64_BREAKPOINT, pc);
			break;
		default:
			stop(DARLING_EMU_ARM64_ILLEGAL, pc);
			break;
		}
	}

	void InterpreterFallback(uint64_t pc, size_t) override
	{
		stop(DARLING_EMU_ARM64_ILLEGAL, pc);
	}

	void InstructionCacheOperationRaised(A64::InstructionCacheOperation op, uint64_t address) override
	{
		// Instruction cache maintenance is broadcast to every core (inner shareable): code one thread rewrites
		// and invalidates is new for all threads after they synchronize with it.
		if (op == A64::InstructionCacheOperation::InvalidateByVAToPoU)
			invalidate_all(process, address & ~(instruction_cache_line - 1), instruction_cache_line, false);
		else
			invalidate_all(process, 0, 0, true);
	}

	void AddTicks(uint64_t) override {}
	uint64_t GetTicksRemaining() override { return 0; }

	uint64_t GetCNTPCT() override
	{
		timespec ts{};
		clock_gettime(CLOCK_MONOTONIC, &ts);
		return static_cast<uint64_t>(ts.tv_sec) * counter_frequency + ts.tv_nsec;
	}

private:
	darling_emu_arm64_memory memory;

	void stop(darling_emu_arm64_stop reason, uint64_t address, uint32_t immediate = 0,
		Dynarmic::HaltReason halt = Dynarmic::HaltReason::UserDefined1)
	{
		if (!event)
			event = darling_emu_arm64_exit{reason, immediate, address};
		jit->HaltExecution(halt);
	}

	template<typename T>
	T read(uint64_t address)
	{
		T data{};
		if (!event && !memory.read(memory.context, address, &data, sizeof(T), false))
			stop(DARLING_EMU_ARM64_READ_FAULT, address, 0, Dynarmic::HaltReason::MemoryAbort);
		return data;
	}

	template<typename T>
	void write(uint64_t address, const T& data)
	{
		if (!event && !memory.write(memory.context, address, &data, sizeof(T)))
			stop(DARLING_EMU_ARM64_WRITE_FAULT, address, 0, Dynarmic::HaltReason::MemoryAbort);
	}

	template<typename T>
	bool exchange(uint64_t address, const T& data, T expected)
	{
		return MemoryAtomicCompareExchange(address, sizeof(T), &expected, &data) ==
			A64::AtomicCompareExchangeResult::Exchanged;
	}
};

A64::UserConfig config_for(Callbacks& callbacks, Dynarmic::ExclusiveMonitor& monitor, size_t cpu_id, uint32_t flags)
{
	A64::UserConfig config{};
	config.callbacks = &callbacks;
	config.global_monitor = &monitor;
	config.processor_id = cpu_id;
	config.tpidr_el0 = &callbacks.tpidr;
	// The JIT reads TPIDRRO_EL0 from this word when the guest executes MRS, so a word the guest updates needs no
	// notification from the memory callbacks (and stores to it need not go through them).
	config.tpidrro_el0 = callbacks.external_tpidrro() ? callbacks.external_tpidrro() : &callbacks.tpidrro;
	config.cntfrq_el0 = counter_frequency;
	config.check_halt_on_memory_access = true;
	config.enable_cycle_counting = false;
	// Returns and other indirect branches continue in translated code through the return stack buffer and the fast
	// dispatch table. They check the halt word first, so a loop made only of indirect branches still stops for
	// darling_emu_arm64_interrupt (direct block links check it on backward branches).
	config.check_halt_on_indirect_branch = true;
	if (flags & DARLING_EMU_ARM64_DIRECT_MEMORY) {
		// Guest address == host address. The host checks every access (x86-64 user addresses have 47 bits; any
		// higher bit makes the address non-canonical), and a faulting access is retranslated to use the callbacks.
		config.fastmem_pointer = 0;
		config.fastmem_address_space_bits = 47;
		config.silently_mirror_fastmem = false;
		config.fastmem_unchecked = true;
		config.recompile_on_fastmem_failure = true;
		// Exclusive loads and stores go to memory directly too, under the monitor's lock: with callbacks, that lock,
		// which every exclusive access of every thread takes, was held across a VM lookup. A faulting exclusive
		// access is retranslated to use the callbacks, like a plain one.
		config.fastmem_exclusive_access = true;
		config.recompile_on_exclusive_fastmem_failure = true;
		// LSE atomics are locked host instructions on guest memory too. One the host refuses is done again through
		// the compare-exchange callback, which decides whether it faults (the guest state is exact at every memory
		// access, check_halt_on_memory_access).
		config.fastmem_atomics = true;
		config.recompile_on_atomic_fastmem_failure = true;
	}
	return config;
}

} // namespace

struct darling_emu_arm64_process {
	Dynarmic::ExclusiveMonitor monitor;
	std::vector<darling_emu_arm64*> cpus;
	std::mutex mutex;
	pthread_mutex_t run_mutex = PTHREAD_MUTEX_INITIALIZER;
	pthread_cond_t run_changed = PTHREAD_COND_INITIALIZER;
	size_t running = 0;
	bool paused = false;
	const uint32_t flags;

	darling_emu_arm64_process(size_t limit, uint32_t flags) : monitor(limit), cpus(limit), flags(flags) {}

	~darling_emu_arm64_process()
	{
		pthread_cond_destroy(&run_changed);
		pthread_mutex_destroy(&run_mutex);
	}
};

struct darling_emu_arm64 {
	darling_emu_arm64_process& process;
	const size_t id;
	Callbacks callbacks;
	A64::Jit jit;

	bool running = false;

	darling_emu_arm64(darling_emu_arm64_process& process, size_t id,
		const darling_emu_arm64_memory& memory)
		: process(process), id(id), callbacks(memory), jit(config_for(callbacks, process.monitor, id, process.flags))
	{
		callbacks.jit = &jit;
		callbacks.process = &process;
	}
};

namespace {

void invalidate_all(darling_emu_arm64_process* process, uint64_t address, size_t size, bool everything)
{
	// Each CPU drops the translations when it next leaves translated code, so this CPU's own block finishes first.
	std::lock_guard lock(process->mutex);
	for (auto* cpu : process->cpus) {
		if (!cpu)
			continue;
		if (everything)
			cpu->jit.ClearCache();
		else
			cpu->jit.InvalidateCacheRange(address, size);
	}
}

} // namespace

uint32_t darling_emu_arm64_abi_version(void)
{
	return DARLING_EMU_ARM64_ABI_VERSION;
}

darling_emu_arm64_process* darling_emu_arm64_create_process(size_t cpu_limit, uint32_t flags)
{
	if (!cpu_limit || cpu_limit > std::vector<darling_emu_arm64*>{}.max_size() ||
		(flags & ~uint32_t{DARLING_EMU_ARM64_DIRECT_MEMORY}))
		return nullptr;
	try {
		return new darling_emu_arm64_process(cpu_limit, flags);
	} catch (const std::exception&) {
		return nullptr;
	}
}

void darling_emu_arm64_destroy_process(darling_emu_arm64_process* process)
{
	delete process;
}

darling_emu_arm64* darling_emu_arm64_create(darling_emu_arm64_process* process,
	const darling_emu_arm64_memory* memory)
{
	if (!process || !memory || !memory->read || !memory->write || !memory->compare_exchange)
		return nullptr;
	std::lock_guard lock(process->mutex);
	auto slot = std::find(process->cpus.begin(), process->cpus.end(), nullptr);
	if (slot == process->cpus.end())
		return nullptr;
	try {
		*slot = new darling_emu_arm64(*process, slot - process->cpus.begin(), *memory);
		return *slot;
	} catch (const std::bad_alloc&) {
		return nullptr;
	}
}

void darling_emu_arm64_destroy(darling_emu_arm64* cpu)
{
	if (!cpu)
		return;
	auto& process = cpu->process;
	// Not under the CPU list's lock: another CPU's exclusive store holds the monitor's lock while its callback waits
	// for the VM lock, and an unmap holds the VM lock while it invalidates code, which takes the CPU list's lock.
	// The CPU's ID stays reserved until its slot is cleared below.
	process.monitor.ClearProcessor(cpu->id);
	std::lock_guard lock(process.mutex);
	process.cpus[cpu->id] = nullptr;
	delete cpu;
}

void darling_emu_arm64_interrupt(darling_emu_arm64* cpu)
{
	// On the pinned x86-64 backend HaltExecution only uses an atomic OR
	// on the CPU's halt word. The caller keeps the CPU alive.
	cpu->jit.HaltExecution(interrupt_halt);
}

void darling_emu_arm64_fork_prepare(darling_emu_arm64_process* process)
{
	std::unique_lock lock(process->mutex);
	pthread_mutex_lock(&process->run_mutex);
	process->paused = true;
	for (auto* cpu : process->cpus) {
		if (cpu && cpu->running)
			darling_emu_arm64_interrupt(cpu);
	}
	// A running CPU can enter VM callbacks. The VM's invalidation callback
	// can take the CPU-list lock, so release it before waiting for the CPUs.
	lock.unlock();
	while (process->running)
		pthread_cond_wait(&process->run_changed, &process->run_mutex);
	pthread_mutex_unlock(&process->run_mutex);
}

void darling_emu_arm64_fork_lock(darling_emu_arm64_process* process)
{
	process->mutex.lock();
	pthread_mutex_lock(&process->run_mutex);
}

void darling_emu_arm64_fork_finish(darling_emu_arm64* survivor, bool child)
{
	auto& process = survivor->process;
	process.paused = false;
	if (child) {
		// All JITs have left execution. Only the calling guest thread and
		// its CPU survive; discard the others and release their CPU IDs.
		for (auto*& cpu : process.cpus) {
			if (cpu != survivor) {
				delete cpu;
				cpu = nullptr;
			}
		}
		process.monitor.Clear();
		survivor->jit.ClearExclusiveState();
		survivor->jit.ClearHalt(interrupt_halt);
		// Host threads waiting on these locks/condition no longer exist.
		new (&process.mutex) std::mutex;
		process.run_mutex = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
		process.run_changed = (pthread_cond_t)PTHREAD_COND_INITIALIZER;
		return;
	}
	pthread_cond_broadcast(&process.run_changed);
	pthread_mutex_unlock(&process.run_mutex);
	process.mutex.unlock();
}

darling_emu_arm64_exit darling_emu_arm64_run(darling_emu_arm64* cpu, darling_emu_arm64_state* state)
{
	auto& process = cpu->process;
	pthread_mutex_lock(&process.run_mutex);
	while (process.paused)
		pthread_cond_wait(&process.run_changed, &process.run_mutex);
	cpu->running = true;
	++process.running;
	pthread_mutex_unlock(&process.run_mutex);

	auto& jit = cpu->jit;
	auto& callbacks = cpu->callbacks;
	callbacks.event.reset();
	callbacks.tpidr = state->tpidr;
	if (!callbacks.external_tpidrro())
		callbacks.tpidrro = state->tpidrro;
	jit.SetPC(state->pc);
	jit.SetSP(state->sp);
	jit.SetPstate(state->pstate);
	jit.SetFpcr(state->fpcr);
	jit.SetFpsr(state->fpsr);
	// Whole-array copies: a register at a time was most of the cost of a supervisor call's round trip.
	std::array<uint64_t, 31> registers;
	std::copy(std::begin(state->x), std::end(state->x), registers.begin());
	jit.SetRegisters(registers);
	std::array<A64::Vector, 32> vectors;
	for (size_t i = 0; i < 32; ++i)
		vectors[i] = {state->v[i][0], state->v[i][1]};
	jit.SetVectors(vectors);

	Dynarmic::HaltReason halt;
	do {
		halt = jit.Run();
	} while (!callbacks.event && !Dynarmic::Has(halt, interrupt_halt));

	jit.ClearExclusiveState();
	state->pc = jit.GetPC();
	state->sp = jit.GetSP();
	state->pstate = jit.GetPstate();
	state->fpcr = jit.GetFpcr();
	state->fpsr = jit.GetFpsr();
	state->tpidr = callbacks.tpidr;
	state->tpidrro = callbacks.read_tpidrro();
	registers = jit.GetRegisters();
	std::copy(registers.begin(), registers.end(), state->x);
	vectors = jit.GetVectors();
	for (size_t i = 0; i < 32; ++i)
		std::copy(vectors[i].begin(), vectors[i].end(), state->v[i]);
	pthread_mutex_lock(&process.run_mutex);
	cpu->running = false;
	if (--process.running == 0 && process.paused)
		pthread_cond_broadcast(&process.run_changed);
	pthread_mutex_unlock(&process.run_mutex);
	return callbacks.event.value_or(darling_emu_arm64_exit{DARLING_EMU_ARM64_INTERRUPTED, 0, state->pc});
}

void darling_emu_arm64_invalidate(darling_emu_arm64_process* process, uint64_t address, size_t size)
{
	if (!size)
		return;
	std::lock_guard lock(process->mutex);
	for (auto* cpu : process->cpus) {
		if (cpu)
			cpu->jit.InvalidateCacheRange(address, size);
	}
}
