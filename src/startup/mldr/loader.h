#ifndef _MLDR_LOADER_H_
#define _MLDR_LOADER_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#if __has_include(<mach-o/loader.h>)
#include <mach-o/loader.h>
#else
#ifndef _MACH_HEADER_
#define _MACH_HEADER_
struct mach_header {
	uint32_t magic;
	int32_t cputype;
	int32_t cpusubtype;
	uint32_t filetype;
	uint32_t ncmds;
	uint32_t sizeofcmds;
	uint32_t flags;
};
#endif

#ifndef _MACH_HEADER_64_
#define _MACH_HEADER_64_
struct mach_header_64 {
	uint32_t magic;
	int32_t cputype;
	int32_t cpusubtype;
	uint32_t filetype;
	uint32_t ncmds;
	uint32_t sizeofcmds;
	uint32_t flags;
	uint32_t reserved;
};
#endif

#ifndef _LOAD_COMMAND_
#define _LOAD_COMMAND_
struct load_command {
	uint32_t cmd;
	uint32_t cmdsize;
};
#endif

#ifndef _VM_PROT_T_
#define _VM_PROT_T_
typedef int vm_prot_t;
#endif

#ifndef _SEGMENT_COMMAND_
#define _SEGMENT_COMMAND_
struct segment_command {
	uint32_t cmd;
	uint32_t cmdsize;
	char segname[16];
	uint32_t vmaddr;
	uint32_t vmsize;
	uint32_t fileoff;
	uint32_t filesize;
	vm_prot_t maxprot;
	vm_prot_t initprot;
	uint32_t nsects;
	uint32_t flags;
};
#endif

#ifndef _SEGMENT_COMMAND_64_
#define _SEGMENT_COMMAND_64_
struct segment_command_64 {
	uint32_t cmd;
	uint32_t cmdsize;
	char segname[16];
	uint64_t vmaddr;
	uint64_t vmsize;
	uint64_t fileoff;
	uint64_t filesize;
	vm_prot_t maxprot;
	vm_prot_t initprot;
	uint32_t nsects;
	uint32_t flags;
};
#endif

#ifndef _SECTION_
#define _SECTION_
struct section {
	char sectname[16];
	char segname[16];
	uint32_t addr;
	uint32_t size;
	uint32_t offset;
	uint32_t align;
	uint32_t reloff;
	uint32_t nreloc;
	uint32_t flags;
	uint32_t reserved1;
	uint32_t reserved2;
};
#endif

#ifndef _SECTION_64_
#define _SECTION_64_
struct section_64 {
	char sectname[16];
	char segname[16];
	uint64_t addr;
	uint64_t size;
	uint32_t offset;
	uint32_t align;
	uint32_t reloff;
	uint32_t nreloc;
	uint32_t flags;
	uint32_t reserved1;
	uint32_t reserved2;
	uint32_t reserved3;
};
#endif

#ifndef S_REGULAR
#define S_REGULAR 0x0
#endif
#ifndef S_ATTR_SOME_INSTRUCTIONS
#define S_ATTR_SOME_INSTRUCTIONS 0x00000400
#endif
#ifndef S_ATTR_PURE_INSTRUCTIONS
#define S_ATTR_PURE_INSTRUCTIONS 0x80000000
#endif

#ifndef _LC_STR_
#define _LC_STR_
union lc_str {
	uint32_t offset;
#if !defined(__LP64__) && UINTPTR_MAX == 0xffffffffU
	char *ptr;
#endif
};
#endif

#ifndef _DYLINKER_COMMAND_
#define _DYLINKER_COMMAND_
struct dylinker_command {
	uint32_t cmd;
	uint32_t cmdsize;
	union lc_str name;
};
#endif

#ifndef _ENTRY_POINT_COMMAND_
#define _ENTRY_POINT_COMMAND_
struct entry_point_command {
	uint32_t cmd;
	uint32_t cmdsize;
	uint64_t entryoff;
	uint64_t stacksize;
};
#endif

