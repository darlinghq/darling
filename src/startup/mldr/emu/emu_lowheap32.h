/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#ifndef _MLDR_EMU_LOWHEAP32_H_
#define _MLDR_EMU_LOWHEAP32_H_

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// The host heap below 4 GiB, for a 32-bit guest that runs in the same process as the host libraries it calls.
//
// mldr defines the C library's allocation functions (malloc, free, calloc, realloc, reallocarray, memalign,
// posix_memalign, aligned_alloc, valloc, pvalloc, malloc_usable_size) and exports them, so they replace the C
// library's for every host library, as glibc allows. Until emu_lowheap32_enable() they forward to the C library's own
// allocator. After it, new blocks come from dlmalloc (emu/dlmalloc), whose memory the guest allocator maps below
// 4 GiB: whatever a host library allocates (an FT_Face, a png_struct, a string it returns) has an address an i386 guest
// can hold and dereference. Blocks allocated before keep coming from, and going back to, the C library.
//
// The budget: host blocks share the guest allocator's window with the guest's own memory, so a host library's heap
// reduces what the guest can map, and the other way round. When the window is full, malloc returns NULL with errno
// ENOMEM, as it does when the system is out of memory.
//
// Not covered: memory a host library maps itself (a font file FreeType maps, X11 or PulseAudio shared-memory buffers,
// libav frame pools, Mesa's mappings) can lie above 4 GiB. Where the guest has to see it, the bridge copies it
// (emu_hostlib32.h); a pointer field into it reads as NULL in the guest. The guest's own malloc does not know the low
// heap's blocks: a block a host library hands over for the caller to release with free() (jpeg_mem_dest's buffer)
// reaches the low heap through the free_host_block elf call, which Darwin's free() makes for a pointer no zone owns.
void emu_lowheap32_enable(void);
bool emu_lowheap32_enabled(void);
// Around a fork() of a 32-bit guest: holds the guest allocator's lock. With the low heap enabled they do nothing, as
// its atfork handlers take that lock after the heap's.
void emu_lowheap32_fork_lock(void);
void emu_lowheap32_fork_unlock(bool is_child);
// Whether `p` is a block of the low heap.
bool emu_lowheap32_owns(const void* p);
// Bytes the low heap holds from the guest allocator now.
size_t emu_lowheap32_footprint(void);
// `hook` is called with each low-heap block that is freed (or that realloc may move), before it goes: the bridge keeps
// copies of host objects and drops those of freed ones. It must not free what it is called for.
void emu_lowheap32_set_free_hook(void (*hook)(void* p, size_t size));
// While the calling thread is between these calls (they nest), malloc and its relatives serve it from the C library
// instead of the low heap. For code that allocates while it holds a lock the low heap itself takes when it maps or
// unmaps memory (the guest allocator's lock): the low heap holds its own lock across that map, so an allocation from
// the low heap under the guest allocator's lock is a lock-order inversion.
void emu_lowheap32_host_alloc_begin(void);
void emu_lowheap32_host_alloc_end(void);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_LOWHEAP32_H_
