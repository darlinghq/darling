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
//   install name. A library is given by its path in the root (usr/lib/libobjc.A.dylib).

#include "emu_arm64_backend.h"
#include "DarlingDylibArena.h"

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
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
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

int remove_entry(const char* path, const struct stat*, int, struct FTW*)
{
	return remove(path);
}

} // namespace

int main(int argc, char** argv)
{
	bool verbose = false, all = false;
	int arg = 1;
	for (; arg < argc && argv[arg][0] == '-'; arg++) {
		if (std::strcmp(argv[arg], "-v") == 0)
			verbose = true;
		else if (std::strcmp(argv[arg], "-a") == 0)
			all = true;
		else
			arg = argc;
	}
	if (arg >= argc) {
		std::fprintf(stderr, "usage: %s [-v] [-a] <darling root> [library ...]\n", argv[0]);
		return 2;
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

	darling_emu_arm64_process* process = darling_emu_arm64_create_process(1,
		DARLING_EMU_ARM64_DIRECT_MEMORY | DARLING_EMU_ARM64_INTERPRET_COLD, 0);
	uint64_t area = 0, pool_begin = 0, pool_end = 0;
	if (process)
		darling_emu_arm64_aot_layout(process, &area, &pool_begin, &pool_end);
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
	mkdir(store.c_str(), 0755);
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

	const auto t0 = std::chrono::steady_clock::now();
	uint64_t region_offset = 0, pool_offset = pool_begin, total_blocks = 0, total_bytes = 0;
	unsigned done = 0;
	std::vector<std::array<uint8_t, 16>> translated;
	for (const auto& name : names) {
		library lib;
		lib.relative = name;
		lib.path = root + "/" + name;
		if (!parse(lib))
			continue;
		// A file reached under two names is translated once.
		std::array<uint8_t, 16> uuid;
		std::memcpy(uuid.data(), lib.uuid, 16);
		if (std::find(translated.begin(), translated.end(), uuid) != translated.end())
			continue;
		translated.push_back(uuid);
		uint64_t address;
		if (lib.filetype == mh_dylinker) {
			if (name != "usr/lib/dyld")
				continue;
			address = dylinker_address;
		} else {
			// The slot dyld gives the library first (DarlingDylibArena.h); another one only on a collision.
			address = darling_dylib_system_slot(lib.install_name.c_str(), lib.high - lib.low, 0);
			if (!darling_dylib_is_system(lib.install_name.c_str()) || !address)
				continue;
		}
		guest_image guest{&lib, address - lib.low, {}};
		guest.file.resize(static_cast<size_t>(lib.st.st_size));
		const int fd = open(lib.path.c_str(), O_RDONLY | O_CLOEXEC);
		if (fd < 0 || pread(fd, guest.file.data(), guest.file.size(), 0) != static_cast<ssize_t>(guest.file.size())) {
			if (fd >= 0)
				close(fd);
			continue;
		}
		close(fd);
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
			break;
		darling_emu_arm64_aot_region region{};
		region.region_offset = region_offset;
		region.region_size = area - region_offset;
		region.pool_offset = pool_offset;
		region.pool_size = pool_end - pool_offset;
		const long blocks = region.region_size >= (uint64_t{4} << 20) && region.pool_size >= 16 ?
			darling_emu_arm64_aot_translate(cpu, &image, image.address, image.address + text->filesize, seeds.data(),
				seeds.size(), &region, store.c_str()) : -1;
		darling_emu_arm64_destroy(cpu);
		if (verbose)
			std::printf("%s: %zu seeds, %ld blocks, code %llu KiB at +%#llx, pool %llu B, file %llu KiB\n", name.c_str(),
				seeds.size(), blocks, static_cast<unsigned long long>(region.region_used >> 10),
				static_cast<unsigned long long>(region_offset), static_cast<unsigned long long>(region.pool_used),
				static_cast<unsigned long long>(region.file_size >> 10));
		if (blocks < 0) {
			if (region.region_size < (uint64_t{8} << 20))
				break;  // the area is full
			continue;
		}
		done++;
		total_blocks += static_cast<uint64_t>(blocks);
		total_bytes += region.file_size;
		region_offset = (region_offset + region.region_used + 0xFFFF) & ~uint64_t{0xFFFF};
		pool_offset = (pool_offset + region.pool_used + 15) & ~uint64_t{15};
		if (area - region_offset < (uint64_t{4} << 20))
			break;
	}
	const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	std::printf("darling-aot: %u libraries, %llu blocks, %llu MiB in %s, %.1f s\n", done,
		static_cast<unsigned long long>(total_blocks), static_cast<unsigned long long>(total_bytes >> 20),
		current.c_str(), seconds);
	darling_emu_arm64_destroy_process(process);
	return 0;
}
