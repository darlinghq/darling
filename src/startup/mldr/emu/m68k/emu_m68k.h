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

#ifndef _MLDR_EMU_M68K_H_
#define _MLDR_EMU_M68K_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The 68k engine of the classic Mac OS layer (libdarling-m68k.so): Moira, a 68000 to 68040 interpreter, behind a C
// interface. The guest's memory is the low 4 GiB of the process (a guest address is the host address; emu_m68k_window.h has
// the engine for hosts that cannot map there, where it is a window of the host's address space), big-endian, with
// one exception: the addresses below 0x10000, which Linux does not let a process map, go to a 64 KiB block of the
// low-memory globals at guest address `lowmem` (m68k_create).
//
// The engine never calls guest code. m68k_run runs 68k code until it reaches an event, and the caller serves it and calls
// m68k_run again, with the same registers or with another block (a nested run).

// The CPU models of m68k_create. The 68020 and the 68030 come with an FPU (68881, 68882); the 68LC040 has none, the
// 68040 its own.
#define M68K_MODEL_68000 0U
#define M68K_MODEL_68010 1U
#define M68K_MODEL_68020 2U
#define M68K_MODEL_68030 3U
#define M68K_MODEL_68LC040 4U
#define M68K_MODEL_68040 5U

// The size of the block of low-memory globals
#define M68K_LOWMEM_SIZE 0x10000U

// The clock. Ticks (0x16A, a long word, 1/60 s since startup; Inside Macintosh: Operating System Utilities, TickCount)
// and Time (0x20C, a long word, seconds since 1 January 1904, in the local time zone as Inside Macintosh defines it) are
// not stored: a read of any byte of either, by the 68k code or through m68k_clock_sync, makes the block hold the current
// value first. They come from the host's clocks and an offset each, in the private tail of the block (big-endian):
//   Ticks = (uint32_t) (CLOCK_MONOTONIC in ns / 1000 * 60 / 1000000) + the long word at M68K_LM_TICKS_OFFSET
//   Time  = (uint32_t) (CLOCK_REALTIME in s + M68K_TIME_EPOCH_DELTA + the signed long word at M68K_LM_TIME_ZONE)
//           + the long word at M68K_LM_TIME_OFFSET
// all modulo 2^32. With the offsets 0, which a zeroed block has, Ticks is what TickCount of Darling's HIToolbox returns
// and Time is what GetDateTime returns (DateTimeUtils.cpp adds tm_gmtoff). The sources, at the revisions that Darling
// pins: TickCount (HIToolbox Events.cpp) counts clock_gettime_nsec_np(CLOCK_UPTIME_RAW) in the formula above; libc
// (59f99371) gen/clock_gettime.c:117-118,131 turns CLOCK_UPTIME_RAW into mach_absolute_time() * numer / denom; xnu
// (a3aa243f) darling/src/libsystem_kernel/emulation/src/other/mach/lkm.c:210-213 has mach_absolute_time() =
// darling_ns_to_mach(darling_monotonic_ns()), and darling_monotonic_ns() is CLOCK_MONOTONIC in nanoseconds (lkm.c:196-205);
// the timebase is chosen for the guest's architecture, 125/3 for arm64 and 1/1 elsewhere (emulation/include/xnu_syscall/
// mach/impl/mach_time.h:13-19), and a PowerPC guest's is 1/1. So it is CLOCK_MONOTONIC in nanoseconds, unrounded.
// On Darwin, where TickCount's CLOCK_UPTIME_RAW is mach_absolute_time and does not count the time the machine sleeps (which
// CLOCK_MONOTONIC does), the engine uses CLOCK_UPTIME_RAW in the formula above, so Ticks is TickCount there too.
// The zone is tm_gmtoff, read when the engine is created and by m68k_clock_sync, and again by a read or write of Time
// when it is older than M68K_TIME_ZONE_MAX_AGE seconds (on the clock of Ticks, CLOCK_UPTIME_RAW on Darwin, CLOCK_MONOTONIC elsewhere, stamped at M68K_LM_TIME_ZONE_STAMP), so that a
// change of daylight saving time gets through. Never in the signal handler.
// A write by the 68k code to any byte of Ticks or Time takes the current value, replaces those bytes and sets the
// offset so that the clock goes on from the result, so `Ticks := 0` and a clock set by the program work, and a write of
// another size (a byte, a word, an odd address that overlaps only some bytes) changes only the bytes it covers. A long
// word written as two words is two writes, not atomic.
// The PowerPC side sets the clock the same way, with no call: it writes the offsets, so that its value is the wanted one
// at that moment (offset = wanted - the formula without the offset).
#define M68K_LM_TICKS 0x16AU
#define M68K_LM_TIME 0x20CU
// The block's last 256 bytes, M68K_LM_PRIVATE to the end, belong to the engine; no Multiversal global is above 0x2000.
// 0xFF00 is reserved.
#define M68K_LM_PRIVATE 0xFF00U
#define M68K_LM_TICKS_OFFSET 0xFF04U
#define M68K_LM_TIME_OFFSET 0xFF08U
#define M68K_LM_TIME_ZONE 0xFF0CU
#define M68K_LM_TIME_ZONE_STAMP 0xFF10U
#define M68K_TIME_ZONE_MAX_AGE 60U
// the seconds from 1 January 1904 to 1 January 1970
#define M68K_TIME_EPOCH_DELTA 2082844800U

