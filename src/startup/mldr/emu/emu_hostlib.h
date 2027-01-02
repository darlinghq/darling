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

#ifndef _MLDR_EMU_HOSTLIB_H_
#define _MLDR_EMU_HOSTLIB_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Descriptions of wrapped host libraries for 32-bit guests that call them: every function a library exports, with its
// types, and every type's size, alignment and field offsets in each guest and host ABI. hostlib/hostlib-gen.py
// generates them from the library's headers and a .hostlib file of annotations (what the headers do not say: which
// pointer arguments are read or written, array lengths, which host structs the guest reads); the output, in
// hostlib/gen/, is checked in. The tables are the same for every backend: the bridge (emu_hostlib32.c) converts
// between the guest's column (i386, or the big-endian ppc32) and the x86_64 one.

enum emu_hl_abi {
	EMU_HL_ABI_I386,
	EMU_HL_ABI_X86_64,
	EMU_HL_ABI_PPC32,   // Darwin ppc32 ("power" alignment), big-endian: the offset of a bitfield counts from the
	                    // most significant bit of the struct's first byte
	EMU_HL_ABI_COUNT,
};

enum emu_hl_kind {
	EMU_HL_VOID,
	EMU_HL_SINT,       // signed integers and enums with a signed type
	EMU_HL_UINT,       // unsigned integers, _Bool, enums with an unsigned type
	EMU_HL_FLOAT,      // float, double, long double (by size)
	EMU_HL_POINTER,    // ref: the pointee
	EMU_HL_OPAQUE,     // a struct or union the headers never define: only ever behind a pointer
	EMU_HL_STRUCT,     // first, count: its fields
	EMU_HL_UNION,
	EMU_HL_ARRAY,      // ref: the element; count: the length (0: unknown)
	EMU_HL_FUNCTION,   // ref: the result; first, count: the parameters (in params[])
	EMU_HL_FOREIGN,    // a struct the C library defines differently per architecture (struct stat): not described,
	                   // so a function that needs it converted cannot be called
};

#define EMU_HL_F_VARIADIC  0x01u // a FUNCTION with "..."
#define EMU_HL_F_SAME      0x02u // the same bytes in the i386 and x86_64 ABIs (or an "asis" type of the .hostlib
                                 // file: memory only one side looks into): a pointer to it needs no conversion
#define EMU_HL_F_CHAR      0x04u // a char-sized integer: a pointer to it is a byte buffer or a string
#define EMU_HL_F_SAME_PPC32 0x08u // the same bytes in the ppc32 and x86_64 ABIs (data made of bytes, or an "asis" type)
#define EMU_HL_F_BITFIELDS 0x10u
#define EMU_HL_F_CONST     0x20u // a POINTER to const
#define EMU_HL_F_HOSTOWNED 0x40u // data the host library hands out and the guest only reads (a "hostowned" type of the
                                 // .hostlib file): its copy, and that of what hangs off it, is brought up to date one way
#define EMU_HL_F_GUEST_WRITES 0x80u // a STRUCT with a field the guest may set (EMU_HL_FA_GUEST_WRITES)

struct emu_hl_type {
	uint8_t kind;
	uint8_t flags;
	uint16_t ref;
	uint32_t first;
	uint32_t count;
	uint32_t size[EMU_HL_ABI_COUNT];
	uint32_t align[EMU_HL_ABI_COUNT];
	uint32_t name; // these names are offsets into the strings of the library: see emu_hl_name()
};

// Annotations of a struct field, from the .hostlib file
enum emu_hl_field_ann {
	EMU_HL_FA_NONE,
	EMU_HL_FA_COUNT_FIELD,  // a pointer to an array whose length is the field with index `count` of the same struct
	EMU_HL_FA_COUNT_CONST,  // ... whose length is `count`
	EMU_HL_FA_COUNT_PRODUCT, // ... whose length is the product of two sibling fields: the indexes are in the low and the high 16 bits of `count`
	EMU_HL_FA_STRING,       // a char pointer to a NUL-terminated string
	EMU_HL_FA_GUEST_WRITES, // a field of a hostowned struct that the guest may set (client data): carried over to the host
};

struct emu_hl_field {
	uint16_t type;
	uint8_t bits;                           // the width of a bitfield, 0 for other fields
	uint8_t ann;
	uint32_t count;
	uint32_t offset_bits[EMU_HL_ABI_COUNT];
	uint32_t name;
};

// Annotations of a function, from the .hostlib file. `arg` is 1-based; 0 is the result.
enum emu_hl_ann_kind {
	EMU_HL_A_IN = 1,        // the pointer argument points to data the function reads (converted on the way in)
	EMU_HL_A_OUT,           // ... data the function writes (converted on the way back)
	EMU_HL_A_INOUT,
	EMU_HL_A_STRING,        // a char pointer result or out value: a NUL-terminated string (copied when not reachable)
	EMU_HL_A_COUNT_ARG,     // the pointer argument points to an array whose length is argument `value` (the product
	                        // of the arguments, when there are several of these for one argument)
	EMU_HL_A_COUNT_CONST,   // ... whose length is `value`
	EMU_HL_A_RELEASE,       // the function frees the object the argument points to (its shadow goes with it)
	EMU_HL_A_KEEP,          // the function keeps the pointer (a callback or data it uses later): no temporary copy
	EMU_HL_A_SIZEOF,        // the integer argument is the size of what argument `value` points to: the host's size
	                        // of it is passed
	EMU_HL_A_ASIS,          // the pointer argument or result is passed as it is (memory the other side only stores)
	EMU_HL_A_COUNT_UPTO,    // the pointer argument points to an array whose length only the library knows, and which
	                        // it only reads: it gets a copy of at most `value` elements, as many as are readable
	EMU_HL_A_COUNT_DEREF,   // the result, or the pointer an out argument (a pointer to a pointer) receives, points to
	                        // an array as long as the integer argument `value` points to after the call
	EMU_HL_A_VARARGS,       // how the variadic arguments are read (arg is EMU_HL_VA_ARG): an EMU_HL_VA_* kind in the low
	                        // 8 bits of `value`, and above them for EMU_HL_VA_PRINTF the 1-based format argument, for
	                        // EMU_HL_VA_REGISTERS the count
	EMU_HL_A_FILE,          // the argument is a C library FILE the function writes to: an ARM64 guest's is replaced by a
	                        // host FILE on the same descriptor
};

