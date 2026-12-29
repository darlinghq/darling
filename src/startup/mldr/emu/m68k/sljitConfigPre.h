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

// SLJIT's configuration in libdarling-m68k.so, read through SLJIT_HAVE_CONFIG_PRE by sljitLir.c and by every user of
// sljitLir.h. There is no built-in executable allocator: code is generated into the engine's own buffer
// (SLJIT_GENERATE_CODE_BUFFER), and sljit_generate_code without a buffer fails.
#define SLJIT_CONFIG_AUTO 1
#define SLJIT_DEBUG 0
#define SLJIT_VERBOSE 0
#define SLJIT_UTIL_STACK 0
#define SLJIT_EXECUTABLE_ALLOCATOR 0
// The compiler's work memory comes from the context's pool (emu_m68k_jit.cpp), which is above 4 GiB and is emptied
// before each block
#ifdef __cplusplus
extern "C"
#endif
void* m68k_jit_malloc(__SIZE_TYPE__ size, void* pool);
#define SLJIT_MALLOC(size, data) m68k_jit_malloc((size), (data))
#define SLJIT_FREE(ptr, data) ((void) 0)
#define SLJIT_MALLOC_EXEC(size, data) NULL
#define SLJIT_FREE_EXEC(ptr, data) ((void) 0)