// The registers of a 68k thread, in guest memory in big-endian byte order, as m68k_run loads and stores them. The
// block is at an address of 4-byte alignment, above M68K_LOWMEM_SIZE.
//
// `pending` is what a run left for the next run of the same block. M68K_PENDING_STOP and M68K_PENDING_TRACE belong to pc and
// are the last instruction's of a run that ended with POLL: every other event stores 0 in them, and a trace exception that is
// pending there is dropped. A caller that runs the block from another pc after a POLL clears these two. M68K_PENDING_FPU
// belongs to the program's FPU, like fpsr: every event stores it, and a caller that goes on with the program, from whatever pc,
// leaves it. M68K_PENDING_HALTED is the CPU's, and every event stores it too. A caller that starts another program, or copies a
// block to start a nested run from it, stores 0 in the whole of `pending`: that starts fresh, and the block that was copied
// keeps what is its own.
struct m68k_regs {
	uint32_t d[8];
	// a[7] is the active stack pointer. On a load it overrides the one of usp and ssp that sr makes the active one; the
	// other one is the inactive stack pointer. On a store usp and ssp are both the stack pointers of their modes.
	uint32_t a[8];
	// the address of the next instruction
	uint32_t pc;
	uint16_t sr;
	// M68K_PENDING_* bits; a load ignores the others
	uint16_t pending;
	// ssp is the interrupt stack pointer; the master stack pointer of the 68020 and later models is not carried, so the
	// M bit of sr must be clear
	uint32_t usp;
	uint32_t ssp;
	uint32_t vbr;
	// fp0 to fp7 in the 96-bit extended format of the memory: the sign and the exponent in the first 16 bits, 16 zero
	// bits, then the 64-bit mantissa with its integer bit. Models without an FPU leave them and the registers below as
	// they are.
	uint8_t fp[8][12];
	uint32_t fpcr;
	uint32_t fpsr;
	uint32_t fpiar;
	// the address of the instruction that the pending trace exception is for, which the 68020 and later models stack. Read and
	// written only with M68K_PENDING_TRACE.
	uint32_t trace_address;
};

// The CPU executed STOP: the next run ends with HALT, before any instruction, unless a trace exception is pending too
#define M68K_PENDING_STOP 1U
// The next run begins with the guest's trace exception, which ends the stopped state
#define M68K_PENDING_TRACE 2U
// The vector (49 to 54) of an FPU exception that an instruction raised while fpcr enabled it, 0 for none. It is taken as
// a pre-instruction exception, with the pc and sr of that moment, when the next FPU instruction starts, whichever it is but
// FSAVE and FRESTORE, which discard it. A load ignores every other value, and on a model without an FPU all of them.
// That is what Moira does. The hardware differs (M68000 Family Programmer's Reference Manual): on a 68881 a move of a control
// register and FMOVEM do not report the exception, FSAVE saves it in a BUSY frame, or on a 68040 an UNIMP or BUSY one, and
// FRESTORE of that frame brings it back. Two things that Moira's FSAVE saves are not in the block, but the context's: whether
// the frame is a NULL one, and the 68040's frame of an unimplemented instruction.
#define M68K_PENDING_FPU 0xff00U
// A double bus fault halted the CPU (a guest can cause one with the MMU of a 68030, 68LC040 or 68040 only). Nothing runs until a
// reset: each run of the block ends with POLL at once, whatever its budget, with the same registers and this bit. Clearing the bit is
// not a reset: the instruction at pc, the one that faulted, runs again. Other blocks of the context run still, with the MMU as the
// halted program left it: its registers are the context's.
// Two more ways to get there are caught too, because Moira's exception for them (moira::BusError, moira::AddressError) would cross
// this extern "C" interface and end the process: the trace exception that is taken after an instruction when the MMU cannot translate
// its frame, and the first fetch of a run, at pc, when the MMU cannot translate that (a program in user mode, with a translation
// that covers only the supervisor's). In both the run ends with POLL and this bit, the registers as they are; a fetch of pc
// that the host refuses, not the MMU, is a FAULT event as before.
#define M68K_PENDING_HALTED 4U

