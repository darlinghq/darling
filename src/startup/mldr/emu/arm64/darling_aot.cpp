/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// darling-aot: translates Darling's arm64 libraries ahead of time, like Rosetta translates the system libraries once
// instead of in every program. For each library it finds the entry points without running anything (the function
// starts the linker recorded, the exported and other defined symbols, the stubs), translates what they lead to through
// direct branches and calls, and writes one file per library into <root>/private/var/db/darling-aot/<backend build>.
// The arm64 loader loads a library's file when the library is mapped at the address its translations were made for:
// dyld gives each system library the same address in every process (a slot from its install name), and dyld itself
// goes to a fixed address too.
//
// Usage: darling-aot [-v] [-a] <root> [library ...]
//   root: the Darling root (<prefix>/libexec/darling). Without libraries: dyld and the libraries Cocoa, Swift and
//   other common applications load (the frameworks in `roots` and everything they link), most used first, as far as
//   the area for translations goes; with -a every arm64 library under usr/lib and System/Library with a system
//   install name. A library is given by its path in the root (usr/lib/libobjc.A.dylib). The files share one area, whose
//   places are given out anew in each run, so the files of an earlier run are removed: with a list of libraries, only
//   those have translations afterwards.
//
// Usage: darling-aot [-v] --shared-cache <directory> <cache file>...
//   Translates the blocks that programs recorded as needed from the files of a dyld shared cache. directory: where
//   the records are and the translations go (<prefix>/private/var/db/darling-jit/<uid>).
//
// Usage: darling-aot [-v] --update <directory>
//   The same for all shared caches with records in directory, if they need it: a cache file has no translations of this
//   backend build, or its record has grown by a fifth since they were made; then only the new blocks are translated and
//   added. darlingserver runs this. Does nothing when another one is at work there or less than 2 GiB of the disk are
//   free. Afterwards the translations that other backend builds made from these caches are removed, as far as no process
//   has them mapped.

#include "emu_arm64_backend.h"
#include "DarlingDylibArena.h"
#include "emu_arm64_shared_cache.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <map>
#include <numeric>
#include <optional>
#include <string>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unordered_set>
#include <vector>