#ifndef _UUID_COMMAND_
#define _UUID_COMMAND_
struct uuid_command {
	uint32_t cmd;
	uint32_t cmdsize;
	uint8_t uuid[16];
};
#endif

#ifndef MH_MAGIC
#define MH_MAGIC 0xfeedface
#define MH_CIGAM 0xcefaedfe
#define MH_MAGIC_64 0xfeedfacf
#define MH_CIGAM_64 0xcffaedfe
#define MH_EXECUTE 0x2
#define MH_DYLIB 0x6
#define MH_DYLINKER 0x7
#define MH_PIE 0x200000
#endif

#ifndef LC_SEGMENT
#define LC_SEGMENT 0x1
#define LC_UNIXTHREAD 0x5
#define LC_LOAD_DYLINKER 0xe
#define LC_SEGMENT_64 0x19
#define LC_UUID 0x1b
#define LC_MAIN (0x28 | 0x80000000)
#endif

// dylib, symbol and dyld-info commands (the mapper and binder of the macOS launcher use them)
#ifndef LC_SYMTAB
#define LC_SYMTAB 0x2
#define LC_DYSYMTAB 0xb
#define LC_LOAD_DYLIB 0xc
#define LC_ID_DYLIB 0xd
#define LC_LAZY_LOAD_DYLIB 0x20
#define LC_DYLD_INFO 0x22
#define LC_DYLD_INFO_ONLY (0x22 | 0x80000000)
#define LC_LOAD_WEAK_DYLIB (0x18 | 0x80000000)
#define LC_REEXPORT_DYLIB (0x1f | 0x80000000)
#define LC_LOAD_UPWARD_DYLIB (0x23 | 0x80000000)
#define LC_DYLD_CHAINED_FIXUPS (0x34 | 0x80000000)
#endif

// the other commands of a 32-bit image whose byte order macho_swap.c converts
#ifndef LC_THREAD
#define LC_THREAD 0x4
#endif
#ifndef LC_ID_DYLINKER
#define LC_ID_DYLINKER 0xf
#endif
#ifndef LC_CODE_SIGNATURE
#define LC_CODE_SIGNATURE 0x1d
#endif
#ifndef LC_SEGMENT_SPLIT_INFO
#define LC_SEGMENT_SPLIT_INFO 0x1e
#endif
#ifndef LC_FUNCTION_STARTS
#define LC_FUNCTION_STARTS 0x26
#endif
#ifndef LC_DYLD_ENVIRONMENT
#define LC_DYLD_ENVIRONMENT 0x27
#endif
#ifndef LC_DATA_IN_CODE
#define LC_DATA_IN_CODE 0x29
#endif
#ifndef LC_DYLIB_CODE_SIGN_DRS
#define LC_DYLIB_CODE_SIGN_DRS 0x2b
#endif

#ifndef LC_BUILD_VERSION
#define LC_BUILD_VERSION 0x32
struct build_version_command {
	uint32_t cmd;
	uint32_t cmdsize;
	uint32_t platform;
	uint32_t minos;
	uint32_t sdk;
	uint32_t ntools;
};
#endif

#ifndef LC_VERSION_MIN_MACOSX
#define LC_VERSION_MIN_MACOSX 0x24
#define LC_VERSION_MIN_IPHONEOS 0x25
struct version_min_command {
	uint32_t cmd;
	uint32_t cmdsize;
	uint32_t version;
	uint32_t sdk;
};
#endif
#ifndef LC_VERSION_MIN_TVOS
#define LC_VERSION_MIN_TVOS 0x2f
#define LC_VERSION_MIN_WATCHOS 0x30
#endif

#ifndef PLATFORM_MACOS
#define PLATFORM_MACOS 1
#define PLATFORM_IOS 2
#define PLATFORM_TVOS 3
#define PLATFORM_WATCHOS 4
#endif
#ifndef PLATFORM_IOSSIMULATOR
#define PLATFORM_IOSSIMULATOR 7
#define PLATFORM_TVOSSIMULATOR 8
#define PLATFORM_WATCHOSSIMULATOR 9
#endif