#ifdef __cplusplus
#define M68K_STATIC_ASSERT(c) static_assert(c, #c)
#else
#define M68K_STATIC_ASSERT(c) _Static_assert(c, #c)
#endif
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, a) == 32);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, pc) == 64);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, sr) == 68);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, pending) == 70);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, usp) == 72);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, ssp) == 76);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, vbr) == 80);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, fp) == 84);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, fpcr) == 180);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, fpiar) == 188);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, trace_address) == 192);
M68K_STATIC_ASSERT(sizeof(struct m68k_regs) == 196);

// What m68k_run returns: the kind in the top byte, an argument in the low 24 bits
#define M68K_EVENT(kind, arg) (((uint32_t) (kind) << 24) | ((arg) & 0xffffffU))
#define M68K_EVENT_KIND(event) ((event) >> 24)
#define M68K_EVENT_ARG(event) ((event) & 0xffffffU)

// The ILLEGAL instruction (0x4AFC) at the stub with the number n, 1 <= n < nstubs: a native routine of the caller's
// is to run. The registers are those at the instruction; pc is the one after it. The arguments of the routine are on
// the 68k stack.
#define M68K_EVENT_NATIVE 1U
// The ILLEGAL instruction at stub 0: the end of a nested run
#define M68K_EVENT_RETURN 2U
// The instruction budget of m68k_run is used up. A STOP or a trace exception that the last instruction left behind is in
// `pending` of the block, for the next run. So is the halted state (M68K_PENDING_HALTED), which no later run ends.
#define M68K_EVENT_POLL 3U
// The CPU executed STOP, and nothing can wake it: there is nothing to run until the caller changes the registers. The
// argument is 1 (other values are reserved). A STOP that began with T1 set is no HALT: the guest's trace exception
// follows it.
#define M68K_EVENT_HALT 4U
// A host fault in a memory access of the guest ended the run: an address that is not mapped, or not readable or writable
// (a SIGSEGV or SIGBUS of the host). The argument is the size of the access (1, 2 or 4) with M68K_FAULT_WRITE for a
// write and M68K_FAULT_BUS for a SIGBUS; the address is m68k_fault_address. The registers are those from before the
// instruction that faulted, which an instruction that stored to memory may have partly carried out: all of D0 to D7,
// A0 to A7 and SR as they were, and pc its address, so the caller can report where it happened, or repair the cause
// (map the page) and run again. The floating-point registers, FPCR, FPSR, FPIAR and M68K_PENDING_FPU are those from before the
// instruction too: an FPU exception whose frame could not be written is taken by the next run. A pc that is not mapped is a
// fault of the run's first fetch, or of the fetch that the jump to it makes: the former leaves the block as it was. A run that
// starts stopped, halted or with a trace exception pending does not fetch at pc first, so an unmapped pc is no fault until the
// CPU goes on there. An unreadable register block leaves the block as it was too, with a fault of size 4 at its address (an unwritable one is the caller's:
// the registers are stored after the guard is off, and a fault there kills the process).
// A fault while a trace exception is taken, in writing its frame say, drops it, whether the traced instruction was in this run or
// a POLL left the exception pending: neither bit is in `pending` and pc is the next instruction. A run after the repair goes on
// there, without the exception, and without the STOP if the traced instruction was one.
#define M68K_EVENT_FAULT 5U
#define M68K_FAULT_WRITE 0x100U
// M68K_FAULT_BUS is set on Linux only. Darwin raises SIGBUS for an inaccessible page, a read-only page and a page past the end
// of a file alike (SIGSEGV only for an address that is not mapped), so a SIGBUS there says nothing about the cause and the
// engine never sets the flag: a fault on Darwin is FAULT with the size and direction, and the address.
#define M68K_FAULT_BUS 0x200U