namespace {

constexpr uint32_t mh_magic_64 = 0xfeedfacf, fat_magic = 0xcafebabe, cpu_arm64 = 0x0100000c;
constexpr uint32_t mh_dylib = 6, mh_dylinker = 7;
constexpr uint32_t lc_segment_64 = 0x19, lc_id_dylib = 0xd, lc_uuid = 0x1b, lc_symtab = 0x2,
	lc_function_starts = 0x26, lc_dyld_info = 0x22, lc_dyld_info_only = 0x80000022, lc_dyld_exports_trie = 0x80000033;
constexpr uint32_t s_symbol_stubs = 0x8, s_attr_pure_instructions = 0x80000000, s_attr_some_instructions = 0x400;
// Where the arm64 loader puts dyld when the translations are on (emu_arm64_dylinker_address).
constexpr uint64_t dylinker_address = 0x200000000000ULL;

// The libraries most programs run, translated first.
const char* const priority[] = {
	"usr/lib/dyld",
	"usr/lib/system/libsystem_kernel.dylib",
	"usr/lib/system/libsystem_platform.dylib",
	"usr/lib/system/libsystem_pthread.dylib",
	"usr/lib/system/libsystem_malloc.dylib",
	"usr/lib/system/libsystem_c.dylib",
	"usr/lib/system/libdyld.dylib",
	"usr/lib/system/libsystem_blocks.dylib",
	"usr/lib/system/libdispatch.dylib",
	"usr/lib/system/libxpc.dylib",
	"usr/lib/system/libsystem_trace.dylib",
	"usr/lib/system/libsystem_info.dylib",
	"usr/lib/libobjc.A.dylib",
	"usr/lib/libc++abi.dylib",
	"usr/lib/libc++.1.dylib",
	"System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation",
	"System/Library/Frameworks/Foundation.framework/Versions/C/Foundation",
	"usr/lib/libicucore.A.dylib",
	"System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics",
	"System/Library/Frameworks/QuartzCore.framework/Versions/A/QuartzCore",
	"System/Library/Frameworks/AppKit.framework/Versions/C/AppKit",
};

// The libraries applications link directly, whose dependencies are translated with them.
const char* const roots[] = {
	"usr/lib/libSystem.B.dylib",
	"usr/lib/libobjc.A.dylib",
	"usr/lib/libc++.1.dylib",
	"System/Library/Frameworks/Cocoa.framework/Versions/A/Cocoa",
	"System/Library/Frameworks/Carbon.framework/Versions/A/Carbon",
	"System/Library/Frameworks/Security.framework/Versions/A/Security",
	"System/Library/Frameworks/SystemConfiguration.framework/Versions/A/SystemConfiguration",
	"System/Library/Frameworks/IOKit.framework/Versions/A/IOKit",
	"System/Library/Frameworks/QuartzCore.framework/Versions/A/QuartzCore",
	"System/Library/Frameworks/Metal.framework/Versions/A/Metal",
	"System/Library/Frameworks/OpenGL.framework/Versions/A/OpenGL",
	"System/Library/Frameworks/AVFoundation.framework/Versions/A/AVFoundation",
	"System/Library/Frameworks/WebKit.framework/Versions/A/WebKit",
	"usr/lib/swift/libswiftCore.dylib",
	"usr/lib/swift/libswiftFoundation.dylib",
	"usr/lib/swift/libswiftAppKit.dylib",
};

struct segment {
	std::string name;
	uint64_t vmaddr, vmsize, fileoff, filesize;
};

struct library {
	std::string relative;  // path in the root
	std::string path;
	std::string install_name;
	uint32_t filetype = 0;
	uint8_t uuid[16] = {};
	uint32_t cpusubtype = 0;
	uint64_t slice_offset = 0;
	std::vector<segment> segments;
	std::vector<uint64_t> seeds;  // unslid addresses
	std::vector<std::string> dependencies;  // install names
	uint64_t low = 0, high = 0;
	struct stat st {};
};

uint64_t read_uleb(const uint8_t*& p, const uint8_t* end)
{
	uint64_t value = 0;
	unsigned shift = 0;
	while (p < end) {
		const uint8_t b = *p++;
		if (shift < 64)
			value |= uint64_t(b & 0x7f) << shift;
		shift += 7;
		if (!(b & 0x80))
			break;
	}
	return value;
}

template<typename T>
bool get(const std::vector<uint8_t>& d, uint64_t off, T& out)
{
	if (off > d.size() || sizeof(T) > d.size() - off)
		return false;
	std::memcpy(&out, d.data() + off, sizeof(T));
	return true;
}

// Every terminal of the export trie: exported functions and resolvers (offsets from the image's base).
void walk_exports(const uint8_t* start, const uint8_t* end, const uint8_t* node, std::vector<uint64_t>& out, int depth)
{
	if (node < start || node >= end || depth > 128)
		return;
	const uint8_t* p = node;
	const uint64_t terminal_size = read_uleb(p, end);
	const uint8_t* children = p + terminal_size;
	if (terminal_size) {
		const uint64_t flags = read_uleb(p, end);
		if (flags & 0x08) {
			// re-export: no code here
		} else if (flags & 0x10) {
			out.push_back(read_uleb(p, end));  // stub
			out.push_back(read_uleb(p, end));  // resolver
		} else if ((flags & 0x03) == 0) {
			out.push_back(read_uleb(p, end));
		}
	}
	if (children >= end)
		return;
	p = children;
	const uint8_t count = *p++;
	for (unsigned i = 0; i < count && p < end; i++) {
		while (p < end && *p)
			p++;
		p++;
		const uint64_t child = read_uleb(p, end);
		walk_exports(start, end, start + child, out, depth + 1);
	}
}

bool parse(library& lib)
{
	const int fd = open(lib.path.c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return false;
	if (fstat(fd, &lib.st) != 0 || !S_ISREG(lib.st.st_mode) || lib.st.st_size < 4096) {
		close(fd);
		return false;
	}
	std::vector<uint8_t> file(static_cast<size_t>(lib.st.st_size));
	const bool read_ok = pread(fd, file.data(), file.size(), 0) == static_cast<ssize_t>(file.size());
	close(fd);
	if (!read_ok)
		return false;
	uint32_t magic;
	get(file, 0, magic);
	uint64_t base = 0;
	if (magic == __builtin_bswap32(fat_magic)) {
		uint32_t n;
		get(file, 4, n);
		n = __builtin_bswap32(n);
		bool found = false;
		for (uint32_t i = 0; i < n && i < 64; i++) {
			uint32_t f[5];
			if (!get(file, 8 + 20 * i, f))
				return false;
			if (__builtin_bswap32(f[0]) == cpu_arm64) {
				base = __builtin_bswap32(f[2]);
				found = true;
			}
		}
		if (!found)
			return false;
	}
	uint32_t h[8];
	if (!get(file, base, h) || h[0] != mh_magic_64 || h[1] != cpu_arm64 || (h[3] != mh_dylib && h[3] != mh_dylinker))
		return false;
	lib.slice_offset = base;
	lib.cpusubtype = h[2];
	lib.filetype = h[3];
	const uint32_t ncmds = h[4];
	uint64_t p = base + 32;
	uint32_t starts_off = 0, starts_size = 0, exports_off = 0, exports_size = 0;
	uint32_t symoff = 0, nsyms = 0, stroff = 0;
	struct code_section {
		uint64_t addr, size;
		uint32_t index, flags, stub_size;
	};
	std::vector<code_section> sections;
	uint32_t section_index = 0;
	for (uint32_t i = 0; i < ncmds; i++) {
		uint32_t lc[2];
		if (!get(file, p, lc) || lc[1] < 8)
			return false;
		if (lc[0] == lc_segment_64) {
			char name[17] = {};
			std::memcpy(name, file.data() + p + 8, 16);
			uint64_t v[4];
			uint32_t nsects;
			if (!get(file, p + 24, v) || !get(file, p + 64, nsects))
				return false;
			lib.segments.push_back({name, v[0], v[1], v[2], v[3]});
			for (uint32_t s = 0; s < nsects; s++) {
				const uint64_t sp = p + 72 + 80 * s;
				uint64_t addr_size[2];
				uint32_t flags, reserved2;
				if (!get(file, sp + 32, addr_size) || !get(file, sp + 64, flags) || !get(file, sp + 72, reserved2))
					return false;
				section_index++;
				if (flags & (s_attr_pure_instructions | s_attr_some_instructions))
					sections.push_back({addr_size[0], addr_size[1], section_index, flags, reserved2});
			}
		} else if (lc[0] == lc_id_dylib) {
			uint32_t off;
			get(file, p + 8, off);
			if (off < lc[1])
				lib.install_name.assign(reinterpret_cast<const char*>(file.data() + p + off),
					strnlen(reinterpret_cast<const char*>(file.data() + p + off), lc[1] - off));
		} else if (lc[0] == 0xc || lc[0] == 0x80000018 || lc[0] == 0x8000001f || lc[0] == 0x80000023) {
			// LC_LOAD_DYLIB, LC_LOAD_WEAK_DYLIB, LC_REEXPORT_DYLIB, LC_LOAD_UPWARD_DYLIB
			uint32_t off;
			get(file, p + 8, off);
			if (off < lc[1])
				lib.dependencies.emplace_back(reinterpret_cast<const char*>(file.data() + p + off),
					strnlen(reinterpret_cast<const char*>(file.data() + p + off), lc[1] - off));
		} else if (lc[0] == lc_uuid) {
			if (p + 24 <= file.size())
				std::memcpy(lib.uuid, file.data() + p + 8, 16);
		} else if (lc[0] == lc_function_starts) {
			get(file, p + 8, starts_off);
			get(file, p + 12, starts_size);
		} else if (lc[0] == lc_dyld_info || lc[0] == lc_dyld_info_only) {
			get(file, p + 40, exports_off);
			get(file, p + 44, exports_size);
		} else if (lc[0] == lc_dyld_exports_trie) {
			get(file, p + 8, exports_off);
			get(file, p + 12, exports_size);
		} else if (lc[0] == lc_symtab) {
			get(file, p + 8, symoff);
			get(file, p + 12, nsyms);
			get(file, p + 16, stroff);
		}
		p += lc[1];
	}
	static const uint8_t no_uuid[16] = {};
	if (lib.segments.empty() || std::memcmp(lib.uuid, no_uuid, 16) == 0)
		return false;
	lib.low = UINT64_MAX;
	for (const auto& s : lib.segments) {
		if (s.name == "__PAGEZERO")
			continue;
		lib.low = std::min(lib.low, s.vmaddr);
		lib.high = std::max(lib.high, s.vmaddr + s.vmsize);
	}
	const segment* text = nullptr;
	for (const auto& s : lib.segments) {
		if (s.name == "__TEXT")
			text = &s;
	}
	if (!text)
		return false;
	// LC_FUNCTION_STARTS: ULEB128 deltas from the start of __TEXT.
	if (starts_size && base + starts_off + starts_size <= file.size()) {
		const uint8_t* q = file.data() + base + starts_off;
		const uint8_t* end = q + starts_size;
		uint64_t address = text->vmaddr;
		while (q < end) {
			const uint64_t delta = read_uleb(q, end);
			if (!delta)
				break;
			address += delta;
			lib.seeds.push_back(address);
		}
	}
	if (exports_size && base + exports_off + exports_size <= file.size()) {
		std::vector<uint64_t> offsets;
		const uint8_t* start = file.data() + base + exports_off;
		walk_exports(start, start + exports_size, start, offsets, 0);
		for (uint64_t o : offsets)
			lib.seeds.push_back(text->vmaddr + o);
	}
	// Defined symbols in code sections (local functions without a function start, if any).
	for (uint32_t i = 0; i < nsyms; i++) {
		const uint64_t sp = base + symoff + uint64_t{16} * i;
		uint8_t type, sect;
		uint64_t value;
		if (!get(file, sp + 4, type) || !get(file, sp + 5, sect) || !get(file, sp + 8, value))
			break;
		if ((type & 0xe0) || (type & 0x0e) != 0x0e)
			continue;
		for (const auto& s : sections) {
			if (s.index == sect)
				lib.seeds.push_back(value);
		}
	}
	// Each stub is a block of its own (a call into another library goes through one).
	for (const auto& s : sections) {
		if ((s.flags & 0xff) == s_symbol_stubs && s.stub_size >= 4) {
			for (uint64_t a = s.addr; a + s.stub_size <= s.addr + s.size; a += s.stub_size)
				lib.seeds.push_back(a);
		}
	}
	std::sort(lib.seeds.begin(), lib.seeds.end());
	lib.seeds.erase(std::unique(lib.seeds.begin(), lib.seeds.end()), lib.seeds.end());
	(void)stroff;
	return true;
}

// Guest memory for the translator: the library's segments at their translated addresses.
struct guest_image {
	const library* lib;
	uint64_t slide;
	std::vector<uint8_t> file;
};

bool read_guest(void* context, uint64_t address, void* data, size_t size, bool)
{
	auto* g = static_cast<guest_image*>(context);
	for (const auto& s : g->lib->segments) {
		const uint64_t start = s.vmaddr + g->slide;
		if (address >= start && address - start < s.filesize && size <= s.filesize - (address - start)) {
			const uint64_t off = g->lib->slice_offset + s.fileoff + (address - start);
			if (off + size > g->file.size())
				return false;
			std::memcpy(data, g->file.data() + off, size);
			return true;
		}
	}
	return false;
}

bool write_guest(void*, uint64_t, const void*, size_t)
{
	return false;
}

darling_emu_arm64_exchange exchange_guest(void*, uint64_t, void*, const void*, size_t)
{
	return DARLING_EMU_ARM64_EXCHANGE_FAULT;
}

void find_libraries(const std::string& root, const std::string& relative, std::vector<std::string>& out)
{
	DIR* dir = opendir((root + "/" + relative).c_str());
	if (!dir)
		return;
	while (dirent* d = readdir(dir)) {
		const std::string name = d->d_name;
		if (name == "." || name == "..")
			continue;
		const std::string rel = relative + "/" + name;
		struct stat st;
		if (lstat((root + "/" + rel).c_str(), &st) != 0 || S_ISLNK(st.st_mode))
			continue;
		if (S_ISDIR(st.st_mode))
			find_libraries(root, rel, out);
		else if (S_ISREG(st.st_mode) && st.st_size >= 4096)
			out.push_back(rel);
	}
	closedir(dir);
}

// A library to translate, at the address its code will have.
struct job {
	library lib;
	uint64_t address;
};

struct outcome {
	bool finished;  // translated, or found to be impossible to translate
	long blocks;
	uint64_t file_size;
	int error;  // why its file could not be written
};

// Part of the area for translations, and of the constant pool.
struct space {
	uint64_t offset, end, pool_offset, pool_end;
};

constexpr uint64_t smallest_region = uint64_t{4} << 20;
// The translator stops when less than this may be left (aot_region_margin in darling_dynarmic.cpp, and some more).
constexpr uint64_t full_margin = uint64_t{3} << 20;

// Translates a library into the start of a space, and takes what it used away from the space.
outcome translate(darling_emu_arm64_process* process, const job& j, space& where, bool last_chance, const std::string& store,
	bool verbose)
{
	const library& lib = j.lib;
	const outcome no_room{last_chance, -1, 0, 0}, impossible{true, -1, 0, 0};
	if (where.end - where.offset < smallest_region || where.pool_end - where.pool_offset < 16)
		return no_room;
	guest_image guest{&lib, j.address - lib.low, {}};
	guest.file.resize(static_cast<size_t>(lib.st.st_size));
	const int fd = open(lib.path.c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return impossible;
	const bool complete = pread(fd, guest.file.data(), guest.file.size(), 0) == static_cast<ssize_t>(guest.file.size());
	close(fd);
	if (!complete)
		return impossible;
	const segment* text = nullptr;
	for (const auto& s : lib.segments) {
		if (s.name == "__TEXT")
			text = &s;
	}
	// The mapping the loader reports: __TEXT, from the start of the slice (the Mach-O header).
	darling_emu_arm64_image image{};
	image.address = text->vmaddr + guest.slide;
	image.size = text->filesize;
	std::memcpy(image.uuid, lib.uuid, 16);
	image.cputype = cpu_arm64;
	image.cpusubtype = lib.cpusubtype;
	image.file_offset = lib.slice_offset + text->fileoff;
	image.inode = lib.st.st_ino;
	image.file_size = static_cast<uint64_t>(lib.st.st_size);
	image.mtime_sec = lib.st.st_mtim.tv_sec;
	image.mtime_nsec = lib.st.st_mtim.tv_nsec;
	std::vector<uint64_t> seeds;
	for (uint64_t s : lib.seeds)
		seeds.push_back(s + guest.slide);

	darling_emu_arm64_memory memory{};
	memory.context = &guest;
	memory.read = read_guest;
	memory.write = write_guest;
	memory.compare_exchange = exchange_guest;
	darling_emu_arm64* cpu = darling_emu_arm64_create(process, &memory);
	if (!cpu)
		return impossible;
	darling_emu_arm64_aot_region region{};
	region.region_offset = where.offset;
	region.region_size = where.end - where.offset;
	region.pool_offset = where.pool_offset;
	region.pool_size = where.pool_end - where.pool_offset;
	const long blocks = darling_emu_arm64_aot_translate(cpu, &image, image.address, image.address + text->filesize,
		seeds.data(), seeds.size(), &region, store.c_str());
	const int error = blocks == -2 ? errno : 0;
	darling_emu_arm64_destroy(cpu);
	if (error)
		return {true, -1, 0, error};
	// Stopped early for lack of room: again where there is more, which replaces the file.
	const bool full = blocks < 0 || region.region_used + full_margin > region.region_size;
	if (full && !last_chance)
		return no_room;
	if (verbose) {
		std::printf("%s: %zu seeds, %ld blocks, code %llu KiB at +%#llx, pool %llu B, file %llu KiB\n",
			lib.relative.c_str(), seeds.size(), blocks, static_cast<unsigned long long>(region.region_used >> 10),
			static_cast<unsigned long long>(where.offset), static_cast<unsigned long long>(region.pool_used),
			static_cast<unsigned long long>(region.file_size >> 10));
		std::fflush(stdout);
	}
	if (blocks < 0)
		return impossible;
	where.offset = std::min((where.offset + region.region_used + 0xFFFF) & ~uint64_t{0xFFFF}, where.end);
	where.pool_offset = std::min((where.pool_offset + region.pool_used + 15) & ~uint64_t{15}, where.pool_end);
	return {true, blocks, region.file_size, 0};
}

bool cannot_write(const std::string& directory, int error)
{
	std::fprintf(stderr, "darling-aot: cannot write to %s: %s\n", directory.c_str(), std::strerror(error));
	return false;
}

// Makes the directory if it is missing, and tries whether files can be made in it: translating takes long, and all of
// it would be lost.
bool prepare_directory(const std::string& directory)
{
	if (mkdir(directory.c_str(), 0755) != 0 && errno != EEXIST)
		return cannot_write(directory, errno);
	const std::string probe = directory + "/.write.tmp." + std::to_string(getpid());
	const int fd = open(probe.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (fd < 0)
		return cannot_write(directory, errno);
	close(fd);
	unlink(probe.c_str());
	return true;
}

// The last part of the area is for shared caches: a process has one next to the libraries it loads.
uint64_t shared_cache_part(uint64_t whole)
{
	return whole / 4;
}

struct cache_guest {
	const uint8_t* data;
	uint64_t address, size;
};

bool read_cache(void* context, uint64_t address, void* data, size_t size, bool)
{
	const auto* g = static_cast<cache_guest*>(context);
	if (address < g->address || address - g->address > g->size || size > g->size - (address - g->address))
		return false;
	std::memcpy(data, g->data + (address - g->address), size);
	return true;
}

// Translates the recorded blocks of one cache file (its first mapping, the code) into the start of a space. With skip,
// the file with the translations is there and has what the first skip bytes of the record name: the others are added.
// full: some did not fit.
bool translate_cache_file(darling_emu_arm64_process* process, const char* path, const std::string& directory, space& where,
	bool verbose, uint64_t skip = 0, bool* full = nullptr)
{
	const int fd = open(path, O_RDONLY | O_CLOEXEC);
	darling_emu_arm64_image image;
	if (fd < 0 || !emu_arm64_describe_shared_cache(fd, &image)) {
		std::fprintf(stderr, "darling-aot: %s is not a file of an arm64 shared cache\n", path);
		if (fd >= 0)
			close(fd);
		return false;
	}
	void* const code = mmap(nullptr, image.size, PROT_READ, MAP_PRIVATE, fd, 0);
	close(fd);
	if (code == MAP_FAILED) {
		std::perror("darling-aot: mmap");
		return false;
	}

	// In the order the blocks were first needed: what does not fit is what was needed last.
	std::vector<uint64_t> seeds;
	char name[64];
	if (darling_emu_arm64_shared_cache_record_name(&image, name, sizeof(name)) > 0) {
		if (FILE* f = std::fopen((directory + "/" + name).c_str(), "rb")) {
			std::unordered_set<uint64_t> known;
			uint64_t block;
			for (uint64_t at = 0; std::fread(&block, sizeof(block), 1, f) == 1; at += sizeof(block)) {
				if (known.insert(block).second && at >= skip)
					seeds.push_back(block);
			}
			std::fclose(f);
		}
	}
	bool ok = true;
	if (!seeds.empty()) {
		cache_guest guest{static_cast<const uint8_t*>(code), image.address, image.size};
		darling_emu_arm64_memory memory{};
		memory.context = &guest;
		memory.read = read_cache;
		memory.write = write_guest;
		memory.compare_exchange = exchange_guest;
		darling_emu_arm64* cpu = darling_emu_arm64_create(process, &memory);
		darling_emu_arm64_aot_region region{};
		region.region_offset = where.offset;
		region.region_size = where.end - where.offset;
		region.pool_offset = where.pool_offset;
		region.pool_size = where.pool_end - where.pool_offset;
		region.seeds_only = 1;
		region.extend = skip != 0;
		const long blocks = cpu ? darling_emu_arm64_aot_translate(cpu, &image, image.address, image.address + image.size,
			seeds.data(), seeds.size(), &region, directory.c_str()) : -1;
		if (blocks == -2)
			cannot_write(directory, errno);
		if (cpu)
			darling_emu_arm64_destroy(cpu);
		ok = blocks > 0 || (skip && blocks == 0);
		if (full)
			*full = region.region_used + full_margin > region.region_size;
		if (ok) {
			where.offset = std::min((where.offset + region.region_used + 0xFFFF) & ~uint64_t{0xFFFF}, where.end);
			where.pool_offset = std::min((where.pool_offset + region.pool_used + 15) & ~uint64_t{15}, where.pool_end);
		}
		if (verbose || !ok)
			std::printf("%s: %zu %sblocks recorded, %ld translated, code %llu KiB, pool %llu B, file %llu KiB\n", path,
				seeds.size(), skip ? "more " : "", blocks, static_cast<unsigned long long>(region.region_used >> 10),
				static_cast<unsigned long long>(region.pool_used), static_cast<unsigned long long>(region.file_size >> 10));
	}
	munmap(code, image.size);
	return ok;
}

darling_emu_arm64_process* create_translator()
{
	return darling_emu_arm64_create_process(1, DARLING_EMU_ARM64_DIRECT_MEMORY | DARLING_EMU_ARM64_INTERPRET_COLD, 0);
}

bool shared_cache_space(darling_emu_arm64_process* process, space& where)
{
	uint64_t area = 0, pool_begin = 0, pool_end = 0;
	if (process)
		darling_emu_arm64_aot_layout(process, &area, &pool_begin, &pool_end);
	where = {(area - shared_cache_part(area)) & ~uint64_t{0xFFFF}, area,
		(pool_end - shared_cache_part(pool_end - pool_begin) + 15) & ~uint64_t{15}, pool_end};
	return area != 0;
}

// --update
constexpr uint64_t least_free_space = uint64_t{2} << 30;

struct cache_file {
	std::string stem; // <UUID>-<CPU type>
	std::string path;
	uint64_t recorded;
	int64_t modified; // translations of a cache file that was written again are not used, also with the same UUID
};

bool is_hex(const std::string& s, size_t length)
{
	return s.size() == length && s.find_first_not_of("0123456789abcdef") == std::string::npos;
}

// <UUID>-<CPU type>, the start of all the names of a cache file
bool is_stem(const std::string& s)
{
	return s.size() > 33 && s[32] == '-' && is_hex(s.substr(0, 32), 32) && is_hex(s.substr(33), s.size() - 33);
}

std::vector<std::string> names_in(const std::string& directory)
{
	std::vector<std::string> names;
	if (DIR* dir = opendir(directory.c_str())) {
		while (dirent* d = readdir(dir))
			names.emplace_back(d->d_name);
		closedir(dir);
	}
	return names;
}

// The records in directory whose cache files are still there, by cache (the file without the number a part's name ends
// in): a process maps the files of one cache, so only those share the area.
std::map<std::string, std::vector<cache_file>> recorded_caches(const std::string& directory)
{
	std::map<std::string, std::vector<cache_file>> caches;
	for (const std::string& name : names_in(directory)) {
		const std::string stem = name.substr(0, name.find('.'));
		struct stat st;
		if (name != stem + ".used" || !is_stem(stem) || lstat((directory + "/" + name).c_str(), &st) != 0 ||
			!S_ISREG(st.st_mode) || st.st_size < static_cast<off_t>(sizeof(uint64_t)))
			continue;
		char path[PATH_MAX];
		const ssize_t length = readlink((directory + "/" + stem + ".file").c_str(), path, sizeof(path));
		if (length <= 0 || length == sizeof(path))
			continue;
		const std::string file(path, static_cast<size_t>(length));
		// Still the file the record is about?
		const int fd = open(file.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
		darling_emu_arm64_image image;
		char expected[64];
		const bool same = fd >= 0 && emu_arm64_describe_shared_cache(fd, &image) &&
			darling_emu_arm64_shared_cache_record_name(&image, expected, sizeof(expected)) > 0 && name == expected;
		if (fd >= 0)
			close(fd);
		if (!same)
			continue;
		std::string cache = file;
		const size_t dot = cache.rfind('.');
		if (dot != std::string::npos && dot + 1 < cache.size() && cache.find_first_not_of("0123456789", dot + 1) == std::string::npos)
			cache.resize(dot);
		caches[cache].push_back({stem, file, static_cast<uint64_t>(st.st_size), image.mtime_sec});
	}
	for (auto& [cache, files] : caches)
		std::sort(files.begin(), files.end(), [](const cache_file& a, const cache_file& b) { return a.path < b.path; });
	return caches;
}

// What <stem>.size says about the translations of a cache file: the size of the record they were made from, and their
// place, with the room to add more.
struct translated_part {
	uint64_t recorded;
	space where;
};

// Nothing if there are no translations, or they are for another version of the cache file.
std::optional<translated_part> read_translated(const std::string& store, const cache_file& file)
{
	if (access((store + "/" + file.stem + ".aot").c_str(), F_OK) != 0)
		return std::nullopt;
	FILE* const f = std::fopen((store + "/" + file.stem + ".size").c_str(), "r");
	if (!f)
		return std::nullopt;
	unsigned long long size = 0, offset = 0, end = 0, pool_offset = 0, pool_end = 0;
	long long modified = 0;
	const bool known = std::fscanf(f, "%llu %lld %llu %llu %llu %llu", &size, &modified, &offset, &end, &pool_offset, &pool_end) == 6;
	std::fclose(f);
	if (!known || !size || modified != file.modified)
		return std::nullopt;
	return translated_part{size, {offset, end, pool_offset, pool_end}};
}

bool has_grown(const cache_file& file, const translated_part& part)
{
	return file.recorded > part.recorded + part.recorded / 5;
}

// The files of a cache have places next to each other in the area. Each gets a part of it as big as its record's part of
// all records, so that new blocks can be added to every file for as long as possible.
std::vector<space> share_space(const space& all, const std::vector<cache_file>& files)
{
	constexpr uint64_t least_code = 2 * smallest_region, least_pool = 4096;
	const uint64_t n = files.size();
	uint64_t records = 0;
	for (const auto& file : files)
		records += file.recorded;
	const auto share = [&](uint64_t size, uint64_t least, uint64_t recorded) {
		return size > least * n ? least + static_cast<uint64_t>(static_cast<double>(size - least * n) * recorded / records) : size / n;
	};
	std::vector<space> parts;
	space next = all;
	for (const auto& file : files) {
		space part = next;
		part.end = std::min((next.offset + share(all.end - all.offset, least_code, file.recorded)) & ~uint64_t{0xFFFF}, all.end);
		part.pool_end = std::min((next.pool_offset + share(all.pool_end - all.pool_offset, least_pool, file.recorded)) & ~uint64_t{15}, all.pool_end);
		next.offset = part.end;
		next.pool_offset = part.pool_end;
		parts.push_back(part);
	}
	return parts;
}

bool remember_record(const std::string& store, const cache_file& file, const space& where)
{
	const std::string path = store + "/" + file.stem + ".size", temporary = path + ".tmp." + std::to_string(getpid());
	FILE* const f = std::fopen(temporary.c_str(), "w");
	if (!f)
		return cannot_write(store, errno);
	const bool written = std::fprintf(f, "%llu %lld %llu %llu %llu %llu\n", static_cast<unsigned long long>(file.recorded),
		static_cast<long long>(file.modified), static_cast<unsigned long long>(where.offset), static_cast<unsigned long long>(where.end),
		static_cast<unsigned long long>(where.pool_offset), static_cast<unsigned long long>(where.pool_end)) > 0;
	if (std::fclose(f) != 0 || !written || std::rename(temporary.c_str(), path.c_str()) != 0) {
		cannot_write(store, errno);
		unlink(temporary.c_str());
		return false;
	}
	return true;
}

// Whether name is a file --update makes: <stem>.aot, <stem>.size and their temporary files.
bool is_own_file(const std::string& name, bool temporary_only)
{
	const std::string stem = name.substr(0, name.find('.'));
	if (!is_stem(stem))
		return false;
	for (const char* suffix : {".aot", ".size"}) {
		const std::string path = stem + suffix;
		if (name == path)
			return !temporary_only;
		const std::string start = path + ".tmp.";
		if (name.compare(0, start.size(), start) == 0 && name.size() > start.size() &&
			name.find_first_not_of("0123456789", start.size()) == std::string::npos)
			return true;
	}
	return false;
}

// What an update that was stopped left behind, and everything other backend builds made. Processes of an older build
// may still run. That does no harm: a process opens a file once, when it maps the cache, and what it mapped stays its
// own when the name goes. One that maps a cache only later finds no file and translates what it runs.
void remove_old_files(const std::string& directory, const std::string& build, bool verbose)
{
	for (const std::string& other : names_in(directory)) {
		if (!is_hex(other, 16))
			continue;
		const std::string store = directory + "/" + other;
		struct stat st;
		if (lstat(store.c_str(), &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != geteuid())
			continue;
		const bool current = other == build;
		for (const std::string& name : names_in(store)) {
			if (is_own_file(name, current) && unlink((store + "/" + name).c_str()) == 0 && verbose)
				std::printf("removed %s/%s\n", other.c_str(), name.c_str());
		}
		if (!current)
			rmdir(store.c_str()); // unless there is more in it
	}
}

int update(const std::string& directory, bool verbose)
{
	// Only the user's own private directory, as the loader wants it
	struct stat st;
	if (lstat(directory.c_str(), &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != geteuid() || (st.st_mode & 077)) {
		std::fprintf(stderr, "darling-aot: %s is not a private directory of this user\n", directory.c_str());
		return 1;
	}
	const int lock = open((directory + "/.update").c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB) != 0) {
		if (verbose)
			std::printf("darling-aot: another update is at work in %s\n", directory.c_str());
		if (lock >= 0)
			close(lock);
		return lock >= 0 ? 0 : 1;
	}
	char build[32];
	if (darling_emu_arm64_aot_build_name(build, sizeof(build)) <= 0)
		return 1;
	const std::string store = directory + "/" + build;
	remove_old_files(directory, build, verbose);
	bool ok = true;
	for (const auto& [cache, files] : recorded_caches(directory)) {
		std::vector<translated_part> parts;
		bool grown = false;
		for (const auto& file : files) {
			if (const auto part = read_translated(store, file)) {
				grown = grown || has_grown(file, *part);
				parts.push_back(*part);
			}
		}
		if (parts.size() == files.size() && !grown)
			continue;
		struct statvfs disk;
		if (statvfs(directory.c_str(), &disk) != 0 || uint64_t{disk.f_bavail} * disk.f_frsize < least_free_space) {
			if (verbose)
				std::printf("darling-aot: not enough free space for translations\n");
			break;
		}
		if (!prepare_directory(store))
			return 1;
		darling_emu_arm64_process* const process = create_translator();
		space where;
		if (!shared_cache_space(process, where))
			return 1;
		// Only what is new, unless a file has no translations yet. When a file's part is full and would now be a quarter
		// bigger, all are made again, with new parts.
		const std::vector<space> spaces = share_space(where, files);
		bool again = parts.size() != files.size();
		for (size_t i = 0; i < files.size() && !again; i++) {
			space part = parts[i].where;
			bool full = false;
			if (has_grown(files[i], parts[i])) {
				again = !translate_cache_file(process, files[i].path.c_str(), directory, part, verbose, parts[i].recorded, &full) ||
					!remember_record(store, files[i], parts[i].where);
			}
			again = again || (full && (spaces[i].end - spaces[i].offset) / 5 > (parts[i].where.end - parts[i].where.offset) / 4);
		}
		if (again) {
			for (size_t i = 0; i < files.size(); i++) {
				space part = spaces[i];
				ok = translate_cache_file(process, files[i].path.c_str(), directory, part, verbose) && remember_record(store, files[i], spaces[i]) && ok;
			}
		}
		darling_emu_arm64_destroy_process(process);
	}
	close(lock);
	return ok ? 0 : 1;
}

int remove_entry(const char* path, const struct stat*, int, struct FTW*)
{
	return remove(path);
}

} // namespace

int main(int argc, char** argv)
{
	bool verbose = false, all = false, shared_cache = false, update_all = false;
	long workers = std::clamp(sysconf(_SC_NPROCESSORS_ONLN), 1L, 8L);
	int arg = 1;
	for (; arg < argc && argv[arg][0] == '-'; arg++) {
		if (std::strcmp(argv[arg], "-v") == 0)
			verbose = true;
		else if (std::strcmp(argv[arg], "-a") == 0)
			all = true;
		else if (std::strcmp(argv[arg], "--shared-cache") == 0)
			shared_cache = true;
		else if (std::strcmp(argv[arg], "--update") == 0)
			update_all = true;
		else if (std::strncmp(argv[arg], "-j", 2) == 0 && std::atol(argv[arg] + 2) > 0)
			workers = std::min(std::atol(argv[arg] + 2), 16L);  // a part still has room for the biggest library
		else
			arg = argc;
	}
	if (arg >= argc) {
		std::fprintf(stderr, "usage: %s [-v] [-a] [-jN] <darling root> [library ...]\n       %s [-v] --shared-cache <directory> <cache file>...\n       %s [-v] --update <directory>\n"
			"The first form replaces all translations of the root: with a list, only those libraries have some afterwards.\n",
			argv[0], argv[0], argv[0]);
		return 2;
	}
	if (update_all)
		return update(argv[arg], verbose);
	if (shared_cache) {
		const std::string directory = argv[arg++];
		darling_emu_arm64_process* process = create_translator();
		space where;
		if (!shared_cache_space(process, where) || arg >= argc) {
			std::fprintf(stderr, "darling-aot: no cache file given, or no ahead-of-time translations here\n");
			return 1;
		}
		char build[32];
		if (darling_emu_arm64_aot_build_name(build, sizeof(build)) <= 0 || !prepare_directory(directory + "/" + build))
			return 1;
		bool ok = true;
		for (; arg < argc; arg++)
			ok = translate_cache_file(process, argv[arg], directory, where, verbose) && ok;
		darling_emu_arm64_destroy_process(process);
		return ok ? 0 : 1;
	}
	const std::string root = argv[arg++];
	std::vector<std::string> names(argv + arg, argv + argc);
	const bool explicit_list = !names.empty();
	if (!explicit_list && all) {
		find_libraries(root, "usr/lib", names);
		find_libraries(root, "System/Library", names);
		std::sort(names.begin(), names.end());
	} else if (!explicit_list) {
		// The roots and every library they load, directly or not
		names.push_back("usr/lib/dyld");
		std::vector<std::string> queue(std::begin(roots), std::end(roots));
		for (size_t i = 0; i < queue.size(); i++) {
			if (std::find(names.begin(), names.end(), queue[i]) != names.end())
				continue;
			library lib;
			lib.path = root + "/" + queue[i];
			if (!parse(lib))
				continue;
			names.push_back(queue[i]);
			for (const auto& d : lib.dependencies) {
				if (d.size() > 1 && d[0] == '/')
					queue.push_back(d.substr(1));
			}
		}
	}
	if (!explicit_list) {
		// The most used first: the area for translations may not hold all of them.
		std::vector<std::string> ordered;
		for (const char* p : priority) {
			if (std::find(names.begin(), names.end(), p) != names.end())
				ordered.push_back(p);
		}
		for (const auto& n : names) {
			if (std::find(ordered.begin(), ordered.end(), n) == ordered.end())
				ordered.push_back(n);
		}
		names = std::move(ordered);
	}

	darling_emu_arm64_process* process = create_translator();
	uint64_t area = 0, pool_begin = 0, pool_end = 0;
	if (process)
		darling_emu_arm64_aot_layout(process, &area, &pool_begin, &pool_end);
	area -= shared_cache_part(area);
	pool_end = pool_end - (shared_cache_part(pool_end - pool_begin) & ~uint64_t{15});
	char build[32];
	if (!area || darling_emu_arm64_aot_build_name(build, sizeof(build)) <= 0) {
		std::fprintf(stderr, "darling-aot: the arm64 backend cannot make ahead-of-time translations here\n");
		return 1;
	}
	std::string store = root + "/private";
	for (const char* part : {"/var", "/db", "/darling-aot"}) {
		mkdir(store.c_str(), 0755);
		store += part;
	}
	if (!prepare_directory(store))
		return 1;
	// Translations of other backend builds are never loaded again.
	if (DIR* dir = opendir(store.c_str())) {
		std::vector<std::string> stale;
		while (dirent* d = readdir(dir)) {
			if (d->d_name[0] != '.' && std::strcmp(d->d_name, build) != 0)
				stale.push_back(store + "/" + d->d_name);
		}
		closedir(dir);
		for (const auto& s : stale)
			nftw(s.c_str(), remove_entry, 16, FTW_DEPTH | FTW_PHYS);
	}
	const std::string current = store + "/" + build;
	// The libraries' places in the area are given out again from the start.
	if (access(current.c_str(), F_OK) == 0)
		nftw(current.c_str(), remove_entry, 16, FTW_DEPTH | FTW_PHYS);
	if (!prepare_directory(current))
		return 1;

	const auto t0 = std::chrono::steady_clock::now();
	std::vector<job> jobs;
	std::vector<std::array<uint8_t, 16>> known;
	for (const auto& name : names) {
		job j;
		j.lib.relative = name;
		j.lib.path = root + "/" + name;
		if (!parse(j.lib))
			continue;
		// A file reached under two names is translated once.
		std::array<uint8_t, 16> uuid;
		std::memcpy(uuid.data(), j.lib.uuid, 16);
		if (std::find(known.begin(), known.end(), uuid) != known.end())
			continue;
		known.push_back(uuid);
		if (j.lib.filetype == mh_dylinker) {
			if (name != "usr/lib/dyld")
				continue;
			j.address = dylinker_address;
		} else {
			// The slot dyld gives the library first (DarlingDylibArena.h); another one only on a collision.
			j.address = darling_dylib_system_slot(j.lib.install_name.c_str(), j.lib.high - j.lib.low, 0);
			if (!darling_dylib_is_system(j.lib.install_name.c_str()) || !j.address)
				continue;
		}
		jobs.push_back(std::move(j));
	}

	// Each worker process has an equal part of the area. The biggest libraries first, each to the worker with the least
	// to do; one that does not fit the rest of its worker's part is translated at the end, in the largest space left.
	workers = std::clamp<long>(workers, 1, std::max<long>(1, static_cast<long>(jobs.size())));
	void* const mapping = mmap(nullptr, workers * sizeof(space) + jobs.size() * sizeof(outcome), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	if (mapping == MAP_FAILED) {
		std::perror("darling-aot: mmap");
		return 1;
	}
	auto* const spaces = static_cast<space*>(mapping);
	auto* const outcomes = reinterpret_cast<outcome*>(spaces + workers);
	const uint64_t part = (area / workers) & ~uint64_t{0xFFFF};
	const uint64_t pool_part = ((pool_end - pool_begin) / workers) & ~uint64_t{15};
	for (long w = 0; w < workers; w++)
		spaces[w] = {part * w, part * (w + 1), pool_begin + pool_part * w, pool_begin + pool_part * (w + 1)};
	if (workers > 1) {
		std::vector<size_t> by_size(jobs.size());
		std::iota(by_size.begin(), by_size.end(), size_t{0});
		std::stable_sort(by_size.begin(), by_size.end(), [&](size_t a, size_t b) {
			return jobs[a].lib.seeds.size() > jobs[b].lib.seeds.size();
		});
		std::vector<std::vector<size_t>> work(workers);
		std::vector<uint64_t> load(workers);
		for (size_t n : by_size) {
			const size_t w = std::min_element(load.begin(), load.end()) - load.begin();
			work[w].push_back(n);
			load[w] += jobs[n].lib.seeds.size();
		}
		std::fflush(stdout);
		std::vector<pid_t> children;
		for (long w = 0; w < workers; w++) {
			const pid_t pid = fork();
			if (pid == 0) {
				darling_emu_arm64_process* const own = create_translator();
				uint64_t own_area = 0, own_begin = 0, own_end = 0;
				if (own)
					darling_emu_arm64_aot_layout(own, &own_area, &own_begin, &own_end);
				// The same layout as in the parent, before it took the part for shared caches off
				if (own_area - shared_cache_part(own_area) != area || own_begin != pool_begin ||
					own_end - (shared_cache_part(own_end - own_begin) & ~uint64_t{15}) != pool_end)
					_exit(1);
				for (size_t n : work[w])
					outcomes[n] = translate(own, jobs[n], spaces[w], false, store, verbose);
				_exit(0);
			}
			if (pid > 0)
				children.push_back(pid);
		}
		for (pid_t pid : children) {
			while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {
			}
		}
	}
	unsigned done = 0, unwritten = 0;
	uint64_t total_blocks = 0, total_bytes = 0;
	for (size_t n = 0; n < jobs.size(); n++) {
		outcome& o = outcomes[n];
		if (!o.finished) {
			// Also the work of a worker that could not be started or ended early
			space& largest = *std::max_element(spaces, spaces + workers, [](const space& a, const space& b) {
				return a.end - a.offset < b.end - b.offset;
			});
			o = translate(process, jobs[n], largest, true, store, verbose);
		}
		if (o.error) {
			unwritten++;
			std::fprintf(stderr, "darling-aot: %s: %s\n", jobs[n].lib.relative.c_str(), std::strerror(o.error));
		}
		if (o.blocks > 0) {
			done++;
			total_blocks += static_cast<uint64_t>(o.blocks);
			total_bytes += o.file_size;
		}
	}
	const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	std::printf("darling-aot: %u libraries, %llu blocks, %llu MiB in %s, %.1f s\n", done,
		static_cast<unsigned long long>(total_blocks), static_cast<unsigned long long>(total_bytes >> 20),
		current.c_str(), seconds);
	darling_emu_arm64_destroy_process(process);
	if (unwritten) {
		std::fprintf(stderr, "darling-aot: the translations of %u libraries could not be written to %s\n", unwritten, current.c_str());
		return 1;
	}
	return 0;
}
