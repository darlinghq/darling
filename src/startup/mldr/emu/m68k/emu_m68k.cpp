/*
This file is part of Darling.

Copyright (C) 2026 Darling contributors

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// libdarling-m68k.so: the 68k engine of the classic Mac OS layer (emu_m68k.h), Moira behind a C interface. The 68k
// programs' instruction set, FPU included, comes from Moira (MIT, Dirk W. Hoffmann); this file connects its memory
// accesses and its ILLEGAL instruction to the guest.
//
// Moira's own heap allocations go through the operator new of emu_m68k_alloc.cpp, so anything Moira returns by value
// that owns heap memory, such as the std::string of disassemble() and version(), is created by libstdc++ with its own
// allocator and must not be used here. Nothing in the engine throws: no C++ exception crosses the C interface.

#include "emu_m68k.h"
#include "emu_m68k_jit.h"
#include "emu_m68k_test.h"
#include "emu_m68k_trace.h"
#include "emu_m68k_window.h"

#include <atomic>
#include <cerrno>
#include <csetjmp>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <time.h>
#include <unistd.h>

#include "Moira.h"
#include "emu_m68k_sane.h"

namespace
{
constexpr uint64_t kFourGiB = 1ull << 32;
constexpr uint16_t kIllegal = 0x4AFC;

uint32_t Load32(const uint8_t* p)
{
	uint32_t v;
	std::memcpy(&v, p, 4);
	return __builtin_bswap32(v);
}

uint16_t Load16(const uint8_t* p)
{
	uint16_t v;
	std::memcpy(&v, p, 2);
	return __builtin_bswap16(v);
}

void Store32(uint8_t* p, uint32_t v)
{
	v = __builtin_bswap32(v);
	std::memcpy(p, &v, 4);
}

void Store16(uint8_t* p, uint16_t v)
{
	v = __builtin_bswap16(v);
	std::memcpy(p, &v, 2);
}

// The clock of Ticks and of the time zone's age. On Darwin CLOCK_MONOTONIC counts the time the machine slept; Darling's
// TickCount (CarbonCore/OSUtils.cpp:64-71) counts Microseconds, which is mach_absolute_time (CarbonCore/Timer.cpp:36-47) and
// does not. CLOCK_UPTIME_RAW is that clock, so it is the one there.
#ifdef __APPLE__
constexpr clockid_t kTicksClock = CLOCK_UPTIME_RAW;
#else
constexpr clockid_t kTicksClock = CLOCK_MONOTONIC;
#endif

// The host's ticks of 1/60 s, in the formula of TickCount in HIToolbox's Events.cpp, and the host's seconds since 1904, UTC
uint32_t HostTicks()
{
	timespec ts;
	clock_gettime(kTicksClock, &ts);
	const uint64_t ns = static_cast<uint64_t>(ts.tv_sec) * 1000000000ull + static_cast<uint64_t>(ts.tv_nsec);
	return static_cast<uint32_t>((ns / 1000) * 60 / 1000000);
}

uint32_t MonotonicSeconds()
{
	timespec ts;
	clock_gettime(kTicksClock, &ts);
	return static_cast<uint32_t>(ts.tv_sec);
}

uint32_t HostSeconds()
{
	timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	return static_cast<uint32_t>(ts.tv_sec) + M68K_TIME_EPOCH_DELTA;
}

// Whether the access of n bytes at a, below M68K_LOWMEM_SIZE, touches a byte of the long word at `at`
bool Touches(uint32_t a, size_t n, uint32_t at)
{
	return a < at + 4 && a + n > at;
}

// The fault guard of a run: where the signal handler goes back to, and what it saw. One per m68k_run, on its stack.
//
// On Darwin (arm64) sigsetjmp does not record whether the thread is on its alternate signal stack. siglongjmp reads that from a word of
// the buffer (offset 0xbc, after the saved second argument of sigsetjmp) that sigsetjmp never writes, and hands it to _sigunaltstack,
// whose low bit picks "set" or "reset" of the on-alternate-stack flag (measured on macOS 26.1, build 25B78, arm64, from libsystem_platform:
// a test that passed or failed with an unrelated fprintf before it showed it). A buffer that is not zeroed first therefore leaves the
// thread "on" its alternate stack after a guest fault, or not, by what the stack held. So: zero the buffer (the jump then always says
// "not on the alternate stack"), and save the mask (1). The state is NOT saved and restored: the jump always clears it. That is right
// while the guarded code runs on the thread's normal stack, and it is the limit of this form: see m68k_bridge.h, the engine must not be
// run from a signal handler that is on the alternate stack.
struct Guard
{
	sigjmp_buf jump;
	uint64_t address;
	int signal;
	Guard* outer;
	// the host address of the guest's address 0, of the context that runs: the faults it takes are those from base + 0x10000
	// to base + 4 GiB
	uintptr_t base;
};

// Read by the signal handler, which must not allocate. On Linux the initial-exec model is a fixed offset in the thread's
// static TLS block, which a thread that never ran the engine has too. Darwin's thread-local storage is allocated lazily, on
// a thread's first access, which a handler must not do (it may call malloc): the guard is a pthread key's value there, and
// the key is created before the first handler is installed.
#ifdef __APPLE__
pthread_key_t g_guard_key;
pthread_once_t g_guard_once = PTHREAD_ONCE_INIT;
bool g_guard_key_ok;

void CreateGuardKey()
{
	g_guard_key_ok = pthread_key_create(&g_guard_key, nullptr) == 0;
}

// false when there is no key: no handler may be installed then. That the key exists before the first sigaction and that
// the handler never touches lazily allocated TLS cannot be tested: either failing is a crash that depends on timing.
bool InitGuardKey()
{
	pthread_once(&g_guard_once, CreateGuardKey);
	return g_guard_key_ok;
}

Guard* CurrentGuard()
{
	return g_guard_key_ok ? static_cast<Guard*>(pthread_getspecific(g_guard_key)) : nullptr;
}

void SetCurrentGuard(Guard* guard)
{
	pthread_setspecific(g_guard_key, guard);
}
#else
thread_local Guard* t_guard __attribute__((tls_model("initial-exec")));

bool InitGuardKey() { return true; }
Guard* CurrentGuard() { return t_guard; }
void SetCurrentGuard(Guard* guard) { t_guard = guard; }
#endif

std::mutex g_handler_lock;
unsigned g_engines;
bool g_handlers_installed;
struct sigaction g_previous[2];

struct sigaction* Previous(int sig)
{
	return &g_previous[sig == SIGBUS];
}

// A fault that is not the engine's: to the handler that was there before, or the default action
void Chain(int sig, siginfo_t* info, void* context)
{
	const struct sigaction* prev = Previous(sig);
	const bool fault = info->si_code > 0;
	if (!(prev->sa_flags & SA_SIGINFO) && (prev->sa_handler == SIG_DFL || (prev->sa_handler == SIG_IGN && fault)))
	{
		// the default action: a fault happens again when the handler returns, any other signal is sent again
		struct sigaction dfl;
		std::memset(&dfl, 0, sizeof(dfl));
		dfl.sa_handler = SIG_DFL;
		sigaction(sig, &dfl, nullptr);
		if (!fault)
			raise(sig);
		return;
	}
	if (!(prev->sa_flags & SA_SIGINFO) && prev->sa_handler == SIG_IGN)
		return;
	// the handler's own mask, and its signal unless it asked not to have it blocked, for as long as it runs
	sigset_t blocked = prev->sa_mask;
	if (!(prev->sa_flags & SA_NODEFER))
		sigaddset(&blocked, sig);
	sigprocmask(SIG_BLOCK, &blocked, nullptr);
	if (prev->sa_flags & SA_SIGINFO)
		prev->sa_sigaction(sig, info, context);
	else
		prev->sa_handler(sig);
}

// Async-signal-safe: reads the thread's guard (a thread-local, on Darwin a pthread key's value) and the signal's information,
// then jumps. Darwin gives a SIGSEGV that kill or pthread_kill sends si_code 2 and the address of the thread's last fault, so
// it could pass for a fault in the window: there the engine takes SIGBUS only, which a window without holes always gets (a
// page that is PROT_NONE, read-only or past the end of a file; SIGSEGV is for an address that is not mapped at all).
void OnFault(int sig, siginfo_t* info, void* context)
{
	Guard* guard = CurrentGuard();
	const uint64_t address = reinterpret_cast<uintptr_t>(info->si_addr);
#ifdef __APPLE__
	const bool ours = sig == SIGBUS;
#else
	const bool ours = true;
#endif
	if (ours && guard && info->si_code > 0 && address >= guard->base + M68K_LOWMEM_SIZE && address < guard->base + kFourGiB)
	{
		guard->address = address - guard->base;
		guard->signal = sig;
		siglongjmp(guard->jump, 1);
	}
	Chain(sig, info, context);
}

// The first engine takes the handlers of SIGSEGV and SIGBUS, the last gives them back unless others went on top of them
bool InstallHandlers()
{
	if (!InitGuardKey())
		return false;
	std::lock_guard<std::mutex> lock(g_handler_lock);
	if (g_engines++ == 0 && !g_handlers_installed)
	{
		struct sigaction act;
		std::memset(&act, 0, sizeof(act));
		act.sa_sigaction = OnFault;
		act.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
		sigemptyset(&act.sa_mask);
		sigaction(SIGSEGV, &act, Previous(SIGSEGV));
		sigaction(SIGBUS, &act, Previous(SIGBUS));
		g_handlers_installed = true;
	}
	return true;
}

void RemoveHandlers()
{
	std::lock_guard<std::mutex> lock(g_handler_lock);
	if (--g_engines != 0)
		return;
	for (int sig : {SIGSEGV, SIGBUS})
	{
		struct sigaction current;
		if (sigaction(sig, nullptr, &current) != 0 || !(current.sa_flags & SA_SIGINFO) || current.sa_sigaction != OnFault)
			return;
	}
	for (int sig : {SIGSEGV, SIGBUS})
		sigaction(sig, Previous(sig), nullptr);
	g_handlers_installed = false;
}
}

bool m68k_guarded_copy(void* dst, const void* src, size_t n)
{
	Guard guard;
#ifdef M68K_TEST_FILL_GUARD
	// the host test build on macOS only (CMakeLists.txt): junk that is certain to be non-zero, so that a zeroing below that is missing is always seen
	std::memset(&guard.jump, 0xFF, sizeof(guard.jump));
#endif
	guard.outer = CurrentGuard();
	guard.base = 0;  // the JIT reads guest code as host addresses, which is right at base 0 only (a context with a base has no JIT)
	// the reader of guest code that the JIT uses: a fault here leaves the signal handler by the same jump as the guards below do (see Guard)
	std::memset(&guard.jump, 0, sizeof(guard.jump));
	const bool readable = sigsetjmp(guard.jump, 1) == 0;
	if (readable)
	{
		SetCurrentGuard(&guard);
		// the handler is to see the guard while the copy runs
		std::atomic_signal_fence(std::memory_order_seq_cst);
		std::memcpy(dst, src, n);
		std::atomic_signal_fence(std::memory_order_seq_cst);
	}
	SetCurrentGuard(guard.outer);
	return readable;
}

struct m68k_ctx final : moira::Moira
{
	m68k_ctx(uintptr_t base, uint32_t lowmem, uint32_t stubs, uint32_t nstubs, uint32_t trace_flags)
		: m_base(base), m_lowmem(reinterpret_cast<uint8_t*>(base + lowmem)), m_stubs(stubs), m_nstubs(nstubs),
		  m_trace_flags(trace_flags),
		  m_trace(trace_flags & M68K_TRACE_TRAPS ? std::make_unique<m68k_trace_state>(base) : nullptr)
	{
	}

	// The context's first accesses to the block of low memory: the reset (it reads the vectors there), the time zone and its stamp. False if the block cannot be written:
	// in a window (base not 0) that is a fault the guard takes, where at base 0 it is the process's, as it always was.
	// `zone` is the zone that the caller gave, or null for the host's.
	bool Init(const int32_t* zone)
	{
		if (zone)
		{
			m_zone_fixed = true;
			m_zone = *zone;
		}
		// the reset reads the vectors at address 0, which is the block of low memory too: it is under the guard as well
		return Guarded([this] {
			reset();
			StoreZone();
		});
	}
	// Keeps the zone in the context only, never touching guest memory: the block of low memory gets it at the start of the next run
	// and in the next clock sync, both under the fault guard
	void SetZone(int32_t zone)
	{
		if (!m_zone_fixed)
			return;
		m_zone = zone;
		m_zone_dirty = true;
	}
	// Runs f with the fault guard of this context's window armed, in a window; false if it took a fault. f does only plain loads and
	// stores of the guest's memory (a fault skips the rest of it, without unwinding).
	template <class F> bool Guarded(F f, uint32_t* fault_address = nullptr) const
	{
		if (m_base == 0)
		{
			f();
			return true;
		}
		Guard guard;
#ifdef M68K_TEST_FILL_GUARD
		// the host test build on macOS only (CMakeLists.txt): a buffer of junk that is certain to be non-zero, so that a zeroing below that is missing is always seen
		std::memset(&guard.jump, 0xFF, sizeof(guard.jump));
#endif
		guard.outer = CurrentGuard();
		guard.base = m_base;
		guard.address = 0;
		guard.signal = 0;
		std::memset(&guard.jump, 0, sizeof(guard.jump));
		// 1 and the zeroed buffer: the mask is restored and the jump clears the "on the alternate stack" flag that the handler set (with 0
		// macOS keeps SS_ONSTACK set after the handler's jump out, and later handlers run on the normal stack); see Guard
		if (sigsetjmp(guard.jump, 1) == 0)
		{
			SetCurrentGuard(&guard);
			f();
			SetCurrentGuard(guard.outer);
			return true;
		}
		SetCurrentGuard(guard.outer);
		if (fault_address)
			*fault_address = static_cast<uint32_t>(guard.address);
		return false;
	}
	bool ClockSync() const
	{
		return Guarded([this] {
			StoreZone();
			StoreTicks();
			StoreTime();
		});
	}

	uint32_t Run(uint32_t regs_addr, uint32_t budget);
	uint32_t Instructions() const { return m_instructions; }
	// MOVE to SR of a compiled block; false when the next instruction is the interpreter's
	bool MoveToSr(uint16_t value)
	{
		setSR(value);
		if (MayRunCompiled())
			return true;
		m_jit->Stop();
		return false;
	}
	// The only place that makes a JIT. The 68000 and the 68010 always interpret, and so does a traced program, and so does a
	// context with a window (m_base other than 0), whatever DARLING_M68K_JIT says: compiled code reads and writes guest
	// memory at the bare guest address (emu_m68k_jit_emit.h, emu_m68k_jit.cpp), which is the host's only at base 0.
	void CreateJit()
	{
		if (m_base)
		{
			const char* env = std::getenv("DARLING_M68K_JIT");
			static std::atomic_flag told = ATOMIC_FLAG_INIT;
			if (env && env[0] && std::strcmp(env, "0") && !told.test_and_set())
				std::fprintf(stderr, "libdarling-m68k: DARLING_M68K_JIT=%s is ignored: a context with a guest window runs on the interpreter\n", env);
			return;
		}
		if (!m_trace)
			m_jit = M68kJit::Create(this, &reg, m_lowmem);
	}
	const M68kJit* Jit() const { return m_jit.get(); }
	uint32_t FaultAddress() const { return m_fault_address; }
	uint32_t TraceFlags() const { return m_trace_flags; }
	m68k_trace_state* Trace() const { return m_trace.get(); }

	// The block's Ticks and Time bytes hold the current values
	void StoreTicks() const { Store32(m_lowmem + M68K_LM_TICKS, HostTicks() + Load32(m_lowmem + M68K_LM_TICKS_OFFSET)); }
	void StoreTime() const { Store32(m_lowmem + M68K_LM_TIME, LocalSeconds() + Load32(m_lowmem + M68K_LM_TIME_OFFSET)); }
	void StoreZone() const
	{
		// a window's caller that gave the zone (m68k_create_window_zone) is never asked the C library: localtime_r binds a special
		// reply port of the thread on macOS
		if (m_zone_fixed)
		{
			Store32(m_lowmem + M68K_LM_TIME_ZONE, static_cast<uint32_t>(m_zone));
			Store32(m_lowmem + M68K_LM_TIME_ZONE_STAMP, MonotonicSeconds());
			m_zone_dirty = false;
			return;
		}
#ifdef M68K_BRIDGED_BUILD
		// the build that a host executable links (M68K_BRIDGED_DEFS in CMakeLists.txt) has no such fallback at all: no context is
		// made without a zone, and the C library is never asked on a guest's thread
		return;
#else
		const time_t now = time(nullptr);
		tm local;
		Store32(m_lowmem + M68K_LM_TIME_ZONE, static_cast<uint32_t>(localtime_r(&now, &local) ? local.tm_gmtoff : 0));
		Store32(m_lowmem + M68K_LM_TIME_ZONE_STAMP, MonotonicSeconds());
#endif
	}
	// the host's seconds since 1904 in the local time zone, which is read again when it is old
	uint32_t LocalSeconds() const
	{
		if (MonotonicSeconds() - Load32(m_lowmem + M68K_LM_TIME_ZONE_STAMP) >= M68K_TIME_ZONE_MAX_AGE)
			StoreZone();
		return HostSeconds() + Load32(m_lowmem + M68K_LM_TIME_ZONE);
	}

	// The mask of the CPU's address bits: 24 bits on the 68000 and the 68010, 32 on the later models, unless the guest runs
	// with 24-bit addressing (m68k_set_address_bits), where the 68020 and later mask their addresses to 24 bits as well
	uint32_t Mask() const { return m_mask24 ? 0x00FFFFFFu : getAddrMask(); }

	// The guest address a to its host address: the window's base plus a, which is a itself for the base 0 of m68k_create. The
	// addresses below 0x10000 are the block of low memory.
	uint8_t* Host(uint32_t a) const
	{
		return a < M68K_LOWMEM_SIZE ? m_lowmem + a : reinterpret_cast<uint8_t*>(m_base + a);
	}

	// An access that crosses the end of the low-memory block, or wraps around the CPU's address space, goes byte by byte:
	// the address of each byte is masked to 24 or 32 bits, so the byte after 0xFFFFFFFF (or 0x00FFFFFF on 24-bit models)
	// lands at 0, in the low-memory block, as on the CPU.
	static bool Split(uint32_t a, size_t n, uint32_t mask)
	{
		return (a < M68K_LOWMEM_SIZE && a + n > M68K_LOWMEM_SIZE) || a > mask - (n - 1);
	}

	bool IsExceptionVectorFetch(uint32_t a, size_t n) const
	{
		if (!m_in_exception)
			return false;
		const uint32_t mask = Mask();
		const uint32_t vbr = getModel() == moira::CPUModel::M68000 ? 0u : (getVBR() & ~1u);
		const uint32_t vec_addr = (vbr + 4u * m_exception_vector) & mask;
		for (size_t i = 0; i < n; i++)
		{
			if ((((a + static_cast<uint32_t>(i)) - vec_addr) & mask) >= 4u)
				return false;
		}
		return true;
	}

	template <typename T> T Read(uint32_t a) const
	{
		m_access = sizeof(T);
		const uint32_t mask = Mask();
		a &= mask;
		if (a < M68K_LOWMEM_SIZE)
		{
			if (m_trace && m_loaded && !m_event && !IsExceptionVectorFetch(a, sizeof(T))
				&& !m_trace->IsKnownLowmem(a, sizeof(T)))
				m_trace->RecordLowmemRead(a, static_cast<uint8_t>(sizeof(T)), getPC0() & mask);
			if (Touches(a, sizeof(T), M68K_LM_TICKS))
				StoreTicks();
			else if (Touches(a, sizeof(T), M68K_LM_TIME))
				StoreTime();
		}
		if (!Split(a, sizeof(T), mask))
		{
			T v;
			std::memcpy(&v, Host(a), sizeof(T));
			if constexpr (sizeof(T) == 2)
				return __builtin_bswap16(v);
			else if constexpr (sizeof(T) == 4)
				return __builtin_bswap32(v);
			return v;
		}
		T v = 0;
		for (size_t i = 0; i < sizeof(T); i++)
			v = static_cast<T>(v << 8 | *Host((a + static_cast<uint32_t>(i)) & mask));
		return v;
	}

	template <typename T> void Write(uint32_t a, T v) const
	{
		m_access = sizeof(T) | M68K_FAULT_WRITE;
		a &= Mask();
		if (a >= M68K_LOWMEM_SIZE)
			return Poke<T>(a, v);
		// the bytes of Ticks or Time that are not written keep the current value, and the offset makes the new one the
		// current one
		const bool ticks = Touches(a, sizeof(T), M68K_LM_TICKS);
		const bool time = !ticks && Touches(a, sizeof(T), M68K_LM_TIME);
		if (ticks)
			StoreTicks();
		else if (time)
			StoreTime();
		Poke<T>(a, v);
		if (ticks)
			Store32(m_lowmem + M68K_LM_TICKS_OFFSET, Load32(m_lowmem + M68K_LM_TICKS) - HostTicks());
		else if (time)
			Store32(m_lowmem + M68K_LM_TIME_OFFSET, Load32(m_lowmem + M68K_LM_TIME) - LocalSeconds());
	}

	template <typename T> void Poke(uint32_t a, T v) const
	{
		const uint32_t mask = Mask();
		if (!Split(a, sizeof(T), mask))
		{
			if constexpr (sizeof(T) == 2)
				v = __builtin_bswap16(v);
			else if constexpr (sizeof(T) == 4)
				v = __builtin_bswap32(v);
			std::memcpy(Host(a), &v, sizeof(T));
			return;
		}
		for (size_t i = sizeof(T); i-- > 0; v = static_cast<T>(v >> 8))
			*Host((a + static_cast<uint32_t>(i)) & mask) = static_cast<uint8_t>(v);
	}

	uint8_t read8(uint32_t a) const override { return Read<uint8_t>(a); }
	uint16_t read16(uint32_t a) const override { return Read<uint16_t>(a); }
	uint32_t read32(uint32_t a) const override { return Read<uint32_t>(a); }
	void write8(uint32_t a, uint8_t v) const override { Write<uint8_t>(a, v); }
	void write16(uint32_t a, uint16_t v) const override { Write<uint16_t>(a, v); }
	void write32(uint32_t a, uint32_t v) const override { Write<uint32_t>(a, v); }

	// The memory has a 32-bit port: Moira makes one access of a long word instead of two words
	uint8_t dsack(uint32_t) const override { return moira::DSACK_32; }

	// The reset sequence reads the initial stack pointer and pc from address 0; the guest's low memory is not set up
	// yet, and its contents are not the engine's reset vector. Both are 0 and the first fetch is from the block.
	uint16_t read16OnReset(uint32_t) const override { return 0; }

	// An ILLEGAL instruction in the stubs ends the run (unless served engine-natively, like the SANE packages);
	// any other goes to the guest's vector 4. Moira goes on at the pc it is given and fetches two words
	// from there, so that is address 0, the low-memory block: the words after the last stub may be unmapped.
	// The registers get the address after the ILLEGAL word instead (Store).
	bool handleIllegal(uint16_t opcode, uint32_t& pc) override
	{
		const uint32_t at = getPC0() & Mask();
		if (opcode != kIllegal || at < m_stubs || at - m_stubs >= 2 * m_nstubs)
			return false;
		const uint32_t stub = (at - m_stubs) / 2;
		if (stub != 0 && HandleSane(stub, pc))
			return true;
		m_event = stub == 0 ? M68K_EVENT(M68K_EVENT_RETURN, 0) : M68K_EVENT(M68K_EVENT_NATIVE, stub);
		m_after_stub = pc;
		pc = 0;
		return true;
	}

	void willExecute(moira::M68kException exc, moira::u16 vector) override
	{
		if (!m_trace)
			return;
		m_in_exception = true;
		m_exception_vector = vector;
		if (exc == moira::M68kException::LINEA)
			m_trace->RecordTrap(getIRD());
	}

	void didJumpToVector(int, moira::u32) override { m_in_exception = false; }
	void didExecute(moira::M68kException, moira::u16) override { m_in_exception = false; }

	// 24 or 32 address bits. The 68000 and the 68010 have 24 and no more.
	bool SetAddressBits(uint32_t bits)
	{
		if (bits != 24 && bits != 32)
			return false;
		const bool narrow = getModel() == moira::CPUModel::M68000 || getModel() == moira::CPUModel::M68010;
		if (narrow && bits != 24)
			return false;
		// the blocks were compiled with the addresses that the old mask gave
		if (m_jit && m_mask24 != (bits == 24))
			m_jit->Flush();
		m_mask24 = bits == 24;
		return true;
	}
	bool SetStub(uint32_t stub, uint32_t kind)
	{
		if (stub == 0 || stub >= m_nstubs)
			return false;
		uint32_t* const slots[] = { &m_pack4_stub, &m_pack5_stub, &m_pack7_stub, &m_halt_stub };
		for (uint32_t* slot : slots)
			if (*slot == stub)
				*slot = 0;
		if (kind == M68K_STUB_NONE)
			return true;
		if (kind == M68K_STUB_PACK4)
			m_pack4_stub = stub;
		else if (kind == M68K_STUB_PACK5)
			m_pack5_stub = stub;
		else if (kind == M68K_STUB_PACK7)
			m_pack7_stub = stub;
		else if (kind == M68K_STUB_SANE_HALT)
			m_halt_stub = stub;
		else
			return false;
		return true;
	}

private:
	static uint8_t IoRead8(void* c, uint32_t a) { return static_cast<const m68k_ctx*>(c)->read8(a); }
	static uint16_t IoRead16(void* c, uint32_t a) { return static_cast<const m68k_ctx*>(c)->read16(a); }
	static uint32_t IoRead32(void* c, uint32_t a) { return static_cast<const m68k_ctx*>(c)->read32(a); }
	static void IoWrite8(void* c, uint32_t a, uint8_t v) { static_cast<const m68k_ctx*>(c)->write8(a, v); }
	static void IoWrite16(void* c, uint32_t a, uint16_t v) { static_cast<const m68k_ctx*>(c)->write16(a, v); }
	static void IoWrite32(void* c, uint32_t a, uint32_t v) { static_cast<const m68k_ctx*>(c)->write32(a, v); }

	// The SANE packages and the return of their halt handlers, served inside the engine (m68k_set_stub)
	bool HandleSane(uint32_t stub, uint32_t& pc)
	{
		bool (*serve)(const M68kSaneIO&, uint32_t&, uint32_t&, uint8_t&, uint32_t&);
		if (stub == m_pack4_stub)
			serve = m68k_sane_pack4;
		else if (stub == m_pack5_stub)
			serve = m68k_sane_pack5;
		else if (stub == m_pack7_stub)
			serve = m68k_sane_pack7;
		else if (stub == m_halt_stub)
			serve = m68k_sane_halt_return;
		else
			return false;
		const M68kSaneIO io { IoRead8, IoRead16, IoRead32, IoWrite8, IoWrite16, IoWrite32, this,
			m_halt_stub != 0 ? m_stubs + 2 * m_halt_stub : 0 };
		uint32_t next_pc = pc;
		uint32_t sp = getSP();
		uint8_t ccr = getCCR();
		uint32_t d0 = getD(0);
		if (!serve(io, next_pc, sp, ccr, d0))
			return false;
		setSP(sp);
		setCCR(ccr);
		setD(0, d0);
		pc = next_pc;
		return true;
	}

	// jump() with a note of where to: when Moira throws inside it (the MMU cannot translate the first fetch), reg.pc is left at the target,
	// which getPC() reports two bytes short (Moira.cpp jump(): reg.pc = addr, then the prefetch throws before pc0 is set), so the halt
	// path below puts the pc that was jumped to. An exception from anywhere else (Step(): the trace exception) keeps the pc it has.
	void JumpTo(uint32_t pc)
	{
		// jump() clears bit 0 of its target for every core (no address error for an odd one), so the pc that a halt reports does too
		m_jump_to = pc & ~1u;
		m_jumping = true;
		jump(pc);
		m_jumping = false;
	}

	// The interpreter goes on at pc, after compiled code: the registers there are those a fault of the jump reports
	void Resume(uint32_t pc)
	{
		reg.pc = pc + 2;
		reg.pc0 = pc;
		m_saved = reg;
		m_fpu_saved = false;   // a fault in jump() runs nothing again, and must not bring back the FPU of an instruction before
		JumpTo(pc);
	}

	// One instruction on the interpreter
	void Step()
	{
		m_in_exception = false;
		m_saved = reg;
		// and the FPU, for the opcodes of line F only (compiled code never changes it)
		m_fpu_saved = queue.ird >> 12 == 0xF;
		if (m_fpu_saved)
			m_saved_fpu = fpu;
		execute();
		m_left--;
	}

	// Nothing asks for the interpreter's attention: no trace, STOP, MMU or debugger state
	bool MayRunCompiled() const { return !(flags & ~moira::State::CHECK_IRQ) && !reg.sr.t0; }

	// A compiled block at the next instruction
	bool RunCompiled()
	{
		uint32_t next;
		if (!m_jit || !MayRunCompiled()
			|| !m_jit->Run(reg.pc0, getIRD(), getIRC(), Mask(), m_left, next))
			return false;
		Resume(next);
		return true;
	}

	void Load(const uint8_t* r);
	void Store(uint8_t* r) const;
	bool HasFpu() const { return hasFPU(); }

	// the host address of the guest's address 0 (m68k_create_window), and the block of low memory in it
	const uintptr_t m_base;
	uint8_t* const m_lowmem;
	const uint32_t m_stubs;
	const uint32_t m_nstubs;
	const uint32_t m_trace_flags;
	std::unique_ptr<m68k_trace_state> m_trace;
	mutable bool m_in_exception = false;
	mutable uint16_t m_exception_vector = 0;
	uint32_t m_pack4_stub = 0;
	uint32_t m_pack5_stub = 0;
	uint32_t m_pack7_stub = 0;
	uint32_t m_halt_stub = 0;
	uint32_t m_event = 0;
	// the size of the last access that the memory hooks served, and whether it was a write: what a fault reports
	mutable uint32_t m_access = 0;
	uint32_t m_fault_address = 0;
	// what each run took of its budget, interpreted or compiled (m68k_instructions)
	uint32_t m_instructions = 0;
	// m_saved is valid
	bool m_loaded = false;
	// 24-bit addressing on a model that has 32 address bits (m68k_set_address_bits)
	bool m_mask24 = false;
	bool m_zone_fixed = false;
	int32_t m_zone = 0;
	mutable bool m_zone_dirty = false;
	bool m_jumping = false;
	uint32_t m_jump_to = 0;
	// the registers before the instruction that runs now, for a fault
	moira::Registers m_saved {};
	// and the FPU before it, if its opcode is of line F. No other one changes the FPU, except for an RTE on a 68030 that
	// completes the bus fault of an FPU instruction (a guest that uses the MMU): what a fault in it leaves is not undone
	moira::FPU m_saved_fpu {};
	bool m_fpu_saved = false;
	// the address after the ILLEGAL word of the stub that ended the run
	uint32_t m_after_stub = 0;
	// the instructions that the run's budget still allows; a member, as a fault's siglongjmp has to find it
	uint64_t m_left = 0;
	std::unique_ptr<M68kJit> m_jit;
};

uint32_t m68k_jit::ReadGuest(void* engine, uint32_t a, uint32_t size)
{
	const auto* ctx = static_cast<const m68k_ctx*>(engine);
	if (size == 1)
		return ctx->Read<uint8_t>(a);
	if (size == 2)
		return ctx->Read<uint16_t>(a);
	return ctx->Read<uint32_t>(a);
}

// The interpreter makes two words of a long word that is not aligned: a fault leaves the same bytes written
void m68k_jit::WriteGuest(void* engine, uint32_t a, uint32_t v, uint32_t size)
{
	const auto* ctx = static_cast<const m68k_ctx*>(engine);
	if (size == 1)
		return ctx->Write<uint8_t>(a, static_cast<uint8_t>(v));
	if (size == 2)
		return ctx->Write<uint16_t>(a, static_cast<uint16_t>(v));
	if (!(a & 3))
		return ctx->Write<uint32_t>(a, v);
	ctx->Write<uint16_t>(a, static_cast<uint16_t>(v >> 16));
	ctx->Write<uint16_t>(a + 2, static_cast<uint16_t>(v));
}

uint32_t m68k_jit::SetSr(void* engine, uint32_t value)
{
	return static_cast<m68k_ctx*>(engine)->MoveToSr(static_cast<uint16_t>(value));
}

void m68k_ctx::Load(const uint8_t* r)
{
	for (int i = 0; i < 8; i++)
	{
		setD(i, Load32(r + 4 * i));
		setA(i, Load32(r + 32 + 4 * i));
	}
	// the mode first: it switches the stack pointer in use. a7 then sets the one in use, usp and ssp the other one
	setSR(Load16(r + 68));
	setUSP(Load32(r + 72));
	setISP(Load32(r + 76));
	setSP(Load32(r + 60));
	setVBR(Load32(r + 80));
	if (HasFpu())
	{
		for (int i = 0; i < 8; i++)
			fpu.fpr[i] = moira::MFloat80::fromBits(Load16(r + 84 + 12 * i), (static_cast<uint64_t>(Load32(r + 88 + 12 * i)) << 32)
				| Load32(r + 92 + 12 * i));
		fpu.setFPCR(Load32(r + 180));
		fpu.setFPSR(Load32(r + 184));
		fpu.setFPIAR(Load32(r + 188));
	}
	// new registers end a STOP, a loop mode, a double bus fault and a trace exception that the last instruction of the
	// previous run left pending: it belongs to the old registers
	flags &= ~(moira::State::HALTED | moira::State::STOPPED | moira::State::LOOPING | moira::State::TRACE_EXC);
	const uint16_t pending = Load16(r + 70);
	// so does an FPU exception that waits for the next FPU instruction. A vector that Moira never leaves pending is none: 48
	// (BSUN) is taken at once
	const uint16_t vector = pending >> 8;
	fpu.pendingTrap = HasFpu() && vector >= 49 && vector <= 54 ? vector : 0;
	if (!(pending & (M68K_PENDING_STOP | M68K_PENDING_TRACE | M68K_PENDING_HALTED)))
		return JumpTo(Load32(r + 64));
	// but an earlier run left it in the block. The instruction at pc does not run next, so it is not fetched: a stopped 68000
	// has not fetched it either, and it may be unmapped
	setPC(Load32(r + 64) & ~1u);
	setPC0(getPC());
	if (pending & M68K_PENDING_STOP)
		flags |= moira::State::STOPPED;
	if (pending & M68K_PENDING_TRACE)
	{
		flags |= moira::State::TRACE_EXC;
		reg.prev_pc0 = Load32(r + 192);
	}
	if (pending & M68K_PENDING_HALTED)
		flags |= moira::State::HALTED;
}

void m68k_ctx::Store(uint8_t* r) const
{
	for (int i = 0; i < 8; i++)
	{
		Store32(r + 4 * i, getD(i));
		Store32(r + 32 + 4 * i, getA(i));
	}
	// at an instruction boundary getPC() is the address of the next instruction; after a fault the registers are the saved
	// ones, from before the instruction
	Store32(r + 64, M68K_EVENT_KIND(m_event) == M68K_EVENT_NATIVE || M68K_EVENT_KIND(m_event) == M68K_EVENT_RETURN
		? m_after_stub : getPC());
	Store16(r + 68, getSR());
	// what the next run of the block takes up. An FPU exception waits for the next FPU instruction, however long the program
	// is served in between, so every event stores it (0 without an FPU), and a halted CPU stays so. The rest is due at once, and
	// only a POLL ends a run between two instructions with nothing to serve. The trace exception is the flag's, not T1's: the
	// instruction may have changed T1, and T0 traces a change of flow
	uint16_t pending = fpu.pendingTrap << 8;
	if (isHalted())
		pending |= M68K_PENDING_HALTED;
	if (M68K_EVENT_KIND(m_event) == M68K_EVENT_POLL)
	{
		if (isStopped())
			pending |= M68K_PENDING_STOP;
		if (flags & moira::State::TRACE_EXC)
		{
			pending |= M68K_PENDING_TRACE;
			Store32(r + 192, getPrevPC0());
		}
	}
	Store16(r + 70, pending);
	Store32(r + 72, getUSP());
	Store32(r + 76, getISP());
	Store32(r + 80, getVBR());
	if (HasFpu())
	{
		for (int i = 0; i < 8; i++)
		{
			const moira::MFloat80& f = fpu.fpr[i];
			Store16(r + 84 + 12 * i, f.signExp());
			Store16(r + 86 + 12 * i, 0);
			Store32(r + 88 + 12 * i, static_cast<uint32_t>(f.mantissa() >> 32));
			Store32(r + 92 + 12 * i, static_cast<uint32_t>(f.mantissa()));
		}
		Store32(r + 180, fpu.getFPCR());
		Store32(r + 184, fpu.getFPSR());
		Store32(r + 188, fpu.getFPIAR());
	}
}

// The guard is armed from the load of the registers on (the first instruction is fetched there). A fault ends the run at
// the instruction, with the registers it had before it (Moira's integer registers and SR, and the FPU with the exception that was
// pending, which the instruction may have taken or raised. The FPU is 200 bytes or so, so it is saved only for the opcodes of
// line F, see m_saved_fpu);
// one while the registers load leaves the block as it was. The registers are stored after that guard is off, under another one
// in a window (base not 0); at base 0 the block has to be writable.
//
// Latent: siglongjmp skips the end of any catch block between here and the fault. Moira runs processException inside
// a catch handler (Moira.cpp:305-313, e.g. an FPU IllegalInstruction), and the memory hooks run in it when it stacks the
// exception frame: a fault there leaves the caught exception undestroyed (a small leak, nothing else).
uint32_t m68k_ctx::Run(uint32_t regs_addr, uint32_t budget)
{
	// a block that ends past 4 GiB would fault outside the range the guard takes
	if (static_cast<uint64_t>(regs_addr) + sizeof(struct m68k_regs) > kFourGiB)
	{
		m_fault_address = regs_addr;
		return m_event = M68K_EVENT(M68K_EVENT_FAULT, 4);
	}
	uint8_t* const r = Host(regs_addr);
	m_event = 0;
	m_loaded = false;
	m_fpu_saved = false;
	m_in_exception = false;
	m_jumping = false;
	if (m_trace)
	{
		m_trace->has_run = true;
		m_trace->dumped = false;
	}
	// the first access is the load of the register block, a read of a long word
	m_access = 4;
	// no budget is one that no run uses up
	m_left = budget ? budget : UINT64_MAX;
	const uint64_t allowed = m_left;
	uint32_t pc;
	bool chained;
	Guard guard;
#ifdef M68K_TEST_FILL_GUARD
	// the host test build on macOS only (CMakeLists.txt): a buffer of junk that is certain to be non-zero, so that a zeroing below that is missing is always seen
	std::memset(&guard.jump, 0xFF, sizeof(guard.jump));
#endif
	guard.outer = CurrentGuard();
	guard.base = m_base;
	// Moira throws moira::BusError (a failed MMU translation of the 68030 or 68040) and moira::AddressError, and catches them in
	// execute() except in two places (the trace exception, outside every try block, and the jump to pc in Load): there they would
	// cross this extern "C" function and end the process. The CPU is halted, as after any double bus fault: the run ends with POLL
	// and M68K_PENDING_HALTED, the registers as they are. Only these two types are caught: any other exception (std::bad_alloc, say)
	// leaves m68k_run as before and ends the process, and is not taken for a halted CPU.
	const auto halt = [this] {
		if (m_jumping)
			setPC(m_jump_to);
		m_jumping = false;
		flags |= moira::State::HALTED;
		m_loaded = true;
		m_event = M68K_EVENT(M68K_EVENT_POLL, 0);
	};
	try
	{
		std::memset(&guard.jump, 0, sizeof(guard.jump));
		if (sigsetjmp(guard.jump, 1) == 0)
		{
			SetCurrentGuard(&guard);
			Load(r);
			// the zone that a m68k_set_time_zone left is stored before the run counts as loaded: a fault here (the block of low memory is
			// read-only, say) is a write of 4 bytes and must leave the caller's block as it is, and with m_loaded set the fault path would
			// restore m_saved of the run before and Store() would write that into it. Load() only reads the block.
			if (m_zone_dirty)
			{
				m_access = 4 | M68K_FAULT_WRITE;
				StoreZone();
			}
			m_loaded = true;
		}
		else if (m_jit && m_jit->DroppedBlock(m_left, pc, chained))
		{
			// the loop goes on as if there had been no block, behind the blocks that ran before it
			if (chained)
				Resume(pc);
		}
		else if (m_jit && m_jit->Faulted(m_left, pc))
		{
			// the interpreter runs the instruction again, and reports its fault; a compiled block would only fault again
			Resume(pc);
			Step();
		}
		else
		{
			m_in_exception = false;
			if (m_loaded)
			{
				reg = m_saved;
				if (m_fpu_saved)
					fpu = m_saved_fpu;
			}
			m_fault_address = static_cast<uint32_t>(guard.address);
#ifdef __APPLE__
			// never marked as a bus error: Darwin raises SIGBUS for an inaccessible page and for one past the end of a file alike
			m_event = M68K_EVENT(M68K_EVENT_FAULT, m_access);
#else
			m_event = M68K_EVENT(M68K_EVENT_FAULT, m_access | (guard.signal == SIGBUS ? M68K_FAULT_BUS : 0));
#endif
		}
		while (!m_event)
		{
			if (!m_left)
				m_event = M68K_EVENT(M68K_EVENT_POLL, 0);
			// a halted CPU runs nothing, whatever the budget: without this a run with no budget never ends, and one with a budget
			// idles through all of it (a halted CPU is never compiled: MayRunCompiled)
			else if (isHalted())
				m_event = M68K_EVENT(M68K_EVENT_POLL, 0);
			// a trace exception that is due after the STOP ends the stopped state: execute() takes it
			else if (isStopped() && !(flags & moira::State::TRACE_EXC))
				m_event = M68K_EVENT(M68K_EVENT_HALT, 1);
			else if (!RunCompiled())
				Step();
		}
	}
	catch (const moira::BusError&)
	{
		halt();
	}
	catch (const moira::AddressError&)
	{
		halt();
	}
	SetCurrentGuard(guard.outer);
	m_instructions += static_cast<uint32_t>(allowed - m_left);
	// the registers are stored under a guard of their own (in a window): a block that cannot be written, because the host took the
	// page away or made it read-only, is a FAULT event for a write of 4 bytes, with the block partly stored
	uint32_t store_fault = 0;
	if (m_loaded && !Guarded([&] { Store(r); }, &store_fault))
	{
		m_fault_address = store_fault;
		m_event = M68K_EVENT(M68K_EVENT_FAULT, 4 | M68K_FAULT_WRITE);
	}
	if (m_trace)
		m_trace->DumpIfDue();
	return m_event;
}

extern "C"
{
__attribute__((visibility("default"))) m68k_ctx* m68k_create(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs)
{
#ifdef M68K_BRIDGED_BUILD
	(void) model, (void) lowmem, (void) stubs, (void) nstubs;
	std::fprintf(stderr, "libdarling-m68k: this build makes no context without a time zone (m68k_create_window_zone)\n");
	return nullptr;
#endif
	// the host's low 4 GiB and the page after it, which nothing maps
	return m68k_create_window(model, 0, kFourGiB + static_cast<uint64_t>(sysconf(_SC_PAGESIZE)), lowmem, stubs, nstubs);
}

static m68k_ctx* CreateWindow(uint32_t model, uint64_t base, uint64_t size, uint32_t lowmem, uint32_t stubs, uint32_t nstubs,
	const int32_t* zone)
{
	moira::CPUModel cpu;
	moira::CPModel fpu = moira::CPModel::NONE;
	switch (model)
	{
		case M68K_MODEL_68000: cpu = moira::CPUModel::M68000; break;
		case M68K_MODEL_68010: cpu = moira::CPUModel::M68010; break;
		case M68K_MODEL_68020: cpu = moira::CPUModel::M68020; fpu = moira::CPModel::M68881; break;
		case M68K_MODEL_68030: cpu = moira::CPUModel::M68030; fpu = moira::CPModel::M68882; break;
		case M68K_MODEL_68LC040: cpu = moira::CPUModel::M68LC040; break;
		case M68K_MODEL_68040: cpu = moira::CPUModel::M68040; break;
		default:
			std::fprintf(stderr, "libdarling-m68k: unknown CPU model %u\n", model);
			return nullptr;
	}
	// the window is whole host pages, with the 4 GiB of the guest's addresses and a page after them that is PROT_NONE like the
	// rest: an access that the engine did not wrap would land there. Nothing in it is a hole (the caller keeps unused pages
	// PROT_NONE), so a fault is always in a mapping.
	const uint64_t page = static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
	if (base & (page - 1) || base > UINT64_MAX - size || size < kFourGiB + page || base + size > UINTPTR_MAX)
	{
		std::fprintf(stderr, "libdarling-m68k: bad window at 0x%llx of 0x%llx bytes\n", static_cast<unsigned long long>(base),
			static_cast<unsigned long long>(size));
		return nullptr;
	}
	// the 68000 and 68010 have 24-bit addresses: the stubs must be where their instruction fetches find them
	const uint64_t limit = model <= M68K_MODEL_68010 ? 1ull << 24 : kFourGiB;
	if (lowmem < M68K_LOWMEM_SIZE || (lowmem & 3) || static_cast<uint64_t>(lowmem) + M68K_LOWMEM_SIZE > kFourGiB
		|| stubs < M68K_LOWMEM_SIZE || (stubs & 1) || nstubs == 0 || static_cast<uint64_t>(stubs) + 2ull * nstubs > limit)
	{
		std::fprintf(stderr, "libdarling-m68k: bad low memory at 0x%x or stub page at 0x%x with %u stubs\n", lowmem, stubs, nstubs);
		return nullptr;
	}

	auto* ctx = new m68k_ctx(static_cast<uintptr_t>(base), lowmem, stubs, nstubs, m68k_parse_trace_env());
	ctx->setModel(cpu);
	ctx->setCPModel(fpu);
	// the handlers come first: the context's first stores to the block of low memory are under the guard of a window
	if (!InstallHandlers())
	{
		std::fprintf(stderr, "libdarling-m68k: cannot create the thread key of the fault guard\n");
		delete ctx;
		return nullptr;
	}
	if (!ctx->Init(zone))
	{
		std::fprintf(stderr, "libdarling-m68k: the block of low memory at 0x%x cannot be written\n", lowmem);
		delete ctx;
		RemoveHandlers();
		return nullptr;
	}
	if (model >= M68K_MODEL_68020)
		ctx->CreateJit();
	return ctx;
}

__attribute__((visibility("default"))) m68k_ctx* m68k_create_window(uint32_t model, uint64_t base, uint64_t size, uint32_t lowmem,
	uint32_t stubs, uint32_t nstubs)
{
#ifdef M68K_BRIDGED_BUILD
	// a zone is the caller's to give here (m68k_create_window_zone): the time zone is not looked up by the engine
	(void) model, (void) base, (void) size, (void) lowmem, (void) stubs, (void) nstubs;
	std::fprintf(stderr, "libdarling-m68k: this build makes no context without a time zone (m68k_create_window_zone)\n");
	return nullptr;
#else
	return CreateWindow(model, base, size, lowmem, stubs, nstubs, nullptr);
#endif
}

__attribute__((visibility("default"))) m68k_ctx* m68k_create_window_zone(uint32_t model, uint64_t base, uint64_t size, uint32_t lowmem,
	uint32_t stubs, uint32_t nstubs, int32_t zone_seconds)
{
	return CreateWindow(model, base, size, lowmem, stubs, nstubs, &zone_seconds);
}

__attribute__((visibility("default"))) void m68k_set_time_zone(m68k_ctx* ctx, int32_t zone_seconds)
{
	if (ctx)
		ctx->SetZone(zone_seconds);
}

__attribute__((visibility("default"))) uint32_t m68k_run(m68k_ctx* ctx, uint32_t regs, uint32_t budget)
{
	return ctx->Run(regs, budget);
}

__attribute__((visibility("default"))) uint32_t m68k_instructions(const m68k_ctx* ctx)
{
	return ctx->Instructions();
}

__attribute__((visibility("default"))) void m68k_destroy(m68k_ctx* ctx)
{
	if (!ctx)
		return;
	if (ctx->Trace() && ctx->Trace()->has_run && !ctx->Trace()->dumped)
		ctx->Trace()->Dump();
	delete ctx;
	RemoveHandlers();
}

__attribute__((visibility("default"))) uint32_t m68k_jit_stats(const m68k_ctx* ctx, uint64_t* blocks, uint64_t* instructions)
{
	if (!ctx->Jit())
		return 0;
	ctx->Jit()->Stats(*blocks, *instructions);
	return 1;
}

__attribute__((visibility("default"))) uint64_t m68k_jit_links(const m68k_ctx* ctx)
{
	return ctx->Jit() ? ctx->Jit()->Links() : 0;
}

__attribute__((visibility("default"))) uint32_t m68k_fault_address(const m68k_ctx* ctx)
{
	return ctx->FaultAddress();
}

__attribute__((visibility("default"))) void m68k_clock_sync(const m68k_ctx* ctx)
{
	ctx->ClockSync();
}

__attribute__((visibility("default"))) uint32_t m68k_clock_sync_w(const m68k_ctx* ctx)
{
	return ctx && ctx->ClockSync() ? 0U : 1U;
}

__attribute__((visibility("default"))) uint32_t m68k_trace_enabled(const m68k_ctx* ctx)
{
	return ctx ? ctx->TraceFlags() : m68k_parse_trace_env();
}

__attribute__((visibility("default"))) void m68k_trace_set_lowmem_map(m68k_ctx* ctx, uint32_t bitmap_addr, uint32_t bitmap_bytes)
{
	if (ctx && ctx->Trace())
		ctx->Trace()->SetLowmemMap(bitmap_addr, bitmap_bytes);
}

__attribute__((visibility("default"))) void m68k_trace_set_traps(m68k_ctx* ctx, uint32_t entries_addr, uint32_t count)
{
	if (ctx && ctx->Trace())
		ctx->Trace()->SetTraps(entries_addr, count);
}

// The tables are read under the guard in a window, the names that the descriptors point to included. A fault ends the call with 1,
// with the tables as the reads that did not fault left them (what the call had allocated so far is not given back).
__attribute__((visibility("default"))) uint32_t m68k_trace_set_lowmem_map_w(m68k_ctx* ctx, uint32_t bitmap_addr, uint32_t bitmap_bytes)
{
	if (!ctx || !ctx->Trace())
		return 0;
	return ctx->Guarded([&] { ctx->Trace()->SetLowmemMap(bitmap_addr, bitmap_bytes); }) ? 0U : 1U;
}

__attribute__((visibility("default"))) uint32_t m68k_trace_set_traps_w(m68k_ctx* ctx, uint32_t entries_addr, uint32_t count)
{
	if (!ctx || !ctx->Trace())
		return 0;
	return ctx->Guarded([&] { ctx->Trace()->SetTraps(entries_addr, count); }) ? 0U : 1U;
}

__attribute__((visibility("default"))) void m68k_trace_dump(m68k_ctx* ctx)
{
	if (ctx && ctx->Trace())
		ctx->Trace()->Dump();
}

__attribute__((visibility("default"))) uint32_t m68k_set_address_bits(m68k_ctx* ctx, uint32_t bits)
{
	return ctx && ctx->SetAddressBits(bits) ? 1U : 0U;
}

__attribute__((visibility("default"))) uint32_t m68k_set_stub(m68k_ctx* ctx, uint32_t stub, uint32_t kind)
{
	return ctx && ctx->SetStub(stub, kind) ? 1U : 0U;
}
}