typedef struct m68k_ctx m68k_ctx;

// Creates an engine for CPU model `model` (M68K_MODEL_*), or returns NULL, after a message on stderr, for an unknown
// model or an address that does not fit.
// - `lowmem` is the address of the M68K_LOWMEM_SIZE bytes (at least M68K_LOWMEM_SIZE itself, 4-byte aligned, the whole
//   block below 4 GiB) that stand for the guest addresses below M68K_LOWMEM_SIZE. The engine reads the clock's offsets there
//   and sets the time zone while it is created.
// - The last 256 bytes of the block are the engine's (M68K_LM_PRIVATE), where the clock keeps its state (see M68K_LM_TICKS).
// - The stub page: the nstubs 16-bit words at `stubs` (even, at least M68K_LOWMEM_SIZE, the page below 4 GiB, and below
//   16 MiB for the 68000 and the 68010, whose addresses have 24 bits) are the entries of native routines. The caller
//   fills them with ILLEGAL; stub 0 is the RETURN stub and stub n the one of native routine n. Fetching the instruction
//   of the last stub reads the word after it; the engine reads nothing beyond that.
// The engine's own memory, Moira's included, is above 4 GiB, where no guest address reaches.
//
// The first engine installs a SIGSEGV and a SIGBUS handler (SA_SIGINFO | SA_ONSTACK | SA_NODEFER) and the last one to be
// destroyed takes it away again, if it is still the handler. The handler is the engine's only while m68k_run executes
// 68k code on the signalled thread, for a fault that the kernel raised at an address from M68K_LOWMEM_SIZE to 4 GiB
// (below it no guest access goes: the block of low memory stands in, so a fault there is a bug of the engine's): it ends
// that run with M68K_EVENT_FAULT. Everything else, a fault outside a run, in another thread, below 0x10000 or above 4 GiB, a signal sent by kill, goes
// to the handler that was installed when the engine was created, which is called as the kernel would call it (with its
// mask); where that is the default action the signal kills the process as without the engine. Handlers installed after
// the engine are first in line and must pass faults that are not theirs to the engine's, in turn the handlers installed
// before it (mldr's own, such as the i386 backend's). The PowerPC backend's handler (libdarling-ppc installs one when
// it first runs a PowerPC program) must be installed before the engine's, or else pass the faults that are not its own
// on to the handler that was there before it: the engine's handler does not see a fault that one in front of it takes.
m68k_ctx* m68k_create(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs);

// Loads the registers at guest address `regs` (a struct m68k_regs), runs until an event, stores the registers back and
// returns the event. A `budget` other than 0 ends the run with POLL after that many instructions (an exception counts
// as one); 0 is no budget. The CPU starts in the mode sr says: classic Mac OS ran its programs in supervisor mode.
// A register block that does not end at or below 4 GiB (`regs` + sizeof(struct m68k_regs) above 0x100000000) is not run: the
// result is FAULT, size 4, at `regs`, without touching anything.
//
// An ILLEGAL instruction outside the stubs, and every other exception, is the guest's: it goes through the guest's vector
// table (vbr, at the guest's low memory with vbr 0).
uint32_t m68k_run(m68k_ctx* ctx, uint32_t regs, uint32_t budget);

// How many instructions all runs of this context have executed, counted as the budget counts them, modulo 2^32: the
// difference between two calls is how much guest code ran in between
uint32_t m68k_instructions(const m68k_ctx* ctx);

// Frees the context. The pointer is dead afterwards: using it again (a run, m68k_fault_address) is undefined, as for any
// freed pointer in C. Across the host-library bridge a PowerPC program's handle for the context is dead too: the bridge
// does not refuse it.
void m68k_destroy(m68k_ctx* ctx);