#ifndef _LINKEDIT_DATA_COMMAND_
#define _LINKEDIT_DATA_COMMAND_
struct linkedit_data_command {
	uint32_t cmd;
	uint32_t cmdsize;
	uint32_t dataoff;
	uint32_t datasize;
};
#endif

#ifndef SEG_PAGEZERO
#define SEG_PAGEZERO "__PAGEZERO"
#define SEG_TEXT "__TEXT"
#define SEG_DATA "__DATA"
#define SEG_LINKEDIT "__LINKEDIT"
#endif

#ifndef VM_PROT_NONE
#define VM_PROT_NONE 0x00
#define VM_PROT_READ 0x01
#define VM_PROT_WRITE 0x02
#define VM_PROT_EXECUTE 0x04
#endif
#endif
#if __has_include(<mach-o/fat.h>)
#include <mach-o/fat.h>
#else
struct fat_arch {
	int32_t cputype;
	int32_t cpusubtype;
	uint32_t offset;
	uint32_t size;
	uint32_t align;
};
typedef int32_t cpu_type_t;
typedef int32_t cpu_subtype_t;
#ifndef CPU_TYPE_ANY
#define CPU_TYPE_ANY ((cpu_type_t) -1)
#define CPU_TYPE_X86 ((cpu_type_t) 7)
#define CPU_TYPE_ARM ((cpu_type_t) 12)
#define CPU_TYPE_X86_64 ((cpu_type_t) (CPU_TYPE_X86 | 0x01000000))
#define CPU_TYPE_ARM64 ((cpu_type_t) (CPU_TYPE_ARM | 0x01000000))
#endif
#ifndef CPU_TYPE_POWERPC
#define CPU_TYPE_POWERPC ((cpu_type_t) 18)
#endif
#ifndef CPU_SUBTYPE_MASK
#define CPU_SUBTYPE_MASK 0xff000000
#define CPU_SUBTYPE_ARM64E ((cpu_subtype_t) 2)
#endif
#endif

// Two lowercase hex digits per byte of a 20-byte Darwin CodeDirectory hash.
#define MLDR_EXECUTABLE_HASH_STRING_SIZE 41

struct load_results {
	unsigned long mh;
	unsigned long entry_point;
	unsigned long stack_size;
	unsigned long dyld_all_image_location;
	unsigned long dyld_all_image_size;
	uint8_t uuid[16];
	uint32_t platform;

	unsigned long vm_addr_max;
	bool _32on64;
	// the image is guest code run by the emulator backend (emu/), not host code
	bool emulated_x86_64;
	bool emulated_arm64;
	bool has_dylinker;
	bool emulated_i386;
	bool emulated_ppc;
	int32_t cputype;
	unsigned long base;
	uint32_t bprefs[4];
	char* root_path;
	size_t root_path_length;
	// where the dynamic linker is loaded from when that is not root_path, else NULL
	const char* dylinker_root;
	unsigned long stack_top;
	// size of the initial mapping below stack_top
	unsigned long stack_map_size;
	char* socket_path;
	int kernfd;
	int lifetime_pipe;

	// seal the read-only segments of the images mldr maps (code_signing_gate())
	bool seal_images;

	// Hashes for the registered main executable. Empty if no hash was available.
	char executable_cdhash[MLDR_EXECUTABLE_HASH_STRING_SIZE];
	char executable_boothash[MLDR_EXECUTABLE_HASH_STRING_SIZE];

	// the main executable is arm64e (signs and authenticates pointers with the arm64e ABI)
	bool arm64e;

	// mldr turned the PAC keys off for this process; dyld is told through the apple vector
	bool ptrauth_disabled;

	size_t argc;
	size_t envc;
	char** argv;
	char** envp;
};

