/*
This file is part of Darling.

Copyright (C) 2020-2026 Lubos Dolezel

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

#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacRecordHeap.h>
#include <cstring>
#include <new>
#include <stdint.h>
#include <cstdlib>
#include <cstdio>
#include <malloc/malloc.h>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <atomic>
#include <pthread.h>

// The lock of a table. Unlike std::mutex it has no destructor: the tables are still used after the destructors of this library ran
struct TableLock
{
	pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

	void lock() { pthread_mutex_lock(&mutex); }
	void unlock() { pthread_mutex_unlock(&mutex); }
};

// The allocator of the tables of this file. A program can replace the global operator new, and may do so with NewPtr() or
// NewPtrClear(); std::allocator would then come back into the Memory Manager while it holds the lock of the table.
template <typename T>
struct TableAllocator
{
	using value_type = T;

	TableAllocator() = default;
	template <typename U>
	TableAllocator(const TableAllocator<U>&) noexcept {}

	T* allocate(size_t count)
	{
		if (count > SIZE_MAX / sizeof(T))
			throwBadAlloc();
		void* block = malloc(count * sizeof(T));
		if (!block)
			throwBadAlloc();
		return static_cast<T*>(block);
	}
	void deallocate(T* block, size_t) noexcept { free(block); }

	template <typename U>
	bool operator==(const TableAllocator<U>&) const noexcept { return true; }
	template <typename U>
	bool operator!=(const TableAllocator<U>&) const noexcept { return false; }

private:
	[[noreturn]] static void throwBadAlloc()
	{
#if defined(__EXCEPTIONS)
		throw std::bad_alloc();
#else
		abort();
#endif
	}
};

template <typename Key, typename Value>
using Table = std::unordered_map<Key, Value, std::hash<Key>, std::equal_to<Key>, TableAllocator<std::pair<const Key, Value>>>;

// A table that lives as long as the process: blocks may still be disposed of while the program exits
template <typename TableType>
static TableType* makeTable()
{
	void* storage = malloc(sizeof(TableType));
	if (!storage)
		abort();
	return ::new (storage) TableType;
}

// The allocator rounds a block up (to 16 bytes), but GetPtrSize() and
// GetHandleSize() report the size that was asked for, so the requested size of
// every block made by this file is remembered here.
static TableLock g_blockSizesMutex;
static Table<const void*, long>& blockSizes()
{
	static auto* sizes = makeTable<Table<const void*, long>>();
	return *sizes;
}

// The bytes asked for by the blocks that are in use
static long g_bytesInUse;

static void recordBlockSize(const void* p, long size)
{
	if (!p)
		return;
	std::lock_guard<TableLock> guard(g_blockSizesMutex);
	long& recorded = blockSizes()[p];
	g_bytesInUse += size - recorded;
	recorded = size;
}

// Returns whether p was a block recorded by this file
static bool forgetBlockSize(const void* p)
{
	if (!p)
		return false;
	std::lock_guard<TableLock> guard(g_blockSizesMutex);
	auto block = blockSizes().find(p);
	if (block == blockSizes().end())
		return false;
	g_bytesInUse -= block->second;
	blockSizes().erase(block);
	return true;
}

// For LaunchCFMApp, which counts a classic program's allocations against its partition. Not part of the public interface.
extern "C" long _MemoryBytesInUse(void)
{
	std::lock_guard<TableLock> guard(g_blockSizesMutex);
	return g_bytesInUse;
}

// The Memory Manager's result of the last call (MemError)
static std::atomic<short> g_memErr(0);

static OSErr setMemErr(OSErr err)
{
	g_memErr = err;
	return err;
}

#if defined(__ppc__)
// QUIRK: on PowerPC the block-move routines (BlockMove, BlockMoveData and the Uncached forms) are leaf routines that
// never touch the caller's stack frame. A PowerPC program may name its own stack frame as the destination, even the
// linkage area at its stack pointer, where the called routine would ordinarily save the link register; the program's
// copy replaces that area and the call must still return to the caller. The documented contract (Inside Macintosh:
// Memory, "Copying Blocks of Memory") only says that the blocks may overlap. Evidence: the behaviour of a PowerPC
// program that restores a saved linkage area with BlockMoveData (a lead only); black-box check by the fixture
// ppc_blockmove_linkage (no PowerPC Mac was available to confirm the original's behaviour), tier 2. Affects PowerPC only;
// the return address of i386 and x86_64 is below the stack pointer and unaffected.
// Test: ppc_blockmove_linkage (tests/ppc-coreservices/blockmove_linkage.c)
//
// A function that calls anything saves the link register in the caller's linkage area, so these are written as loops
// without a call: the MemError store is inline, the empty asm statement keeps the compiler from turning the loops back
// into a call to memmove, and the overlap rule is the one of memmove.
#define BLOCKMOVE_LEAF __attribute__((noinline))
static inline __attribute__((always_inline)) void leafMove(const void* src, void* dst, size_t count)
{
	g_memErr.store(noErr, std::memory_order_relaxed);
	const unsigned char* s = static_cast<const unsigned char*>(src);
	unsigned char* d = static_cast<unsigned char*>(dst);
	if (d == s || count == 0)
		return;
	bool words = ((reinterpret_cast<uintptr_t>(s) | reinterpret_cast<uintptr_t>(d) | count) & 3) == 0;
	if (d < s || d >= s + count)
	{
		if (words)
		{
			for (size_t i = 0; i < count; i += 4)
			{
				*reinterpret_cast<uint32_t*>(d + i) = *reinterpret_cast<const uint32_t*>(s + i);
				__asm__ volatile("" ::: "memory");
			}
		}
		else
		{
			for (size_t i = 0; i < count; i++)
			{
				d[i] = s[i];
				__asm__ volatile("" ::: "memory");
			}
		}
	}
	else if (words)
	{
		for (size_t i = count; i > 0; i -= 4)
		{
			*reinterpret_cast<uint32_t*>(d + i - 4) = *reinterpret_cast<const uint32_t*>(s + i - 4);
			__asm__ volatile("" ::: "memory");
		}
	}
	else
	{
		for (size_t i = count; i > 0; i--)
		{
			d[i - 1] = s[i - 1];
			__asm__ volatile("" ::: "memory");
		}
	}
}
#else
#define BLOCKMOVE_LEAF
static inline void leafMove(const void* src, void* dst, size_t count)
{
	setMemErr(noErr);
	memmove(dst, src, count);
}
#endif

// QUIRK: a byteCount that is negative as a Size (high bit set) copies nothing, like 0, and MemError stays noErr.
// Not documented (the book says only that 0 does nothing). Evidence: black-box observation on macOS 10.14.4 (i386, tier 2),
// BlockMove(src, dst, -1) and (-2147483647) left the destination alone; a 68k list definition of a third-party program
// computes the length of an empty cell as 0 - 1 and passes it, and works.
// Test: tests/src/memory_manager_blockmove_negative.c
static inline __attribute__((always_inline)) void moveBlock(const void* src, void* dst, size_t count)
{
	leafMove(src, dst, count <= (size_t) (SIZE_MAX >> 1) ? count : 0);
}

BLOCKMOVE_LEAF void BlockMove(const void* src, void* dst, size_t count)
{
	moveBlock(src, dst, count);
}

BLOCKMOVE_LEAF void BlockMoveData(const void* src, void* dst, size_t count)
{
	moveBlock(src, dst, count);
}

BLOCKMOVE_LEAF void BlockMoveUncached(const void* src, void* dst, size_t count)
{
	moveBlock(src, dst, count);
}

BLOCKMOVE_LEAF void BlockMoveDataUncached(const void* src, void* dst, size_t count)
{
	moveBlock(src, dst, count);
}

void BlockZero(void* dst, size_t count)
{
	memset(dst, 0, count);
}

void BlockZeroUncached(void* dst, size_t count)
{
	memset(dst, 0, count);
}

// What the Memory Manager keeps about a handle: its attribute flags (the locked and the resource bit;
// the purgeable bit is not kept, see HPurge) and which block it owns, for RecoverHandle.
enum
{
	kHandleLockedBit = 0x80,
	kHandleResourceBit = 0x20
};

static TableLock g_handlesMutex;
static Table<Handle, uint8_t>& handleFlags()
{
	static auto* h = makeTable<Table<Handle, uint8_t>>();
	return *h;
}
static Table<const void*, Handle>& blockOwners()
{
	static auto* h = makeTable<Table<const void*, Handle>>();
	return *h;
}

// Makes the handle's master pointer point at a new block (or none)
static void setHandleBlock(Handle h, Ptr block)
{
	std::lock_guard<TableLock> guard(g_handlesMutex);
	if (*h)
		blockOwners().erase(*h);
	*h = block;
	if (block)
		blockOwners()[block] = h;
	handleFlags().emplace(h, 0);
}

static Handle makeHandle(Ptr block)
{
	Handle h = (Handle) malloc(sizeof(*h));
	if (!h)
		return nullptr;
	*h = nullptr;
	setHandleBlock(h, block);
	return h;
}

Ptr NewPtr(long len)
{
	if (len < 0)
	{
		setMemErr(memSCErr);
		return nullptr;
	}
	Ptr p = (Ptr) malloc(len ? len : 1);
	recordBlockSize(p, len);
	setMemErr(p ? noErr : memFullErr);
	return p;
}

// The system heap zone variants (Inside Macintosh: Memory, "Allocating blocks in the system heap zone"): there is one heap, so a block in
// the system zone is a block of the heap
Ptr NewPtrSys(long len)
{
	return NewPtr(len);
}

Handle NewHandleSys(long size)
{
	return NewHandle(size);
}

Ptr NewPtrClear(long len)
{
	if (len < 0)
	{
		setMemErr(memSCErr);
		return nullptr;
	}
	Ptr p = (Ptr) calloc(1, len ? len : 1);
	recordBlockSize(p, len);
	setMemErr(p ? noErr : memFullErr);
	return p;
}

// A pointer that is not a block of this heap (an address inside a block, a block that was disposed of already, a wild address) is not
// released: the call leaves the heap as it is and sets memWZErr, the result code the Memory Manager documents for operating on
// a block that is not in use. Handing the address to free() would end the process in the C library's heap check.
void DisposePtr(Ptr p)
{
	if (p && !forgetBlockSize(p))
	{
		setMemErr(memWZErr);
		return;
	}
	free(p);
	setMemErr(noErr);
}

void DisposeHandle(Handle handle)
{
	if (!handle)
	{
		setMemErr(nilHandleErr);
		return;
	}
	// a handle of the record heap (MacRecordHeap.h) that a framework gave the program goes back to that heap
	if (_RecordHeapDisposeHandle(handle))
	{
		setMemErr(noErr);
		return;
	}
	{
		std::lock_guard<TableLock> guard(g_handlesMutex);
		// As DisposePtr: what is not a handle of this heap (an address in a block, a handle disposed of already) is left as it is,
		// with memWZErr. Its first word is not a master pointer, and handing that to free() would end the process.
		if (handleFlags().find(handle) == handleFlags().end())
		{
			setMemErr(memWZErr);
			return;
		}
		if (*handle)
			blockOwners().erase(*handle);
		handleFlags().erase(handle);
	}
	forgetBlockSize(*handle);
	free(*handle);
	free(handle);
	setMemErr(noErr);
}

// Whether the Memory Manager made this handle (NewHandle and the calls that make handles, Resource Manager handles among them).
// Not an Apple API: a private interface to MacRecordHeap.c, which tells a program's handle from a record of Darling's frameworks.
extern "C" int _MemoryHandleKnown(Handle h)
{
	std::lock_guard<TableLock> guard(g_handlesMutex);
	return h && handleFlags().find(h) != handleFlags().end();
}

// QUIRK: asking for the size of an empty handle (one whose master pointer is nil) gives 0 and sets
// nilHandleErr. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/rl1202-memmgr-probe.c.
// Test: tests/src/memory_manager_handles.c (memory_manager_quirk_empty_handle_size)
Size GetHandleSize(Handle h)
{
	if (!h || !*h)
	{
		setMemErr(nilHandleErr);
		return 0;
	}
	setMemErr(noErr);
	// a handle of the record heap (MacRecordHeap.h): a block of the heap that the program's frameworks or the program itself made there
	long heapSize;
	if (_RecordHeapHandleSize(h, &heapSize))
		return heapSize;
	return GetPtrSize(*h);
}

void EmptyHandle(Handle h)
{
	if (!h)
	{
		setMemErr(nilHandleErr);
		return;
	}
	{
		std::lock_guard<TableLock> guard(g_handlesMutex);
		auto it = handleFlags().find(h);
		if (it != handleFlags().end() && (it->second & kHandleLockedBit))
		{
			// A locked block must not move or go
			setMemErr(memPurErr);
			return;
		}
	}
	if (*h)
	{
		Ptr old = *h;
		setHandleBlock(h, nullptr);
		DisposePtr(old);
	}
	setMemErr(noErr);
}

OSErr PtrToHand(const void* srcPtr, Handle* dstHndl, long size)
{
	if (!dstHndl)
		return setMemErr(paramErr);
	*dstHndl = NewHandle(size);
	if (!*dstHndl)
		return g_memErr;
	if (size > 0)
		memcpy(**dstHndl, srcPtr, size);
	return setMemErr(noErr);
}

OSErr PtrToXHand(const void* srcPtr, Handle dstHndl, long size)
{
    if (!dstHndl)
        return setMemErr(nilHandleErr);
    if (size < 0 || (!srcPtr && size != 0))
        return setMemErr(paramErr);
    if (!*dstHndl)
        return setMemErr(nilHandleErr);

    // Allocate and copy before releasing the old block.
    // The source is allowed to point into the destination block.
    Ptr replacement = (Ptr) malloc(size ? size : 1);
    if (!replacement)
        return setMemErr(memFullErr);

    if (size)
        memcpy(replacement, srcPtr, size);

#if defined(__EXCEPTIONS)
    try
    {
        recordBlockSize(replacement, size);
    }
    catch (const std::bad_alloc&)
    {
        free(replacement);
        return setMemErr(memFullErr);
    }
#else
    recordBlockSize(replacement, size);
#endif

    Ptr old = *dstHndl;
    setHandleBlock(dstHndl, replacement);
    DisposePtr(old);
    return setMemErr(noErr);
}

Handle NewHandle(long size)
{
	if (size < 0)
	{
		setMemErr(memSCErr);
		return nullptr;
	}
	Ptr block = NewPtr(size);
	if (!block)
		return nullptr;
	Handle h = makeHandle(block);
	if (!h)
	{
		DisposePtr(block);
		setMemErr(memFullErr);
		return nullptr;
	}
	setMemErr(noErr);
	return h;
}

Handle NewHandleClear(long size)
{
	if (size < 0)
	{
		setMemErr(memSCErr);
		return nullptr;
	}
	Ptr block = NewPtrClear(size);
	if (!block)
		return nullptr;
	Handle h = makeHandle(block);
	if (!h)
	{
		DisposePtr(block);
		setMemErr(memFullErr);
		return nullptr;
	}
	setMemErr(noErr);
	return h;
}

Handle NewEmptyHandle(void)
{
	Handle h = makeHandle(nullptr);
	setMemErr(h ? noErr : memFullErr);
	return h;
}

long GetPtrSize(Ptr ptr)
{
	long allocated = (long) malloc_size(ptr);
	{
		std::lock_guard<TableLock> guard(g_blockSizesMutex);
		auto it = blockSizes().find(ptr);
		// A block that was freed behind our back and reused is not trusted
		if (it != blockSizes().end() && it->second <= allocated)
		{
			setMemErr(noErr);
			return it->second;
		}
	}
	setMemErr(noErr);
	return allocated;
}

void SetPtrSize(Ptr ptr, long newSize)
{
	if (newSize < GetPtrSize(ptr))
	{
		realloc(ptr, newSize); // Let's hope this never changes the ptr, but the whole SetPtrSize() call is idiotic
		recordBlockSize(ptr, newSize);
		setMemErr(noErr);
	}
	else
	{
		// This is not possible with a non-relocatable block
		setMemErr(memFullErr);
	}
}

// QUIRK: SetHandleSize on an empty handle fails with nilHandleErr and leaves the handle empty
// (ReallocateHandle is the call that gives an empty handle a block). Not documented. Evidence:
// black-box observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/rl1202-memmgr-probe.c.
// Test: tests/src/memory_manager_handles.c (memory_manager_quirk_set_size_of_empty_handle)
void SetHandleSize(Handle h, long newSize)
{
	if (!h || !*h)
	{
		setMemErr(nilHandleErr);
		return;
	}
	if (newSize < 0)
	{
		setMemErr(memSCErr);
		return;
	}
	// a handle of the record heap is resized there (its block is not a malloc block)
	long heapErr;
	if (_RecordHeapSetHandleSize(h, newSize, &heapErr))
	{
		setMemErr(heapErr ? memFullErr : noErr);
		return;
	}
	Ptr old = *h;
	Ptr block = (Ptr) realloc(old, newSize ? newSize : 1);
	if (!block)
	{
		setMemErr(memFullErr);
		return;
	}
	forgetBlockSize(old);
	recordBlockSize(block, newSize);
	setHandleBlock(h, block);
	setMemErr(noErr);
}

void ReallocateHandle(Handle h, Size byteCount)
{
	if (!h)
	{
		setMemErr(nilHandleErr);
		return;
	}
	if (byteCount < 0)
	{
		setMemErr(memSCErr);
		return;
	}
	Ptr block = NewPtr(byteCount);
	if (!block)
		return;
	Ptr old = *h;
	setHandleBlock(h, block);
	if (old)
		DisposePtr(old);
	setMemErr(noErr);
}

// A handle's flags can only be changed while it has a block
static bool modifyHandleFlags(Handle h, uint8_t setBits, uint8_t clearBits)
{
	if (!h || !*h)
	{
		setMemErr(nilHandleErr);
		return false;
	}
	std::lock_guard<TableLock> guard(g_handlesMutex);
	uint8_t& flags = handleFlags()[h];
	flags = (flags | setBits) & ~clearBits;
	g_memErr = noErr;
	return true;
}

void HLock(Handle h)
{
	modifyHandleFlags(h, kHandleLockedBit, 0);
}

void HLockHi(Handle h)
{
	// Blocks never move, so a lock is all there is to do
	modifyHandleFlags(h, kHandleLockedBit, 0);
}

void HUnlock(Handle h)
{
	modifyHandleFlags(h, 0, kHandleLockedBit);
}

void MoveHHi(Handle h)
{
	// Blocks of this implementation have no place in a heap: there is nothing to move
	if (!h || !*h)
		setMemErr(nilHandleErr);
	else
		setMemErr(noErr);
}

// QUIRK: the purgeable attribute is not recorded: HPurge on an unlocked handle and HNoPurge succeed, but
// HGetState never reports the 0x40 bit and HSetState drops it. Not documented. Evidence: black-box
// observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/rl1202-memmgr-probe.c.
// Test: tests/src/memory_manager_handles.c (memory_manager_quirk_purgeable_bit_not_kept)
void HPurge(Handle h)
{
	if (!h || !*h)
		setMemErr(nilHandleErr);
	else
		setMemErr(noErr);
}

void HNoPurge(Handle h)
{
	HPurge(h);
}

void HSetRBit(Handle h)
{
	modifyHandleFlags(h, kHandleResourceBit, 0);
}

void HClrRBit(Handle h)
{
	modifyHandleFlags(h, 0, kHandleResourceBit);
}

SInt8 HGetState(Handle h)
{
	if (!h || !*h)
	{
		setMemErr(nilHandleErr);
		return 0;
	}
	std::lock_guard<TableLock> guard(g_handlesMutex);
	setMemErr(noErr);
	auto it = handleFlags().find(h);
	return it == handleFlags().end() ? 0 : (SInt8) it->second;
}

void HSetState(Handle h, SInt8 flags)
{
	if (!h || !*h)
	{
		setMemErr(nilHandleErr);
		return;
	}
	std::lock_guard<TableLock> guard(g_handlesMutex);
	handleFlags()[h] = (uint8_t) flags & (kHandleLockedBit | kHandleResourceBit);
	g_memErr = noErr;
}

Handle RecoverHandle(Ptr p)
{
	std::lock_guard<TableLock> guard(g_handlesMutex);
	auto it = blockOwners().find(p);
	if (it == blockOwners().end())
	{
		g_memErr = memBCErr;
		return nullptr;
	}
	g_memErr = noErr;
	return it->second;
}

Boolean IsHandleValid(Handle h)
{
	if (!h)
		return false;
	std::lock_guard<TableLock> guard(g_handlesMutex);
	return handleFlags().count(h) && *h;
}

Boolean IsPointerValid(Ptr p)
{
	std::lock_guard<TableLock> guard(g_blockSizesMutex);
	return blockSizes().count(p) != 0;
}

Boolean IsHeapValid(void)
{
	return true;
}

Boolean CheckAllHeaps(void)
{
	return true;
}

OSErr MemError(void)
{
	return g_memErr;
}

SInt16 LMGetMemErr(void)
{
	return g_memErr;
}

void LMSetMemErr(SInt16 value)
{
	g_memErr = value;
}

// The heap reports.
// QUIRK: the free memory figures (FreeMem, MaxBlock, TempFreeMem, TempMaxMem, MaxMem, PurgeSpace) are
// a fixed 20 MB, not a measure of the system, and CompactMem returns the size asked for up to that.
// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/rl1202-memmgr-probe.c.
// Test: tests/src/memory_manager_handles.c (memory_manager_quirk_fixed_free_memory)
static const long kReportedFreeMemory = 20971520;

long FreeMem(void)
{
	setMemErr(noErr);
	return kReportedFreeMemory;
}

long MaxBlock(void)
{
	setMemErr(noErr);
	return kReportedFreeMemory;
}

long TempFreeMem(void)
{
	setMemErr(noErr);
	return kReportedFreeMemory;
}

Size TempMaxMem(Size* grow)
{
	if (grow)
		*grow = 0;
	setMemErr(noErr);
	return kReportedFreeMemory;
}

Size MaxMem(Size* grow)
{
	if (grow)
		*grow = 0;
	setMemErr(noErr);
	return kReportedFreeMemory;
}

Size CompactMem(Size cbNeeded)
{
	setMemErr(noErr);
	return cbNeeded < kReportedFreeMemory ? cbNeeded : kReportedFreeMemory;
}

// The system heap zone variants (Inside Macintosh: Memory, "Compacting the system heap zone" and
// "Determining the system heap zone free space"): there is one heap, so they answer as the
// application zone calls do.
Size CompactMemSys(Size cbNeeded)
{
	return CompactMem(cbNeeded);
}

Size MaxMemSys(Size* grow)
{
	return MaxMem(grow);
}

void PurgeMem(Size cbNeeded)
{
	// Nothing is ever purged to make room: memory comes from the system on demand
	setMemErr(noErr);
}

void ReserveMem(Size cbNeeded)
{
	setMemErr(noErr);
}

void PurgeSpace(long* total, long* contig)
{
	if (total)
		*total = kReportedFreeMemory;
	if (contig)
		*contig = kReportedFreeMemory;
	setMemErr(noErr);
}

long PurgeSpaceTotal(void)
{
	setMemErr(noErr);
	return kReportedFreeMemory;
}

long PurgeSpaceContiguous(void)
{
	setMemErr(noErr);
	return kReportedFreeMemory;
}

// The room left on the calling thread's stack
long StackSpace(void)
{
	char marker;
	pthread_t self = pthread_self();
	size_t size = pthread_get_stacksize_np(self);
	char* top = (char*) pthread_get_stackaddr_np(self);
	setMemErr(noErr);
	long used = (long) (top - &marker);
	return used >= 0 && (size_t) used < size ? (long) size - used : 0;
}

void MoreMasters(void)
{
	// Master pointers are not preallocated; they come with each handle
	setMemErr(noErr);
}

void MoreMasterPointers(UInt32 inCount)
{
	setMemErr(noErr);
}

// Temporary memory is the same memory
Handle TempNewHandle(Size logicalSize, OSErr* resultCode)
{
	Handle h = NewHandle(logicalSize);
	if (resultCode)
		*resultCode = g_memErr;
	return h;
}

void TempHLock(Handle h, OSErr* resultCode)
{
	HLock(h);
	if (resultCode)
		*resultCode = g_memErr;
}

void TempHUnlock(Handle h, OSErr* resultCode)
{
	HUnlock(h);
	if (resultCode)
		*resultCode = g_memErr;
}

void TempDisposeHandle(Handle h, OSErr* resultCode)
{
	DisposeHandle(h);
	if (resultCode)
		*resultCode = g_memErr;
}

Ptr TempTopMem(void)
{
	setMemErr(noErr);
	return nullptr;
}

Ptr TopMem(void)
{
	setMemErr(noErr);
	return nullptr;
}

static GrowZoneUPP g_growZone = nullptr;

void SetGrowZone(GrowZoneUPP growZone)
{
	g_growZone = growZone;
}

GrowZoneUPP GetGrowZone(void)
{
	return g_growZone;
}

// The UPP calls: a UPP is the routine itself on this platform. Old binaries import them as functions.
// The handle a grow zone function must leave alone (Inside Macintosh: Memory, "GZSaveHnd"). No grow zone function is called, as memory
// comes from the system on demand, so there is never one.
Handle GZSaveHnd(void)
{
	return nullptr;
}

GrowZoneUPP NewGrowZoneUPP(GrowZoneProcPtr userRoutine) { return userRoutine; }
PurgeUPP NewPurgeUPP(PurgeProcPtr userRoutine) { return userRoutine; }
UserFnUPP NewUserFnUPP(UserFnProcPtr userRoutine) { return userRoutine; }
void DisposeGrowZoneUPP(GrowZoneUPP userUPP) { (void) userUPP; }
void DisposePurgeUPP(PurgeUPP userUPP) { (void) userUPP; }
void DisposeUserFnUPP(UserFnUPP userUPP) { (void) userUPP; }
long InvokeGrowZoneUPP(Size cbNeeded, GrowZoneUPP userUPP) { return _MixedModeCallableProc(userUPP)(cbNeeded); }
void InvokePurgeUPP(Handle blockToPurge, PurgeUPP userUPP) { _MixedModeCallableProc(userUPP)(blockToPurge); }
void InvokeUserFnUPP(void* parameter, UserFnUPP userUPP) { _MixedModeCallableProc(userUPP)(parameter); }

OSErr HandToHand(Handle* h)
{
	if (!h)
		return setMemErr(paramErr);
	if (!*h)
		return setMemErr(nilHandleErr);

	Handle src = *h;
	if (!*src)
	{
		Handle empty = NewEmptyHandle();
		if (!empty)
			return g_memErr;
		*h = empty;
		return setMemErr(noErr);
	}
	long size = GetHandleSize(src);
	Handle newHandle = NewHandle(size);
	if (!newHandle)
		return g_memErr;

	memcpy(*newHandle, *src, size);
	*h = newHandle;

	return setMemErr(noErr);
}

// Append h1 to h2
OSErr HandAndHand(Handle h1, Handle h2)
{
	if (!h1 || !h2)
		return setMemErr(nilHandleErr);
	if (!*h1)
		return setMemErr(noErr);
	if (!*h2)
		return setMemErr(nilHandleErr);
	long origSize = GetHandleSize(h2);
	long addSize = GetHandleSize(h1);

	SetHandleSize(h2, origSize + addSize);
	if (g_memErr != noErr)
		return g_memErr;
	memcpy(*h2 + origSize, *h1, addSize);

	return setMemErr(noErr);
}

OSErr PtrAndHand(const void* ptr1, Handle hand2, long size)
{
	if (!size)
		return setMemErr(noErr);
	if (!ptr1 || !hand2)
		return setMemErr(paramErr);
	if (!*hand2)
		return setMemErr(nilHandleErr);

	long origSize = GetHandleSize(hand2);
	SetHandleSize(hand2, origSize + size);
	if (g_memErr != noErr)
		return g_memErr;

	memcpy(*hand2 + origSize, ptr1, size);
	return setMemErr(noErr);
}

#ifndef __LP64__
// The virtual memory manager calls of Mac OS 9, which Mac OS X never supported: they report success for any
// address and count (the Mac OS X headers define them as no-ops for code built with the Memory Manager clean option).
OSErr HoldMemory(void* address, unsigned long count)
{
	(void) address; (void) count;
	return noErr;
}

OSErr UnholdMemory(void* address, unsigned long count)
{
	(void) address; (void) count;
	return noErr;
}

OSErr MakeMemoryResident(void* address, unsigned long count)
{
	(void) address; (void) count;
	return noErr;
}

OSErr ReleaseMemoryData(void* address, unsigned long count)
{
	(void) address; (void) count;
	return noErr;
}

OSErr MakeMemoryNonResident(void* address, unsigned long count)
{
	(void) address; (void) count;
	return noErr;
}

OSErr FlushMemory(void* address, unsigned long count)
{
	(void) address; (void) count;
	return noErr;
}
#endif
