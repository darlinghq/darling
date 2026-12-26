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

// The engine's memory: every block that libdarling-m68k.so allocates with operator new is in pages above 4 GiB. Moira
// keeps tables of function pointers and the CPU state in such blocks, and a wild 68k store, whose addresses are the low
// 4 GiB, must not reach them. The library exports only the C interface of emu_m68k.h (emu_m68k.map), so these operators
// serve the library alone and the process's own are not replaced. A failure to allocate ends the process: no C++
// exception may leave through the C interface.

#include "emu_m68k.h"
#include "emu_m68k_test.h"

#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include <sys/mman.h>

namespace
{
constexpr uint64_t kFourGiB = 1ull << 32;
// the largest page size of the hosts (Asahi's kernel has 16 KiB, others 64 KiB): blocks are multiples of it
constexpr size_t kPage = 65536;

#ifdef MAP_FIXED_NOREPLACE
constexpr int kMapFlags = MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE;
#else
constexpr int kMapFlags = MAP_PRIVATE | MAP_ANONYMOUS;
#endif

std::atomic<uint64_t> g_lowest{0};
std::atomic<uint64_t> g_count{0};
// where the next block is asked for; the kernel takes the hint when the range is free. The page at 4 GiB stays unmapped:
// it is where a guest access that runs past 0xFFFFFFFF would land if the engine did not wrap it.
std::atomic<uint64_t> g_hint{kFourGiB + kPage};

[[noreturn]] void Die(const char* what)
{
	std::fprintf(stderr, "libdarling-m68k: %s\n", what);
	std::abort();
}

[[noreturn]] void DieErrno(const char* what)
{
	std::fprintf(stderr, "libdarling-m68k: %s: %s\n", what, std::strerror(errno));
	std::abort();
}

// A block is whole pages, with its extent in a header just before the address operator new returns
struct Header
{
	size_t mapped;
	size_t offset;
};

void* AllocHigh(size_t size, size_t align)
{
	if (align > kPage)
		Die("operator new: alignment above a page");
	const size_t offset = align > sizeof(Header) ? align : sizeof(Header);
	if (size > SIZE_MAX - offset - kPage)
		Die("operator new: size too large");
	const size_t mapped = (offset + size + kPage - 1) & ~(kPage - 1);
	// Exactly at the hint, where nothing else is: without MAP_FIXED_NOREPLACE the kernel may put a block below it, at 4 GiB.
	// Where the range is taken (EEXIST) the next few hints are tried, and then any address will do, if it is above the
	// guard page. Without the flag (Darwin) the hint is only a hint: a range that is taken, a guest window included, is
	// never used, and the kernel does not map below 4 GiB on arm64, so the check after the call is all that is left.
	void* block = MAP_FAILED;
	for (int tries = 0; block == MAP_FAILED && tries < 16; tries++)
	{
		block = mmap(reinterpret_cast<void*>(g_hint.fetch_add(mapped)), mapped, PROT_READ | PROT_WRITE, kMapFlags, -1, 0);
		if (block == MAP_FAILED && errno != EEXIST)
			break;
	}
	if (block == MAP_FAILED && errno == EEXIST)
		block = mmap(reinterpret_cast<void*>(g_hint.load()), mapped, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (block == MAP_FAILED)
		DieErrno("operator new: cannot map a block above 4 GiB");
	const auto at = reinterpret_cast<uintptr_t>(block);
	if (at < kFourGiB + kPage)
		Die("operator new: the kernel gave memory below the guard page above 4 GiB");
	auto* header = reinterpret_cast<Header*>(at + offset) - 1;
	header->mapped = mapped;
	header->offset = offset;
	for (uint64_t lowest = g_lowest.load(); (lowest == 0 || at < lowest) && !g_lowest.compare_exchange_weak(lowest, at);)
		;
	g_count++;
	return reinterpret_cast<void*>(at + offset);
}

void FreeHigh(void* p) noexcept
{
	if (!p)
		return;
	const auto* header = static_cast<Header*>(p) - 1;
	munmap(static_cast<char*>(p) - header->offset, header->mapped);
}
}

void* operator new(std::size_t size) { return AllocHigh(size, 16); }
void* operator new[](std::size_t size) { return AllocHigh(size, 16); }
void* operator new(std::size_t size, std::align_val_t align) { return AllocHigh(size, static_cast<size_t>(align)); }
void* operator new[](std::size_t size, std::align_val_t align) { return AllocHigh(size, static_cast<size_t>(align)); }
void operator delete(void* p) noexcept { FreeHigh(p); }
void operator delete[](void* p) noexcept { FreeHigh(p); }
void operator delete(void* p, std::size_t) noexcept { FreeHigh(p); }
void operator delete[](void* p, std::size_t) noexcept { FreeHigh(p); }
void operator delete(void* p, std::align_val_t) noexcept { FreeHigh(p); }
void operator delete[](void* p, std::align_val_t) noexcept { FreeHigh(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { FreeHigh(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { FreeHigh(p); }

extern "C"
{
__attribute__((visibility("default"))) uint64_t m68k_alloc_lowest(void) { return g_lowest; }
__attribute__((visibility("default"))) uint64_t m68k_alloc_count(void) { return g_count; }
}