// The 64-bit Mach-O cputype this host runs itself.
#if defined(__x86_64__)
#define MLDR_NATIVE_CPU_TYPE64 CPU_TYPE_X86_64
#elif defined(__aarch64__)
#define MLDR_NATIVE_CPU_TYPE64 CPU_TYPE_ARM64
#endif

// Whether a 64-bit or a 32-bit Mach-O cputype is a guest architecture this mldr runs through the emulator
// backend (emu/). The build names those architectures (DARLING_EMU_GUEST_*); without any, nothing is emulated.
static inline bool mldr_emulated_cputype64(int32_t cputype)
{
#if DARLING_EMU_GUEST_ARM64
	if (cputype == CPU_TYPE_ARM64)
		return true;
#endif
#if DARLING_EMU_GUEST_X86_64
	if (cputype == CPU_TYPE_X86_64)
		return true;
#endif
	(void)cputype;
	return false;
}

static inline bool mldr_emulated_cputype32(int32_t cputype)
{
#if DARLING_EMU_GUEST_I386
	if (cputype == CPU_TYPE_X86)
		return true;
#endif
#if DARLING_EMU_GUEST_PPC
	if (cputype == CPU_TYPE_POWERPC)
		return true;
#endif
	(void)cputype;
	return false;
}

// The 32-bit guests: their memory is the low 4 GiB of this 64-bit mldr (emu/emu_guest_alloc32.h).
#define DARLING_EMU_GUEST32 (DARLING_EMU_GUEST_I386 || DARLING_EMU_GUEST_PPC)

static inline bool mldr_emulated32(const struct load_results* lr)
{
	return lr->emulated_i386 || lr->emulated_ppc;
}

// Whether the host libraries this 32-bit guest calls allocate below 4 GiB (emu/emu_lowheap32.h): every guest where the
// i386 code runs in the processor's compatibility mode, and ppc guests on every host, as their backend runs in this
// process too. An i386 guest under FEX on aarch64 keeps the C library's heap: its X11 libraries are reached through
// the thunks of emu/emu_x11_thunks.c, which need no host heap below 4 GiB.
static inline bool mldr_lowheap32_wanted(const struct load_results* lr)
{
#if DARLING_EMU_COMPAT32
	return mldr_emulated32(lr);
#else
	return lr->emulated_ppc;
#endif
}

static inline void mldr_consider_fat_arch(
	const struct fat_arch* arch,
	cpu_type_t forced_arch,
	const uint32_t bprefs[4],
	struct fat_arch* best_arch,
	int* bpref_index)
{
	if (!forced_arch)
	{
		for (int j = 0; j < 4; j++)
		{
			if (bprefs[j] && (uint32_t)arch->cputype == bprefs[j])
			{
				if (*bpref_index == -1 || *bpref_index > j)
				{
					*best_arch = *arch;
					*bpref_index = j;
					break;
				}
			}
		}

		if (*bpref_index == -1)
		{
#if defined(__x86_64__)
			if (arch->cputype == CPU_TYPE_X86_64)
				*best_arch = *arch;
			else if (best_arch->cputype == CPU_TYPE_ANY && arch->cputype == CPU_TYPE_X86)
				*best_arch = *arch;
#elif defined(__aarch64__)
			if (arch->cputype == CPU_TYPE_ARM64)
				*best_arch = *arch;
			else if ((best_arch->cputype == CPU_TYPE_ANY || mldr_emulated_cputype32(best_arch->cputype)) &&
			         mldr_emulated_cputype64(arch->cputype))
				*best_arch = *arch;
			else if (best_arch->cputype == CPU_TYPE_ANY && mldr_emulated_cputype32(arch->cputype))
				*best_arch = *arch;
#else
#error Unsupported CPU architecture
#endif
		}
	}
	else
	{
		if (arch->cputype == forced_arch)
			*best_arch = *arch;
	}
}

#endif // _MLDR_LOADER_H_