#define EMU_HL_VA_ARG 255
enum emu_hl_va_kind {
	EMU_HL_VA_NULLTERM = 1, // pointer-sized arguments up to and including a null one
	EMU_HL_VA_PAIRS,        // name and value pairs (pointer-sized) up to and including a null name
	EMU_HL_VA_PRINTF,       // as the printf format string says
	EMU_HL_VA_REGISTERS,    // what the function's other arguments call for, at most the count of each of pointer-sized
	                        // and floating-point ones, which ARM64 guest code passes in registers (ARM64 bridge only)
};

struct emu_hl_ann {
	uint8_t arg;
	uint8_t kind;
	uint32_t value;
};

struct emu_hl_func {
	uint32_t name;
	uint16_t type;     // a FUNCTION
	uint16_t ann_first;
	uint16_t ann_count;
};

// A type the .hostlib file names (a typedef), for code that looks types up by name
struct emu_hl_named {
	uint32_t name;
	uint16_t type;
};

// Darwin ARM64 layouts are indexed by the same type and field IDs as the library description.
struct emu_hl_type_layout {
	uint32_t size;
	uint32_t align; // zero for types with no by-value layout
};

struct emu_hl_layout {
	const struct emu_hl_type_layout* types;
	const uint32_t* field_offsets; // in bits
	const bool* unsupported_functions; // true when this function has no matching guest declaration
	// The Darwin size in bytes of a scalar field whose type differs from the host's (suseconds_t: int against long),
	// 0 for the others; NULL if no field differs.
	const uint8_t* field_bytes;
};

struct emu_hl_library {
	const char* name;
	const char* soname;
	const char* strings;               // the names of the tables below, NUL-terminated, one after the other
	const struct emu_hl_type* types;
	size_t ntypes;
	const struct emu_hl_field* fields;
	const uint16_t* params;
	const struct emu_hl_ann* anns;
	const struct emu_hl_func* funcs;   // sorted by name
	size_t nfuncs;
	const struct emu_hl_named* named;  // sorted by name
	size_t nnamed;
	const struct emu_hl_layout* darwin_arm64;  // NULL if this library has no ARM64 description
};

// The name of a type, field, function or typedef of lib. The tables hold offsets, not pointers: they need no load-time
// relocations then, and stay file pages that all processes share. mldr is in every process, the tables are only of use
// to translated ones.
static inline const char* emu_hl_name(const struct emu_hl_library* lib, uint32_t name)
{
	return lib->strings + name;
}

// The libraries mldr has descriptions of.
extern const struct emu_hl_library* const emu_hl_libraries[];
extern const size_t emu_hl_library_count;

// The description of the function `name`, from any library; NULL if none has it. *lib_out is its library.
const struct emu_hl_func* emu_hl_find(const char* name, const struct emu_hl_library** lib_out);

// Use the ELF provider to choose between incompatible layouts for the same symbol.
const struct emu_hl_func* emu_hl_find_provider(const char* name, const void* symbol,
	const struct emu_hl_library** lib_out);

// The type `name` of lib: a typedef the .hostlib file names, or else the spelling of a type (e.g. "struct _XDisplay").
// -1 if there is none.
int emu_hl_type_named(const struct emu_hl_library* lib, const char* name);

// The type of field `field` of struct or union `type`; -1 if it has none.
int emu_hl_field_type(const struct emu_hl_library* lib, uint16_t type, const char* field);

// Types a description cannot tell apart by itself: which member of a union holds the value, which of several structs
// a pointer points to. A selector looks at the data and names the type; the converters use it in place of the
// declared one. The selectors of all libraries are listed in emu_hl_selectors (emu_hostlib.c).
struct emu_hl_sel_ctx {
	const struct emu_hl_library* lib;
	uint16_t type;          // the struct or union the selector is for
	const uint8_t* base;    // its bytes
	int abi;                // in this ABI
	// A pointer value read from base (4 or 8 bytes, by abi) as a host pointer: guest addresses of copies of host data
	// stand for that data. NULL for NULL.
	void* (*host_ptr)(const struct emu_hl_sel_ctx* ctx, uint64_t value);
	void* opaque;
};

struct emu_hl_selector {
	const char* type;       // the type (its .hostlib typedef name or its spelling)
	const char* field;      // NULL: `type` itself (a union, or a struct that heads larger ones) is told apart; else
	                        // the union or pointer field of `type` whose member or pointee is
	// The name of the type to use: a member of the union, or a type of the description. NULL: the declared one.
	const char* (*select)(const struct emu_hl_sel_ctx* ctx);
};

extern const struct emu_hl_selector* const emu_hl_selectors[];  // NULL-terminated lists
extern const size_t emu_hl_selector_list_count;

// Reads the integer or pointer field `field` of struct `type` at base, in abi, into *out (zero- or sign-extended).
// false if there is no such field.
bool emu_hl_read_field(const struct emu_hl_library* lib, uint16_t type, const char* field, const uint8_t* base,
	int abi, int64_t* out);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_HOSTLIB_H_