// After M68K_EVENT_FAULT, until the next run of the context: the address of the byte that faulted
uint32_t m68k_fault_address(const m68k_ctx* ctx);

// Makes the block of low memory hold the current Ticks and Time, for the code that reads it by address (the accessors of
// the PowerPC side, LMGetTicks and the like). The 68k code needs no call: its reads of the two are served the same way.
void m68k_clock_sync(const m68k_ctx* ctx);

// Sets how many bits of an address the CPU uses: 24, as classic Mac OS ran 68k programs that were not 32-bit clean (the
// high byte of an address, where such programs keep flags, is ignored), or 32. The 68000 and the 68010 have 24 and no
// more; the 68020 and later start with 32. Call it before the first m68k_run. Returns 1 on success, or 0 if ctx is NULL,
// bits is neither 24 nor 32, or a 68000 or 68010 is asked for 32.
uint32_t m68k_set_address_bits(m68k_ctx* ctx, uint32_t bits);

// Engine-native stub kinds for m68k_set_stub.
#define M68K_STUB_NONE 0U
// SANE Pack4 (_FP68K, 0xA9EB): served inside the engine on Moira's portable extended FPU environment.
#define M68K_STUB_PACK4 4U
// SANE Elems68K (_Pack5, 0xA9EC) and DecStr68K (_Pack7, 0xA9EE).
#define M68K_STUB_PACK5 5U
#define M68K_STUB_PACK7 7U
// The address that a SANE halt handler returns to (Apple Numerics Manual, chapter 23): a stub that no program reaches by itself, such
// as the stub of a reset vector. The halt frame that the packages build holds its address.
#define M68K_STUB_SANE_HALT 8U

// Binds stub `stub` (1 <= stub < nstubs) to an engine-native handler (M68K_STUB_*).
// Returns 1 on success, or 0 if ctx is NULL, stub is out of range, or kind is unknown.
uint32_t m68k_set_stub(m68k_ctx* ctx, uint32_t stub, uint32_t kind);


// Runtime trap and low-memory tracing (DARLING_M68K_TRACE=traps). Disabled with zero allocations when unset.
// Output goes to DARLING_M68K_TRACE_OUT if set and non-empty, otherwise stderr.
#define M68K_TRACE_TRAPS 1U

// Trap classification statuses for m68k_trace_set_traps (unknown/todo/absent sort before classic/darling).
#define M68K_TRACE_STATUS_UNKNOWN 0U
#define M68K_TRACE_STATUS_TODO    1U
#define M68K_TRACE_STATUS_ABSENT  2U
#define M68K_TRACE_STATUS_CLASSIC 3U
#define M68K_TRACE_STATUS_DARLING 4U

#define M68K_TRACE_TRAP_SLOT  0U
#define M68K_TRACE_TRAP_EXACT 1U
// Big-endian descriptor in guest memory: uint16_t word (0), uint8_t status (2), uint8_t flags (3), uint32_t name_addr (4).
#define M68K_TRACE_TRAP_SIZE  8U
// The most descriptors the engine keeps; a table of more is refused (the engine prints a message and keeps the old table)
#define M68K_TRACE_MAX_TRAPS  16384U

// Returns M68K_TRACE_* flags active on ctx, or parsed from DARLING_M68K_TRACE when ctx is NULL.
uint32_t m68k_trace_enabled(const m68k_ctx* ctx);

// Registers a M68K_LOWMEM_SIZE / 8 byte bitmap at guest address `bitmap_addr` where bit (a & 7) of byte (a >> 3) marks
// byte address `a` as a known low-memory global or dispatch-table byte. No-op when tracing is disabled.
void m68k_trace_set_lowmem_map(m68k_ctx* ctx, uint32_t bitmap_addr, uint32_t bitmap_bytes);

// Registers `count` big-endian M68K_TRACE_TRAP_SIZE-byte trap descriptors at guest address `entries_addr`.
// Copies names and statuses immediately. No-op when tracing is disabled.
void m68k_trace_set_traps(m68k_ctx* ctx, uint32_t entries_addr, uint32_t count);

// Emits accumulated trap counts (unimplemented/not-yet-done first) and unlisted low-memory read hits.
// m68k_destroy also calls this if runs occurred since the last dump.
void m68k_trace_dump(m68k_ctx* ctx);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_M68K_H_
