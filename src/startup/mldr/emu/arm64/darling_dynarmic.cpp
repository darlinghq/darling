/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "darling_debug.h"
#include "emu_arm64_backend.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <array>
#include <atomic>
#include <ctime>
#include <map>
#include <mutex>
#include <unordered_set>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <dirent.h>
#include <elf.h>
#include <fcntl.h>
#include <link.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include <dynarmic/interface/A64/a64.h>
#include <dynarmic/interface/exclusive_monitor.h>

namespace A64 = Dynarmic::A64;

namespace {

// CNTVCT_EL0 and CNTPCT_EL0 count CLOCK_MONOTONIC at 24 MHz, the rate of Apple silicon's counter and of the arm64 mach
// timebase (125/3 ns per tick): mach_absolute_time() reads the counter (the commpage's USER_TIMEBASE).
constexpr uint32_t counter_frequency = 24000000;
static_assert(uint64_t{counter_frequency} * 125 == uint64_t{1000000000} * 3);
constexpr size_t instruction_cache_line = 64;
// darling_emu_arm64::fetch: instructions read at once, and the smallest page the guest's mappings are made of
constexpr size_t fetch_window = 256;
constexpr size_t fetch_page = 4096;
constexpr auto interrupt_halt = Dynarmic::HaltReason::UserDefined2;
// A CPU whose translation left the shared cache nearly full stops with this, and every CPU of the process
// stops until the cache is emptied (reset_shared_code).
constexpr auto code_low_halt = Dynarmic::HaltReason::UserDefined3;
constexpr size_t default_private_cache = 128 * 1024 * 1024;
// One cache for every thread of a process. Translations are never freed while a thread could be running them, so
// the cache only empties when it is full (rarely: a Cocoa application's start-up translates some tens of MiB).
constexpr size_t default_shared_cache = 512 * 1024 * 1024;
// DARLING_EMU_ARM64_INTERPRET_COLD: how many times a block runs in the interpreter before it is translated.
constexpr size_t interpret_threshold = 16;
// Below 8 MiB Dynarmic's own prelude and safety margin take too much of a cache.
constexpr size_t minimum_cache = 8 * 1024 * 1024;

// Free space at which the shared cache is reset: enough for the blocks every thread may still translate before it
// sees the halt, well above the 1 MiB at which Dynarmic gives up.
size_t low_water_for(size_t cache_size)
{
	return std::max<size_t>(cache_size / 8, 2 * 1024 * 1024);
}

// Persistent translation cache (darling_emu_arm64_cache_open).
// The files of a cache directory may take this much; beyond it the least recently used ones are removed.
constexpr uint64_t cache_directory_limit = uint64_t{1} << 30;
// A file is written again only when at least this many blocks that could be saved were translated since it was read
// or last written.
constexpr uint64_t save_threshold = 64;
// While the program runs, it saves its cache at these times too: many programs never exit by themselves.
constexpr int64_t first_save_delay = int64_t{20} * 1000000000;
constexpr int64_t save_interval = int64_t{60} * 1000000000;
// Blocks of a shared cache that has no translations yet are recorded sooner: they can be made while programs still start.
constexpr int64_t record_interval = int64_t{3} * 1000000000;
// A program that started before the translations of its shared cache were made or extended takes the new ones: it looks
// for them at these times, if it translated at least this many blocks of the cache itself. They have to have so many of
// these blocks, and at most one in so many of them may be missing: it has to translate that one again.
constexpr int64_t adoption_interval = int64_t{10} * 1000000000;
constexpr size_t adoption_threshold = 4096;
constexpr size_t adoption_missing = 5;
constexpr char cache_magic[8] = {'D', 'A', 'R', 'L', 'J', 'C', '0', '2'};
constexpr char cache_suffix[] = ".jit";

// Ahead-of-time translations (darling_emu_arm64_aot_translate): address space below the shared cache for the regions of
// translated libraries, each at the offset the builder gave it. 1 GiB keeps every region within 32-bit displacements of
// the whole cache.
constexpr size_t image_area_size = size_t{1} << 30;
constexpr char aot_magic[8] = {'D', 'A', 'R', 'L', 'A', 'O', 'T', '2'};
constexpr char aot_suffix[] = ".aot";
// The builder leaves this much of a region unused: a translation needs up to 1 MiB of room.
constexpr uint64_t aot_region_margin = uint64_t{2} << 20;
// Where the region starts in a file: its code is mapped from page offsets.
constexpr uint64_t aot_region_offset = 4096;

struct aot_file_header {
	char magic[8];
	uint32_t abi_version;
	uint32_t reserved;
	uint64_t build_id;
	uint64_t config_hash;
	// The mapping the translations were made for, and the guest code they cover.
	darling_emu_arm64_image image;
	uint64_t code_start;
	uint64_t code_end;
	// A64::Jit::SaveImageRegion's data follows, from aot_region_offset on.
};
static_assert(sizeof(aot_file_header) <= aot_region_offset);

static_assert(sizeof(darling_emu_arm64_image) == 80, "darling_emu_arm64_image has no padding (it is compared bytewise)");

struct cache_file_header {
	char magic[8];
	uint32_t abi_version;
	uint32_t image_count;
	uint64_t build_id;
	uint64_t config_hash;
	darling_emu_arm64_image main;
	// image_count darling_emu_arm64_image records follow, then the translations (A64::Jit::SaveImageCache).
};

// FNV-1a: names and keys, over a few hundred bytes.
uint64_t hash_bytes(const void* data, size_t size, uint64_t hash = 0xcbf29ce484222325ull)
{
	for (size_t i = 0; i < size; ++i)
		hash = (hash ^ static_cast<const uint8_t*>(data)[i]) * 0x100000001b3ull;
	return hash;
}

template<typename T>
void hash_value(uint64_t& hash, const T& value)
{
	hash = hash_bytes(&value, sizeof(value), hash);
}

int64_t monotonic_now()
{
	timespec ts{};
	clock_gettime(CLOCK_MONOTONIC_COARSE, &ts);
	return int64_t{ts.tv_sec} * 1000000000 + ts.tv_nsec;
}

bool same_image(const darling_emu_arm64_image& a, const darling_emu_arm64_image& b)
{
	return std::memcmp(&a, &b, sizeof(a)) == 0;
}

// The GNU build ID of this library: translated code depends on the translator and the backend, so a cache file is
// only read by the build that wrote it.
int find_build_id(dl_phdr_info* info, size_t, void* data)
{
	auto* id = static_cast<uint64_t*>(data);
	const auto self = reinterpret_cast<ElfW(Addr)>(&darling_emu_arm64_abi_version);
	bool contains = false;
	for (ElfW(Half) i = 0; i < info->dlpi_phnum; ++i) {
		const auto& ph = info->dlpi_phdr[i];
		if (ph.p_type == PT_LOAD && self >= info->dlpi_addr + ph.p_vaddr && self < info->dlpi_addr + ph.p_vaddr + ph.p_memsz)
			contains = true;
	}
	if (!contains)
		return 0;
	for (ElfW(Half) i = 0; i < info->dlpi_phnum; ++i) {
		const auto& ph = info->dlpi_phdr[i];
		if (ph.p_type != PT_NOTE)
			continue;
		auto* p = reinterpret_cast<const uint8_t*>(info->dlpi_addr + ph.p_vaddr);
		const auto* end = p + ph.p_memsz;
		while (p + sizeof(ElfW(Nhdr)) <= end) {
			ElfW(Nhdr) note;
			std::memcpy(&note, p, sizeof(note));
			const uint8_t* name = p + sizeof(note);
			const uint8_t* desc = name + ((note.n_namesz + 3) & ~3u);
			if (desc + note.n_descsz > end)
				break;
			if (note.n_type == NT_GNU_BUILD_ID && note.n_namesz == 4 && std::memcmp(name, "GNU", 4) == 0 && note.n_descsz) {
				*id = hash_bytes(desc, note.n_descsz) | 1;
				return 1;
			}
			p = desc + ((note.n_descsz + 3) & ~3u);
		}
	}
	return 1;
}

uint64_t backend_build_id()
{
	static const uint64_t id = [] {
		uint64_t found = 0;
		dl_iterate_phdr(find_build_id, &found);
		return found;
	}();
	return id;
}

// Removes the least recently used cache files (and temporary files left by processes that died while saving) until
// the directory's files fit in cache_directory_limit. keep is the file just written.
void trim_cache_directory(const std::string& directory, const std::string& keep)
{
	DIR* dir = opendir(directory.c_str());
	if (!dir)
		return;
	struct entry {
		std::string name;
		int64_t mtime;
		uint64_t size;
	};
	std::vector<entry> files;
	uint64_t total = 0;
	const int64_t now = time(nullptr);
	while (dirent* d = readdir(dir)) {
		const std::string name = d->d_name;
		struct stat st;
		if (name == "." || name == ".." || fstatat(dirfd(dir), d->d_name, &st, AT_SYMLINK_NOFOLLOW) != 0 ||
			!S_ISREG(st.st_mode) || st.st_uid != geteuid())
			continue;
		if (name[0] == '.') {
			if (st.st_mtime < now - 3600)
				unlinkat(dirfd(dir), d->d_name, 0);
			continue;
		}
		if (name.size() <= sizeof(cache_suffix) - 1 || name.compare(name.size() - (sizeof(cache_suffix) - 1),
				std::string::npos, cache_suffix) != 0)
			continue;
		total += static_cast<uint64_t>(st.st_size);
		if (name != keep)
			files.push_back({name, st.st_mtime, static_cast<uint64_t>(st.st_size)});
	}
	std::sort(files.begin(), files.end(), [](const entry& a, const entry& b) { return a.mtime < b.mtime; });
	for (const auto& f : files) {
		if (total <= cache_directory_limit)
			break;
		if (unlinkat(dirfd(dir), f.name.c_str(), 0) == 0)
			total -= f.size;
	}
	closedir(dir);
}

} // namespace

struct darling_emu_arm64;

namespace {

// Ahead-of-time translations of libraries (one file per library, darling_emu_arm64_aot_open).
struct aot_store {
	std::string directory;
	uint64_t build_id = 0;
	uint64_t config_hash = 0;
	// Which file it is: one with more translations replaces it, and is another inode.
	struct file_identity {
		dev_t device = 0;
		ino_t inode = 0;
		int64_t changed = 0;

		bool operator==(const file_identity&) const = default;
	};
	struct entry {
		bool loaded = false;
		aot_file_header header{};
		file_identity file;
	};
	// Shared caches: where the user's processes record the blocks they needed and find the translations made from the
	// records (darling_emu_arm64_shared_cache_open), and the caches this process mapped.
	std::string shared_directory;
	std::vector<darling_emu_arm64_image> shared_caches;
	// The blocks this process had translated itself when it last wrote records, and one writer of them at a time.
	uint64_t recorded_growth = 0;
	std::mutex record_mutex;
	// When to record next, until the program's cache is first saved, which records too
	std::atomic<int64_t> next_record{INT64_MAX};
	// When to look for newer translations of the shared caches next. Not any more once code of one of them was changed
	// or something else was mapped there: translations from a file would not notice.
	std::atomic<int64_t> next_adoption{INT64_MAX};
	std::atomic<bool> shared_cache_changed{false};
	// By UUID and CPU type: looked up once per process.
	std::map<std::array<uint8_t, 20>, entry> seen;
	std::mutex mutex;
	std::atomic<uint64_t> regions{0};
	std::atomic<uint64_t> blocks{0};
	std::atomic<uint64_t> activated{0};
};

// The CPU running on this thread (inside darling_emu_arm64_run). The callbacks are one object per process, which the
// translated code of every CPU calls, so they find the CPU's own state here.
// Initial-exec: every callback and every run reads it, and a dynamic TLS access calls __tls_get_addr each time. The
// library is loaded when the loader starts, so the few bytes come from the static TLS reserve.
thread_local darling_emu_arm64* running_cpu __attribute__((tls_model("initial-exec"))) = nullptr;

// Translations shared by several CPUs reach the reservation monitor through the running CPU's state, which Dynarmic
// supports only for exclusive accesses that go to memory directly.
bool shares_code(uint32_t flags)
{
	return (flags & DARLING_EMU_ARM64_DIRECT_MEMORY) && !(flags & DARLING_EMU_ARM64_PRIVATE_CODE);
}

class Callbacks final : public A64::UserCallbacks {
public:
	explicit Callbacks(darling_emu_arm64_process& process) : process(process) {}

	std::optional<uint32_t> MemoryReadCode(uint64_t address) override;

	uint8_t MemoryRead8(uint64_t addr) override { return read<uint8_t>(addr); }
	uint16_t MemoryRead16(uint64_t addr) override { return read<uint16_t>(addr); }
	uint32_t MemoryRead32(uint64_t addr) override { return read<uint32_t>(addr); }
	uint64_t MemoryRead64(uint64_t addr) override { return read<uint64_t>(addr); }
	A64::Vector MemoryRead128(uint64_t addr) override { return read<A64::Vector>(addr); }

	void MemoryWrite8(uint64_t addr, uint8_t value) override { write(addr, value); }
	void MemoryWrite16(uint64_t addr, uint16_t value) override { write(addr, value); }
	void MemoryWrite32(uint64_t addr, uint32_t value) override { write(addr, value); }
	void MemoryWrite64(uint64_t addr, uint64_t value) override { write(addr, value); }
	void MemoryWrite128(uint64_t addr, A64::Vector value) override { write(addr, value); }

	bool MemoryWriteExclusive8(uint64_t addr, uint8_t value, uint8_t expected) override
	{
		return exchange(addr, value, expected);
	}
	bool MemoryWriteExclusive16(uint64_t addr, uint16_t value, uint16_t expected) override
	{
		return exchange(addr, value, expected);
	}
	bool MemoryWriteExclusive32(uint64_t addr, uint32_t value, uint32_t expected) override
	{
		return exchange(addr, value, expected);
	}
	bool MemoryWriteExclusive64(uint64_t addr, uint64_t value, uint64_t expected) override
	{
		return exchange(addr, value, expected);
	}
	bool MemoryWriteExclusive128(uint64_t addr, A64::Vector value, A64::Vector expected) override
	{
		return exchange(addr, value, expected);
	}

	A64::AtomicCompareExchangeResult MemoryAtomicCompareExchange(
		uint64_t address, size_t size, void* expected, const void* desired) override;
	void CallSVC(uint32_t immediate) override;
	void ExceptionRaised(uint64_t pc, A64::Exception exception) override;
	void InterpreterFallback(uint64_t pc, size_t) override;
	void InstructionCacheOperationRaised(A64::InstructionCacheOperation op, uint64_t address) override;

	void AddTicks(uint64_t) override {}
	uint64_t GetTicksRemaining() override { return 0; }

	uint64_t GetCNTPCT() override
	{
		timespec ts{};
		clock_gettime(CLOCK_MONOTONIC, &ts);
		// Nanoseconds * 3 / 125, rounded down like the emulation's conversion of nanoseconds to mach time
		return static_cast<uint64_t>(ts.tv_sec) * counter_frequency + static_cast<uint64_t>(ts.tv_nsec) * 3 / 125;
	}

private:
	darling_emu_arm64_process& process;

	template<typename T>
	T read(uint64_t address);
	template<typename T>
	void write(uint64_t address, const T& data);
	template<typename T>
	bool exchange(uint64_t address, const T& data, T expected)
	{
		return MemoryAtomicCompareExchange(address, sizeof(T), &expected, &data) ==
			A64::AtomicCompareExchangeResult::Exchanged;
	}
};

void invalidate_all(darling_emu_arm64_process& process, uint64_t address, size_t size, bool everything);
void record_shared_cache_blocks(darling_emu_arm64_process& process, uint64_t growth);
void adopt_newer_translations(darling_emu_arm64_process& process);

// The images whose translations go to the cache file (one per program: its main image is the file's key).
struct persistent_cache {
	struct record {
		darling_emu_arm64_image image;
		// From the file, and not mapped in this process yet: its translations are loaded but not in use.
		bool pending;
	};

	std::string directory;
	std::string name;
	darling_emu_arm64_image main{};
	uint64_t build_id = 0;
	uint64_t config_hash = 0;

	// Sorted by address, without overlaps.
	std::vector<record> images;
	std::mutex mutex;

	// One save at a time; the translations counted when the file was last read or written.
	std::mutex save_mutex;
	uint64_t saved_growth = 0;
	std::atomic<int64_t> next_save{0};
	// The translation cache was emptied (it filled up): a file written now would have fewer translations than the
	// one it replaces.
	std::atomic<bool> reset{false};

	std::atomic<uint64_t> loaded{0};
	std::atomic<uint64_t> activated{0};
	std::atomic<uint64_t> saved{0};

	// The records overlapping [address, address + size).
	std::pair<std::vector<record>::iterator, std::vector<record>::iterator> overlapping(uint64_t address, uint64_t size)
	{
		auto first = std::lower_bound(images.begin(), images.end(), address, [](const record& r, uint64_t a) {
			return r.image.address + r.image.size <= a;
		});
		auto last = first;
		while (last != images.end() && last->image.address < address + size)
			++last;
		return {first, last};
	}

	// Takes [address, address + size) out of the records in [first, last) that cut says to cut: what is left of
	// each on either side stays, as a record of the same file. Something else mapped over part of an image (or its
	// code changed there) leaves the rest of the image as it was: an image is not given up for a remapped page.
	template<typename Cut>
	void cut_out(std::vector<record>::iterator first, std::vector<record>::iterator last, uint64_t address,
		uint64_t size, Cut cut)
	{
		std::vector<record> kept;
		for (auto it = first; it != last; ++it) {
			if (!cut(*it)) {
				kept.push_back(*it);
				continue;
			}
			const uint64_t start = it->image.address, end = start + it->image.size;
			if (start < address) {
				record left = *it;
				left.image.size = address - start;
				kept.push_back(left);
			}
			if (end > address + size) {
				record right = *it;
				right.image.address = address + size;
				right.image.size = end - (address + size);
				right.image.file_offset += address + size - start;
				kept.push_back(right);
			}
		}
		const auto position = images.erase(first, last);
		images.insert(position, kept.begin(), kept.end());
	}
};

// part is a piece of whole: the same file, mapped at the place whole puts that part of the file.
bool piece_of(const darling_emu_arm64_image& part, const darling_emu_arm64_image& whole)
{
	return std::memcmp(part.uuid, whole.uuid, sizeof(part.uuid)) == 0 && part.cputype == whole.cputype &&
		part.cpusubtype == whole.cpusubtype && part.inode == whole.inode && part.file_size == whole.file_size &&
		part.mtime_sec == whole.mtime_sec && part.mtime_nsec == whole.mtime_nsec &&
		part.address >= whole.address && part.address + part.size <= whole.address + whole.size &&
		part.file_offset >= whole.file_offset && part.file_offset - whole.file_offset == part.address - whole.address;
}

void save_cache(darling_emu_arm64_process& process);

} // namespace

struct darling_emu_arm64_process {
	Dynarmic::ExclusiveMonitor monitor;
	Callbacks callbacks;
	const uint32_t flags;
	const size_t code_cache_size;
	const size_t low_water;
	// The translation cache of every CPU; null when each CPU has its own (shares_code).
	std::shared_ptr<A64::Jit::SharedCode> code;
	std::vector<darling_emu_arm64*> cpus;
	std::mutex mutex;
	pthread_mutex_t run_mutex = PTHREAD_MUTEX_INITIALIZER;
	pthread_cond_t run_changed = PTHREAD_COND_INITIALIZER;
	// No CPU may start running while either is set: a fork is being prepared, or the shared cache is being emptied.
	// Both change under run_mutex.
	bool paused = false;
	bool resetting = false;
	// Whether one of them is set. While neither is, CPUs start and stop running without run_mutex (start_running).
	std::atomic<bool> stopping{false};
	// The persistent translation cache, once opened (shared translations only).
	std::unique_ptr<persistent_cache> cache;
	// Ahead-of-time translations, once opened (shared translations only).
	std::unique_ptr<aot_store> aot;
	// Held while guest code is mapped or changes, and while the translations of all mapped code are replaced
	// (adopt_newer_translations). Nobody waits for the CPUs to stop while holding it.
	std::mutex mapping_mutex;
	// Counts the changes that may have changed guest code (invalidate_all, darling_emu_arm64_map_image): instructions
	// a CPU copied before the last one are read again (darling_emu_arm64::fetch).
	std::atomic<uint64_t> code_generation{0};

	darling_emu_arm64_process(size_t limit, uint32_t flags, size_t code_cache_size);

	~darling_emu_arm64_process()
	{
		pthread_cond_destroy(&run_changed);
		pthread_mutex_destroy(&run_mutex);
	}

	A64::UserConfig config() const;
};

struct darling_emu_arm64 {
	darling_emu_arm64_process& process;
	const size_t id;
	const darling_emu_arm64_memory memory;
	std::optional<darling_emu_arm64_exit> event;
	uint64_t tpidr = 0;
	uint64_t tpidrro = 0;
	A64::Jit jit;

	// Not 0 while the CPU runs. Only the thread running it changes it.
	std::atomic<uint32_t> running{0};

	// Compared before each instruction while the state has DARLING_EMU_ARM64_PSTATE_DEBUG.
	darling_debug::armed_registers debug;

	// Instructions are fetched one at a time (by the translator, and by the interpreter for every instruction it
	// runs), and each memory callback looks up the guest's mappings under their lock. The callback reads a short run
	// of instructions at once instead, and later fetches in it are answered from this copy until the code may have
	// changed: the same rule as for translations, which are made from code read once too.
	struct {
		uint64_t address = 0;
		uint64_t generation = 0;
		uint32_t size = 0;
		uint32_t words[fetch_window / sizeof(uint32_t)];
	} fetch;

	darling_emu_arm64(darling_emu_arm64_process& process, size_t id, const darling_emu_arm64_memory& memory)
		: process(process), id(id), memory(memory), jit(make_jit())
	{
	}

	// The guest-maintained TPIDRRO_EL0 word, if the loader gave one (darling_emu_arm64_memory.tpidrro_address).
	uint64_t* external_tpidrro() const { return reinterpret_cast<uint64_t*>(memory.tpidrro_address); }

	uint64_t read_tpidrro()
	{
		// The word is a host address that stays mapped while the CPU exists (the translated code's MRS reads it the
		// same way), so the memory callback, with its lookup in the guest's mappings, is not needed on every return
		// from darling_emu_arm64_run. Only this thread's guest code stores to it.
		if (!external_tpidrro())
			return tpidrro;
		return __atomic_load_n(external_tpidrro(), __ATOMIC_RELAXED);
	}

	void stop(darling_emu_arm64_stop reason, uint64_t address, uint32_t immediate = 0,
		Dynarmic::HaltReason halt = Dynarmic::HaltReason::UserDefined1)
	{
		if (!event)
			event = darling_emu_arm64_exit{reason, immediate, address};
		jit.HaltExecution(halt);
	}

private:
	A64::Jit make_jit()
	{
		A64::UserConfig config = process.config();
		config.processor_id = id;
		config.tpidr_el0 = &tpidr;
		// The JIT reads TPIDRRO_EL0 from this word when the guest executes MRS, so a word the guest updates needs no
		// notification from the memory callbacks (and stores to it need not go through them).
		config.tpidrro_el0 = external_tpidrro() ? external_tpidrro() : &tpidrro;
		if (process.code)
			return A64::Jit(config, process.code);
		return A64::Jit(config);
	}
};

namespace {

darling_emu_arm64& cpu()
{
	// Callbacks only run inside darling_emu_arm64_run, on the thread running the CPU.
	if (!running_cpu)
		std::abort();
	return *running_cpu;
}

std::optional<uint32_t> Callbacks::MemoryReadCode(uint64_t address)
{
	// The thread translating is the one about to run the code, so its CPU's callbacks check the fetch.
	auto& self = cpu();
	auto& fetch = self.fetch;
	const uint64_t generation = process.code_generation.load(std::memory_order_acquire);
	if (fetch.size && fetch.generation == generation && address - fetch.address < fetch.size &&
		address % sizeof(uint32_t) == 0)
		return fetch.words[(address - fetch.address) / sizeof(uint32_t)];
	// The rest of the window, within the page (a whole page has one protection).
	const uint64_t end = std::min((address | (fetch_window - 1)) + 1, (address | (fetch_page - 1)) + 1);
	if (address % sizeof(uint32_t) == 0 && end - address > sizeof(uint32_t) &&
		self.memory.read(self.memory.context, address, fetch.words, end - address, true)) {
		fetch.address = address;
		fetch.size = static_cast<uint32_t>(end - address);
		fetch.generation = generation;
		return fetch.words[0];
	}
	uint32_t instruction;
	if (self.memory.read(self.memory.context, address, &instruction, sizeof(instruction), true))
		return instruction;
	return std::nullopt;
}

// Darwin runs with top-byte-ignore on for data: a load or a store uses the address without its top byte (bit 55 says
// what the bits above it are), and programs keep tags there (Swift strings do). The host refuses such an address, so
// the access ends up in the callbacks, which leave the tag out.
uint64_t data_address(uint64_t address)
{
	return static_cast<uint64_t>(static_cast<int64_t>(address << 8) >> 8);
}

template<typename T>
T Callbacks::read(uint64_t address)
{
	auto& self = cpu();
	T data{};
	if (!self.event && !self.memory.read(self.memory.context, data_address(address), &data, sizeof(T), false))
		self.stop(DARLING_EMU_ARM64_READ_FAULT, address, 0, Dynarmic::HaltReason::MemoryAbort);
	return data;
}

template<typename T>
void Callbacks::write(uint64_t address, const T& data)
{
	auto& self = cpu();
	if (!self.event && !self.memory.write(self.memory.context, data_address(address), &data, sizeof(T)))
		self.stop(DARLING_EMU_ARM64_WRITE_FAULT, address, 0, Dynarmic::HaltReason::MemoryAbort);
}

A64::AtomicCompareExchangeResult Callbacks::MemoryAtomicCompareExchange(
	uint64_t address, size_t size, void* expected, const void* desired)
{
	using Result = A64::AtomicCompareExchangeResult;
	auto& self = cpu();
	if (self.event)
		return Result::Abort;
	switch (self.memory.compare_exchange(self.memory.context, data_address(address), expected, desired, size)) {
	case DARLING_EMU_ARM64_EXCHANGED:
		return Result::Exchanged;
	case DARLING_EMU_ARM64_MISMATCH:
		return Result::Mismatch;
	case DARLING_EMU_ARM64_EXCHANGE_FAULT:
		self.stop(DARLING_EMU_ARM64_WRITE_FAULT, address, 0, Dynarmic::HaltReason::MemoryAbort);
		return Result::Abort;
	}
	std::abort();
}

void Callbacks::CallSVC(uint32_t immediate)
{
	auto& self = cpu();
	const uint64_t address = self.jit.GetPC() - 4;
	// Translated code stores the guest registers before a supervisor call and loads them again after it, so the
	// loader can do a simple call here and the CPU goes on without leaving darling_emu_arm64_run (and without copying
	// its whole state out and back in).
	if (self.memory.fast_svc) {
		uint64_t x[9], before[9];
		for (size_t i = 0; i < std::size(x); ++i)
			before[i] = x[i] = self.jit.GetRegister(i);
		if (self.memory.fast_svc(self.memory.context, address, immediate, x)) {
			for (size_t i = 0; i < std::size(x); ++i) {
				if (x[i] != before[i])
					self.jit.SetRegister(i, x[i]);
			}
			return;
		}
	}
	self.stop(DARLING_EMU_ARM64_SVC, address, immediate);
}

void Callbacks::ExceptionRaised(uint64_t pc, A64::Exception exception)
{
	switch (exception) {
	case A64::Exception::NoExecuteFault:
		cpu().stop(DARLING_EMU_ARM64_FETCH_FAULT, pc);
		break;
	case A64::Exception::Breakpoint:
		cpu().stop(DARLING_EMU_ARM64_BREAKPOINT, pc);
		break;
	default:
		cpu().stop(DARLING_EMU_ARM64_ILLEGAL, pc);
		break;
	}
}

void Callbacks::InterpreterFallback(uint64_t pc, size_t)
{
	cpu().stop(DARLING_EMU_ARM64_ILLEGAL, pc);
}

void Callbacks::InstructionCacheOperationRaised(A64::InstructionCacheOperation op, uint64_t address)
{
	// Instruction cache maintenance is broadcast to every core (inner shareable): code one thread rewrites
	// and invalidates is new for all threads after they synchronize with it.
	std::lock_guard lock(process.mapping_mutex);
	if (op == A64::InstructionCacheOperation::InvalidateByVAToPoU)
		invalidate_all(process, address & ~(instruction_cache_line - 1), instruction_cache_line, false);
	else
		invalidate_all(process, 0, 0, true);
}

void invalidate_all(darling_emu_arm64_process& process, uint64_t address, size_t size, bool everything)
{
	process.code_generation.fetch_add(1, std::memory_order_release);
	if (process.aot) {
		std::lock_guard lock(process.aot->mutex);
		for (const auto& cache : process.aot->shared_caches) {
			if (everything || (address < cache.address + cache.size && cache.address < address + size))
				process.aot->shared_cache_changed = true;
		}
	}
	if (process.cache) {
		// Code in the range may change: its translations are not saved any more. An image whose translations come
		// from the file and are not in use yet keeps them: only a mapping of the same file activates them, and
		// that brings back the code they were made from (dyld reserves an image's range before it maps the file).
		auto& cache = *process.cache;
		std::lock_guard lock(cache.mutex);
		if (everything) {
			cache.images.erase(std::remove_if(cache.images.begin(), cache.images.end(),
				[](const auto& r) { return !r.pending; }), cache.images.end());
		} else {
			const auto [first, last] = cache.overlapping(address, size);
			cache.cut_out(first, last, address, size, [](const auto& r) { return !r.pending; });
		}
	}
	if (process.code) {
		// The blocks are unlinked at once. A CPU inside one finishes it; the code stays until the cache is reset,
		// which waits until no CPU runs.
		if (everything)
			A64::Jit::InvalidateCacheRange(*process.code, 0, SIZE_MAX);
		else
			A64::Jit::InvalidateCacheRange(*process.code, address, size);
		return;
	}
	// Each CPU drops the translations when it next leaves translated code, so this CPU's own block finishes first.
	std::lock_guard lock(process.mutex);
	for (auto* cpu : process.cpus) {
		if (!cpu)
			continue;
		if (everything)
			cpu->jit.ClearCache();
		else
			cpu->jit.InvalidateCacheRange(address, size);
	}
}

// Every system call stops and starts its CPU, so this takes no lock unless somebody wants all CPUs to stop. Either the
// CPU sees stopping, which is set before the CPUs are looked at, or the one that set it sees the CPU running: both sides
// write first and then read, in one order for all threads (sequential consistency).
void stop_running(darling_emu_arm64& self)
{
	auto& process = self.process;
	self.running.fetch_sub(1);
	if (process.stopping.load()) {
		pthread_mutex_lock(&process.run_mutex);
		pthread_cond_broadcast(&process.run_changed);
		pthread_mutex_unlock(&process.run_mutex);
	}
}

void start_running(darling_emu_arm64& self)
{
	auto& process = self.process;
	for (;;) {
		self.running.fetch_add(1);
		if (!process.stopping.load())
			return;
		stop_running(self);
		pthread_mutex_lock(&process.run_mutex);
		while (process.paused || process.resetting)
			pthread_cond_wait(&process.run_changed, &process.run_mutex);
		pthread_mutex_unlock(&process.run_mutex);
	}
}

// The caller holds the lock of the CPU list.
bool any_running(const darling_emu_arm64_process& process)
{
	return std::any_of(process.cpus.begin(), process.cpus.end(),
		[](const darling_emu_arm64* cpu) { return cpu && cpu->running.load(); });
}

// Waits until no CPU runs and returns with run_mutex locked. The caller has set stopping. The lock of the CPU list is
// not held while waiting: a running CPU can enter VM callbacks, and the VM's invalidation callback can take that lock.
void wait_until_stopped(darling_emu_arm64_process& process)
{
	for (;;) {
		std::unique_lock lock(process.mutex);
		pthread_mutex_lock(&process.run_mutex);
		const bool running = any_running(process);
		lock.unlock();
		if (!running)
			return;
		pthread_cond_wait(&process.run_changed, &process.run_mutex);
		pthread_mutex_unlock(&process.run_mutex);
	}
}

// Called by a CPU that stopped with code_low_halt, between runs of its JIT. One such CPU stops every other CPU, waits
// until none runs, and empties the shared cache; the others wait for it and continue.
void reset_shared_code(darling_emu_arm64& self)
{
	auto& process = self.process;
	stop_running(self);
	std::unique_lock lock(process.mutex);
	pthread_mutex_lock(&process.run_mutex);
	const bool reset = !process.resetting &&
		A64::Jit::SpaceRemaining(*process.code) < process.low_water;
	if (reset) {
		process.resetting = true;
		process.stopping = true;
		// They come here too, and wait below.
		for (auto* cpu : process.cpus) {
			if (cpu && cpu->running.load())
				cpu->jit.HaltExecution(code_low_halt);
		}
	}
	pthread_mutex_unlock(&process.run_mutex);
	lock.unlock();
	if (reset) {
		wait_until_stopped(process);
		A64::Jit::ResetCode(*process.code);
		if (process.cache)
			process.cache->reset = true;
		if (process.aot) {
			// The regions went with the rest; libraries mapped from now on load theirs again.
			std::lock_guard aot_lock(process.aot->mutex);
			process.aot->seen.clear();
		}
		process.resetting = false;
		process.stopping = process.paused;
		pthread_cond_broadcast(&process.run_changed);
		pthread_mutex_unlock(&process.run_mutex);
	}
	start_running(self);
}

} // namespace

darling_emu_arm64_process::darling_emu_arm64_process(size_t limit, uint32_t flags, size_t code_cache_size)
	: monitor(limit), callbacks(*this), flags(flags), code_cache_size(code_cache_size),
	  low_water(low_water_for(code_cache_size)), cpus(limit)
{
	if (!shares_code(flags))
		return;
	code = A64::Jit::MakeSharedCode(config());
	// What Dynarmic's prelude leaves must stay above the low water mark after a reset, or every translation would
	// ask for another.
	if (A64::Jit::SpaceRemaining(*code) < 2 * low_water)
		throw std::length_error("translation cache too small");
}

A64::UserConfig darling_emu_arm64_process::config() const
{
	A64::UserConfig config{};
	config.callbacks = const_cast<Callbacks*>(&callbacks);
	config.global_monitor = const_cast<Dynarmic::ExclusiveMonitor*>(&monitor);
	config.code_cache_size = code_cache_size;
	if (shares_code(flags)) {
		// Translated code takes TPIDR_EL0, TPIDRRO_EL0 and the reservation slot from the running CPU's state.
		config.shared_translations = true;
		config.code_cache_low_water = low_water;
		config.code_cache_low_halt = code_low_halt;
		config.image_area_size = image_area_size;
		if (flags & DARLING_EMU_ARM64_INTERPRET_COLD)
			config.interpret_threshold = interpret_threshold;
	}
	config.cntfrq_el0 = counter_frequency;
	// A CPU with pointer authentication whose address keys are off, which is how Darling runs arm64e programs on an
	// ARM64 host (maybe_disable_ptrauth() in mldr.c): signing and authenticating leave a pointer as it is, and
	// stripping one clears what is above the 47-bit user address space, except the top byte of a data pointer (TBI).
	config.ptrauth_address_keys_disabled = true;
	config.ptrauth_address_layout = Dynarmic::A64::PAuthAddressLayout{47, false, true};
	// No cycle counting: a counter read need not start a block of its own.
	config.wall_clock_cntpct = true;
	// Blocks that end in a supervisor call reach CallSVC through the callbacks object's vtable instead of a direct call
	// into this library, so they can be saved in the persistent cache too (the object's address is relocated on load).
	config.persist_svc_lo = 0;
	config.persist_svc_hi = UINT64_MAX;
	config.check_halt_on_memory_access = true;
	// A load or store has its offset or index in the host's address; the state at a fault is the same.
	config.fold_addresses_with_halt_check = true;
	config.enable_cycle_counting = false;
	// Returns and other indirect branches continue in translated code through the return stack buffer and the fast
	// dispatch table. They check the halt word first, so a loop made only of indirect branches still stops for
	// darling_emu_arm64_interrupt (direct block links check it on backward branches).
	config.check_halt_on_indirect_branch = true;
	// A conditional branch forward leaves the block only when taken: the block goes on past it, so a function with early
	// checks (a nil test, a cache probe that hits) is one block instead of one per branch. A branch back (a loop) still
	// ends the block, so a loop stays one block linked to itself.
	config.max_side_exits = 16;
	config.side_exits_forward_only = true;
	// A compare doesn't store its flags where the next block writes them before it reads them. Nothing is assumed about how
	// guest code uses them. The flags are right in every state that a signal handler or debugger can see, except after a
	// fault of a load or store between a compare and the next write of flags: there they may be old until that write.
	config.flags_look_ahead = true;
	// The guest's NZCV, X0, X1 and X8 stay in host registers from one block to the next instead of being stored to and
	// loaded from the CPU state at every block edge: compares, arguments and return values (objc_msgSend's receiver
	// and selector), and the indirect result and syscall number register. Translated code writes them to the state
	// before everything that reads it outside translated code (CallSVC, exceptions, the interpreter fallback, memory
	// fallbacks) and when Run() returns, and loads them when it starts.
	config.pinned_regs = {32, 0, 1, 8};
	// The memory callbacks below never read or write guest registers (a fault only stops the CPU), so the fallbacks
	// that call them need not store and reload those registers.
	config.memory_callbacks_access_registers = false;
	if (flags & DARLING_EMU_ARM64_DIRECT_MEMORY) {
		// Guest address == host address. The host checks every access (x86-64 user addresses have 47 bits; any
		// higher bit makes the address non-canonical), and a faulting access is retranslated to use the callbacks.
		config.fastmem_pointer = 0;
		config.fastmem_address_space_bits = 47;
		config.silently_mirror_fastmem = false;
		config.fastmem_unchecked = true;
		config.recompile_on_fastmem_failure = true;
		// Exclusive loads and stores go to memory directly too, under the monitor's lock: with callbacks, that lock,
		// which every exclusive access of every thread takes, was held across a VM lookup. A faulting exclusive
		// access is retranslated to use the callbacks, like a plain one.
		config.fastmem_exclusive_access = true;
		config.recompile_on_exclusive_fastmem_failure = true;
		// LSE atomics are locked host instructions on guest memory too. One the host refuses is done again through
		// the compare-exchange callback, which decides whether it faults (the guest state is exact at every memory
		// access, check_halt_on_memory_access).
		config.fastmem_atomics = true;
		config.recompile_on_atomic_fastmem_failure = true;
	}
	return config;
}

uint32_t darling_emu_arm64_abi_version(void)
{
	return DARLING_EMU_ARM64_ABI_VERSION;
}

darling_emu_arm64_process* darling_emu_arm64_create_process(size_t cpu_limit, uint32_t flags, size_t code_cache_size)
{
	if (!code_cache_size)
		code_cache_size = shares_code(flags) ? default_shared_cache : default_private_cache;
	// x86-64 code in the cache reaches the rest of it with 32-bit displacements.
	if (!cpu_limit || cpu_limit > std::vector<darling_emu_arm64*>{}.max_size() ||
		(flags & ~uint32_t{DARLING_EMU_ARM64_DIRECT_MEMORY | DARLING_EMU_ARM64_PRIVATE_CODE |
			DARLING_EMU_ARM64_INTERPRET_COLD}) ||
		code_cache_size < minimum_cache || code_cache_size > (size_t{1} << 31))
		return nullptr;
	try {
		return new darling_emu_arm64_process(cpu_limit, flags, code_cache_size);
	} catch (const std::exception&) {
		return nullptr;
	}
}

void darling_emu_arm64_destroy_process(darling_emu_arm64_process* process)
{
	delete process;
}

darling_emu_arm64* darling_emu_arm64_create(darling_emu_arm64_process* process,
	const darling_emu_arm64_memory* memory)
{
	if (!process || !memory || !memory->read || !memory->write || !memory->compare_exchange)
		return nullptr;
	std::lock_guard lock(process->mutex);
	auto slot = std::find(process->cpus.begin(), process->cpus.end(), nullptr);
	if (slot == process->cpus.end())
		return nullptr;
	try {
		*slot = new darling_emu_arm64(*process, slot - process->cpus.begin(), *memory);
		return *slot;
	} catch (const std::bad_alloc&) {
		return nullptr;
	}
}

void darling_emu_arm64_destroy(darling_emu_arm64* cpu)
{
	if (!cpu)
		return;
	auto& process = cpu->process;
	// Not under the CPU list's lock: another CPU's exclusive store holds the monitor's lock while its callback waits
	// for the VM lock, and an unmap holds the VM lock while it invalidates code, which takes the CPU list's lock.
	// The CPU's ID stays reserved until its slot is cleared below.
	process.monitor.ClearProcessor(cpu->id);
	std::lock_guard lock(process.mutex);
	process.cpus[cpu->id] = nullptr;
	delete cpu;
}

void darling_emu_arm64_interrupt(darling_emu_arm64* cpu)
{
	// On the pinned x86-64 backend HaltExecution only uses an atomic OR
	// on the CPU's halt word. The caller keeps the CPU alive.
	cpu->jit.HaltExecution(interrupt_halt);
}

void darling_emu_arm64_fork_prepare(darling_emu_arm64_process* process)
{
	std::unique_lock lock(process->mutex);
	pthread_mutex_lock(&process->run_mutex);
	process->paused = true;
	process->stopping = true;
	for (auto* cpu : process->cpus) {
		if (cpu && cpu->running.load())
			darling_emu_arm64_interrupt(cpu);
	}
	pthread_mutex_unlock(&process->run_mutex);
	lock.unlock();
	wait_until_stopped(*process);
	pthread_mutex_unlock(&process->run_mutex);
}

void darling_emu_arm64_fork_lock(darling_emu_arm64_process* process)
{
	process->mutex.lock();
	pthread_mutex_lock(&process->run_mutex);
	// Nothing holds the shared cache's own lock now: no CPU runs (translation, instruction cache maintenance and the
	// fault handler happen only while one does), a reset of the cache holds run_mutex, and the VM, which is frozen,
	// invalidates code only under its own lock.
}

void darling_emu_arm64_fork_finish(darling_emu_arm64* survivor, bool child)
{
	auto& process = survivor->process;
	process.paused = false;
	if (child) {
		// All JITs have left execution. Only the calling guest thread and
		// its CPU survive; discard the others and release their CPU IDs.
		for (auto*& cpu : process.cpus) {
			if (cpu != survivor) {
				delete cpu;
				cpu = nullptr;
			}
		}
		// A reset of the shared cache that another thread was waiting to do does not happen; the cache itself is
		// consistent (it was locked) and the survivor keeps using it.
		process.resetting = false;
		process.stopping = false;
		survivor->running = 0;
		survivor->debug = {};
		process.monitor.Clear();
		survivor->jit.ClearExclusiveState();
		survivor->jit.ClearHalt(interrupt_halt);
		// Host threads waiting on these locks/condition no longer exist.
		new (&process.mutex) std::mutex;
		new (&process.mapping_mutex) std::mutex;
		if (process.cache) {
			new (&process.cache->mutex) std::mutex;
			new (&process.cache->save_mutex) std::mutex;
		}
		if (process.aot) {
			new (&process.aot->mutex) std::mutex;
			new (&process.aot->record_mutex) std::mutex;
		}
		process.run_mutex = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
		process.run_changed = (pthread_cond_t)PTHREAD_COND_INITIALIZER;
		return;
	}
	process.stopping = process.resetting;
	pthread_cond_broadcast(&process.run_changed);
	pthread_mutex_unlock(&process.run_mutex);
	process.mutex.unlock();
}

void darling_emu_arm64_set_debug_registers(darling_emu_arm64* cpu, const darling_emu_arm64_debug_registers* registers)
{
	cpu->debug.set(*registers);
}

namespace {

// The registers of a CPU between two instructions, for darling_debug::decode_access.
struct stopped_registers {
	const A64::Jit& jit;

	uint64_t x(unsigned n) const { return n == 31 ? 0 : jit.GetRegister(n); }
	uint64_t sp() const { return jit.GetSP(); }
	// DCZID_EL0, whose default Dynarmic uses (darling_emu_arm64_process::config)
	uint32_t dc_zva_size() const { return 4u << (A64::UserConfig{}.dczid_el0 & 15); }
};

// Whether the next instruction is at a breakpoint or accesses a watched byte. It must not run then.
bool stops_before_instruction(darling_emu_arm64& cpu)
{
	const uint64_t pc = cpu.jit.GetPC();
	if (cpu.debug.breaks_at(pc)) {
		cpu.event = darling_emu_arm64_exit{DARLING_EMU_ARM64_DEBUG_HIT, 0, pc};
		return true;
	}
	if (!cpu.debug.watches())
		return false;
	const auto instruction = cpu.process.callbacks.MemoryReadCode(pc);
	if (!instruction) // running it reports the fault
		return false;
	auto access = darling_debug::decode_access(*instruction, pc, stopped_registers{cpu.jit});
	if (!access)
		return false;
	access->address = data_address(access->address);
	const auto watched = cpu.debug.hit(*access);
	if (watched)
		cpu.event = darling_emu_arm64_exit{DARLING_EMU_ARM64_DEBUG_HIT, 0, *watched};
	return watched.has_value();
}

} // namespace

darling_emu_arm64_exit darling_emu_arm64_run(darling_emu_arm64* cpu, darling_emu_arm64_state* state)
{
	auto& process = cpu->process;
	start_running(*cpu);

	darling_emu_arm64* const outer = running_cpu;
	running_cpu = cpu;
	auto& jit = cpu->jit;
	cpu->event.reset();
	cpu->tpidr = state->tpidr;
	if (!cpu->external_tpidrro())
		cpu->tpidrro = state->tpidrro;
	jit.SetPC(state->pc);
	jit.SetSP(state->sp);
	jit.SetPstate(state->pstate);
	jit.SetFpcr(state->fpcr);
	jit.SetFpsr(state->fpsr);
	// Whole-array copies: a register at a time was most of the cost of a supervisor call's round trip.
	std::array<uint64_t, 31> registers;
	std::copy(std::begin(state->x), std::end(state->x), registers.begin());
	jit.SetRegisters(registers);
	std::array<A64::Vector, 32> vectors;
	for (size_t i = 0; i < 32; ++i)
		vectors[i] = {state->v[i][0], state->v[i][1]};
	jit.SetVectors(vectors);

	const bool step = state->pstate & DARLING_EMU_ARM64_PSTATE_SS;
	const bool debug = (state->pstate & DARLING_EMU_ARM64_PSTATE_DEBUG) && cpu->debug.any();
	const bool one = step || debug;
	bool stepped = false;
	Dynarmic::HaltReason halt;
	do {
		if (debug && stops_before_instruction(*cpu))
			break;
		halt = one ? jit.Step() : jit.Run();
		stepped = step && Dynarmic::Has(halt, Dynarmic::HaltReason::Step);
		if (Dynarmic::Has(halt, code_low_halt))
			reset_shared_code(*cpu);
	} while (!cpu->event && !stepped && !Dynarmic::Has(halt, interrupt_halt));

	jit.ClearExclusiveState();
	state->pc = jit.GetPC();
	state->sp = jit.GetSP();
	state->pstate = jit.GetPstate();
	if (step && (cpu->event ? cpu->event->reason != DARLING_EMU_ARM64_SVC : !stepped))
		state->pstate |= DARLING_EMU_ARM64_PSTATE_SS;
	if (debug)
		state->pstate |= DARLING_EMU_ARM64_PSTATE_DEBUG;
	state->fpcr = jit.GetFpcr();
	state->fpsr = jit.GetFpsr();
	state->tpidr = cpu->tpidr;
	state->tpidrro = cpu->read_tpidrro();
	registers = jit.GetRegisters();
	std::copy(registers.begin(), registers.end(), state->x);
	vectors = jit.GetVectors();
	for (size_t i = 0; i < 32; ++i)
		std::copy(vectors[i].begin(), vectors[i].end(), state->v[i]);
	// Saved while this CPU still counts as running, so a fork or a reset of the cache waits for the save to finish.
	if (process.cache) {
		auto& next = process.cache->next_save;
		int64_t due = next.load(std::memory_order_relaxed);
		const int64_t now = monotonic_now();
		if (now >= due && next.compare_exchange_strong(due, now + save_interval)) {
			if (process.aot)
				process.aot->next_record = INT64_MAX;
			save_cache(process);
		} else if (process.aot) {
			auto& next_record = process.aot->next_record;
			due = next_record.load(std::memory_order_relaxed);
			if (now >= due && next_record.compare_exchange_strong(due, now + record_interval))
				record_shared_cache_blocks(process, A64::Jit::ImageCacheGrowth(*process.code));
		}
	}
	stop_running(*cpu);
	running_cpu = outer;
	if (process.aot && !outer) {
		auto& next = process.aot->next_adoption;
		int64_t due = next.load(std::memory_order_relaxed);
		if (due != INT64_MAX) {
			const int64_t now = monotonic_now();
			if (now >= due && next.compare_exchange_strong(due, now + adoption_interval))
				adopt_newer_translations(process);
		}
	}
	return cpu->event.value_or(
		darling_emu_arm64_exit{stepped ? DARLING_EMU_ARM64_STEPPED : DARLING_EMU_ARM64_INTERRUPTED, 0, state->pc});
}

void darling_emu_arm64_invalidate(darling_emu_arm64_process* process, uint64_t address, size_t size)
{
	if (size) {
		std::lock_guard lock(process->mapping_mutex);
		invalidate_all(*process, address, size, false);
	}
}

namespace {

uint64_t config_hash(const A64::UserConfig& config, uint32_t flags)
{
	// Interpreting cold code changes which blocks get translated, not the code a translation gives.
	flags &= ~uint32_t{DARLING_EMU_ARM64_INTERPRET_COLD};
	uint64_t hash = hash_bytes(&flags, sizeof(flags));
	hash_value(hash, static_cast<uint32_t>(config.optimizations));
	hash_value(hash, config.unsafe_optimizations);
	hash_value(hash, config.hook_data_cache_operations);
	hash_value(hash, config.hook_isb);
	hash_value(hash, config.hook_hint_instructions);
	hash_value(hash, config.ptrauth_address_keys_disabled);
	hash_value(hash, config.ptrauth_address_layout->virtual_address_bits);
	hash_value(hash, config.ptrauth_address_layout->instruction_top_byte_ignored);
	hash_value(hash, config.ptrauth_address_layout->data_top_byte_ignored);
	hash_value(hash, config.cntfrq_el0);
	hash_value(hash, config.ctr_el0);
	hash_value(hash, config.dczid_el0);
	hash_value(hash, config.fastmem_pointer.value_or(UINTPTR_MAX));
	hash_value(hash, config.fastmem_address_space_bits);
	hash_value(hash, config.silently_mirror_fastmem);
	hash_value(hash, config.fastmem_unchecked);
	hash_value(hash, config.recompile_on_fastmem_failure);
	hash_value(hash, config.fastmem_exclusive_access);
	hash_value(hash, config.recompile_on_exclusive_fastmem_failure);
	hash_value(hash, config.fastmem_atomics);
	hash_value(hash, config.recompile_on_atomic_fastmem_failure);
	hash_value(hash, config.define_unpredictable_behaviour);
	hash_value(hash, config.wall_clock_cntpct);
	hash_value(hash, config.check_halt_on_memory_access);
	hash_value(hash, config.fold_addresses_with_halt_check);
	hash_value(hash, config.check_halt_on_indirect_branch);
	hash_value(hash, config.max_side_exits);
	hash_value(hash, config.side_exits_forward_only);
	hash_value(hash, config.flags_look_ahead);
	hash_value(hash, config.pinned_regs);
	hash_value(hash, config.memory_callbacks_access_registers);
	hash_value(hash, config.enable_cycle_counting);
	hash_value(hash, config.shared_translations);
	hash_value(hash, config.persist_svc_lo);
	hash_value(hash, config.persist_svc_hi);
	return hash;
}

std::string cache_path(const persistent_cache& cache)
{
	return cache.directory + "/" + cache.name;
}

// The key the translations are saved under: the header and the image list.
void cache_key(const cache_file_header& header, const std::vector<darling_emu_arm64_image>& images, uint8_t key[16])
{
	uint64_t first = hash_bytes(&header, sizeof(header));
	uint64_t second = hash_bytes(&header, sizeof(header), 0x84222325cbf29ce4ull);
	first = hash_bytes(images.data(), images.size() * sizeof(images[0]), first);
	second = hash_bytes(images.data(), images.size() * sizeof(images[0]), second);
	std::memcpy(key, &first, 8);
	std::memcpy(key + 8, &second, 8);
}

// Takes the blocks that the record fd already has out of blocks. A record holds the blocks of every process that used the
// cache, so this only goes through it: a bit for each remainder of an address tells for nearly all of it that no block of
// ours can be meant.
void remove_recorded(int fd, std::vector<uint64_t>& blocks)
{
	constexpr size_t bits = size_t{1} << 18;
	const auto bit = [](uint64_t b) { return static_cast<size_t>(b >> 2) % bits; };
	std::vector<uint64_t> filter(bits / 64), part(size_t{1} << 13);
	std::sort(blocks.begin(), blocks.end());
	blocks.erase(std::unique(blocks.begin(), blocks.end()), blocks.end());
	for (uint64_t b : blocks)
		filter[bit(b) / 64] |= uint64_t{1} << (bit(b) % 64);
	std::vector<bool> recorded(blocks.size());
	off_t offset = 0;
	ssize_t length;
	while ((length = pread(fd, part.data(), part.size() * sizeof(part[0]), offset)) >= static_cast<ssize_t>(sizeof(part[0]))) {
		const size_t count = static_cast<size_t>(length) / sizeof(part[0]);
		for (size_t i = 0; i < count; ++i) {
			if (!(filter[bit(part[i]) / 64] >> (bit(part[i]) % 64) & 1))
				continue;
			const auto it = std::lower_bound(blocks.begin(), blocks.end(), part[i]);
			if (it != blocks.end() && *it == part[i])
				recorded[static_cast<size_t>(it - blocks.begin())] = true;
		}
		offset += static_cast<off_t>(count * sizeof(part[0]));
	}
	size_t kept = 0;
	for (size_t i = 0; i < blocks.size(); ++i) {
		if (!recorded[i])
			blocks[kept++] = blocks[i];
	}
	blocks.resize(kept);
}

// Adds the blocks this process translated from shared caches to their records.
void record_shared_cache_blocks(darling_emu_arm64_process& process, uint64_t growth)
{
	if (!process.aot || process.aot->shared_directory.empty())
		return;
	auto& aot = *process.aot;
	std::lock_guard record_lock(aot.record_mutex);
	if (growth < aot.recorded_growth + save_threshold)
		return;
	std::vector<darling_emu_arm64_image> caches;
	{
		std::lock_guard lock(aot.mutex);
		caches = aot.shared_caches;
	}
	aot.recorded_growth = growth;
	for (const auto& image : caches) {
		// Descriptors of blocks at the FPCR processes start with are their addresses; the others are not recorded.
		std::vector<uint64_t> blocks = A64::Jit::GetDynamicDescriptors(*process.code, image.address, image.address + image.size);
		std::erase_if(blocks, [&](uint64_t b) { return b < image.address || b >= image.address + image.size; });
		char name[64];
		if (blocks.empty() || darling_emu_arm64_shared_cache_record_name(&image, name, sizeof(name)) <= 0)
			continue;
		const std::string path = aot.shared_directory + "/" + name;
		const int fd = open(path.c_str(), O_RDWR | O_CREAT | O_APPEND | O_CLOEXEC | O_NOFOLLOW, 0600);
		if (fd < 0)
			continue;
		struct stat st;
		if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_uid == geteuid()) {
			remove_recorded(fd, blocks);
			// One write: records of processes writing at the same time follow each other.
			if (!blocks.empty() && write(fd, blocks.data(), blocks.size() * sizeof(uint64_t)) < 0)
				aot.recorded_growth = 0;
		}
		close(fd);
	}
}

void save_cache(darling_emu_arm64_process& process)
{
	auto& cache = *process.cache;
	std::unique_lock save_lock(cache.save_mutex, std::try_to_lock);
	if (!save_lock)
		return; // another thread is saving
	const uint64_t growth = A64::Jit::ImageCacheGrowth(*process.code);
	record_shared_cache_blocks(process, growth);
	if (cache.reset || growth < cache.saved_growth + save_threshold)
		return;

	std::vector<darling_emu_arm64_image> images;
	std::vector<std::pair<uint64_t, uint64_t>> ranges;
	{
		std::lock_guard lock(cache.mutex);
		for (const auto& r : cache.images) {
			images.push_back(r.image);
			ranges.emplace_back(r.image.address, r.image.address + r.image.size);
		}
	}
	if (images.empty())
		return;
	// Every process translates its generated code (trampolines) again: nothing to save when there is little else.
	if (A64::Jit::ImageCacheGrowth(*process.code, ranges) < save_threshold) {
		cache.saved_growth = growth;
		return;
	}
	cache_file_header header{};
	std::memcpy(header.magic, cache_magic, sizeof(header.magic));
	header.abi_version = DARLING_EMU_ARM64_ABI_VERSION;
	header.image_count = static_cast<uint32_t>(images.size());
	header.build_id = cache.build_id;
	header.config_hash = cache.config_hash;
	header.main = cache.main;
	uint8_t key[16];
	cache_key(header, images, key);

	// Written under a temporary name and renamed: a process reading the file sees a complete one, the old or the new.
	static std::atomic<unsigned> serial{0};
	const std::string path = cache_path(cache);
	const std::string temporary = cache.directory + "/." + cache.name + "." + std::to_string(getpid()) + "." +
		std::to_string(serial++);
	const int fd = open(temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (fd < 0)
		return;
	FILE* file = fdopen(fd, "wb");
	if (!file) {
		close(fd);
		unlink(temporary.c_str());
		return;
	}
	bool ok = std::fwrite(&header, sizeof(header), 1, file) == 1 &&
		std::fwrite(images.data(), sizeof(images[0]), images.size(), file) == images.size();
	const size_t written = ok ? A64::Jit::SaveImageCache(*process.code, file, key, header.build_id, ranges) : 0;
	ok = written != 0 && std::fflush(file) == 0;
	ok = std::fclose(file) == 0 && ok;
	if (!ok || rename(temporary.c_str(), path.c_str()) != 0) {
		unlink(temporary.c_str());
		return;
	}
	cache.saved_growth = growth;
	cache.saved = written + sizeof(header) + images.size() * sizeof(images[0]);
	trim_cache_directory(cache.directory, cache.name);
}

// Loads the translations of the program's cache file, for images that are not mapped yet. Returns the blocks.
size_t load_cache(darling_emu_arm64_process& process, persistent_cache& cache)
{
	size_t loaded = 0;
	const int fd = open(cache_path(cache).c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
	struct stat st;
	// The file is code every process of the program runs: only one that only this user can have written.
	if (fd >= 0 && fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_uid == geteuid() && !(st.st_mode & 022) &&
		static_cast<uint64_t>(st.st_size) >= sizeof(cache_file_header) &&
		static_cast<uint64_t>(st.st_size) <= process.code_cache_size + (uint64_t{64} << 20)) {
		// Mapped, not read: a file is only ever replaced (renamed over) or removed, never changed in place.
		const size_t size = static_cast<size_t>(st.st_size);
		void* const mapping = mmap(nullptr, size, PROT_READ, MAP_PRIVATE | MAP_POPULATE, fd, 0);
		const std::span<const uint8_t> data(static_cast<const uint8_t*>(mapping == MAP_FAILED ? nullptr : mapping),
			mapping == MAP_FAILED ? 0 : size);
		cache_file_header header;
		if (!data.empty()) {
			std::memcpy(&header, data.data(), sizeof(header));
			const uint64_t images_end = sizeof(header) + uint64_t{header.image_count} * sizeof(darling_emu_arm64_image);
			if (std::memcmp(header.magic, cache_magic, sizeof(header.magic)) == 0 &&
				header.abi_version == DARLING_EMU_ARM64_ABI_VERSION && header.build_id == cache.build_id &&
				header.config_hash == cache.config_hash && same_image(header.main, cache.main) &&
				images_end <= data.size()) {
				std::vector<darling_emu_arm64_image> images(header.image_count);
				std::memcpy(images.data(), data.data() + sizeof(header), images.size() * sizeof(images[0]));
				uint8_t key[16];
				cache_key(header, images, key);
				const size_t blocks = A64::Jit::LoadImageCache(*process.code, data.data() + images_end,
					data.size() - images_end, key, header.build_id);
				if (blocks) {
					for (const auto& image : images)
						cache.images.push_back({image, true});
					std::sort(cache.images.begin(), cache.images.end(), [](const auto& a, const auto& b) {
						return a.image.address < b.image.address;
					});
					// Images the file lists twice or overlapping are a damaged file: none of them is used.
					for (size_t i = 1; i < cache.images.size(); ++i) {
						const auto& a = cache.images[i - 1].image;
						if (a.address + a.size > cache.images[i].image.address)
							cache.images.clear();
					}
					loaded = blocks;
					cache.loaded = blocks;
					// Its age decides when it is removed (trim_cache_directory).
					futimens(fd, nullptr);
				}
			}
			munmap(mapping, size);
		}
	}
	if (fd >= 0)
		close(fd);
	return loaded;
}

} // namespace

long darling_emu_arm64_cache_open(darling_emu_arm64_process* process, const char* directory,
	const darling_emu_arm64_image* main_image)
{
	if (!process || !directory || !main_image || !process->code || process->cache || !backend_build_id())
		return -1;
	auto cache = std::make_unique<persistent_cache>();
	cache->directory = directory;
	cache->main = *main_image;
	cache->build_id = backend_build_id();
	cache->config_hash = config_hash(process->config(), process->flags);
	char name[32];
	std::snprintf(name, sizeof(name), "%016llx", static_cast<unsigned long long>(hash_bytes(main_image, sizeof(*main_image))));
	cache->name = std::string(name) + cache_suffix;
	const size_t loaded = load_cache(*process, *cache);
	cache->next_save = monotonic_now() + first_save_delay;
	process->cache = std::move(cache);
	return static_cast<long>(loaded);
}

namespace {

void map_image_translations(darling_emu_arm64_process* process, const darling_emu_arm64_image* image)
{
	process->code_generation.fetch_add(1, std::memory_order_release);
	if (!process->cache) {
		invalidate_all(*process, image->address, image->size, false);
		return;
	}
	// Translations of everything else (generated code, a shared cache) stay apart from those the cache file takes.
	A64::Jit::ExpectToSave(*process->code, image->address, image->address + image->size);
	auto& cache = *process->cache;
	std::unique_lock lock(cache.mutex);
	const auto [first, last] = cache.overlapping(image->address, image->size);
	if (last - first == 1 && same_image(first->image, *image)) {
		// The code the file's translations were made from, or the same mapping again.
		if (first->pending) {
			first->pending = false;
			cache.activated += A64::Jit::ActivateCachedRange(*process->code, image->address, image->address + image->size);
		}
		return;
	}
	if (first != last && std::all_of(first, last, [&](const auto& r) { return piece_of(r.image, *image); })) {
		// The whole file again where parts of it were saved (another part had been mapped over or changed when
		// the file was written): the parts' translations are used, and the image is one record again.
		for (auto it = first; it != last; ++it) {
			if (it->pending)
				cache.activated += A64::Jit::ActivateCachedRange(*process->code, it->image.address,
					it->image.address + it->image.size);
		}
		uint64_t covered = image->address;
		for (auto it = first; it != last; covered = it->image.address + it->image.size, ++it) {
			if (it->image.address > covered)
				A64::Jit::InvalidateCacheRange(*process->code, covered, it->image.address - covered);
		}
		if (covered < image->address + image->size)
			A64::Jit::InvalidateCacheRange(*process->code, covered, image->address + image->size - covered);
		const auto position = cache.images.erase(first, last);
		cache.images.insert(position, {*image, false});
		return;
	}
	// Other code takes the place of these images there: the file's translations of that part are dropped.
	for (auto it = first; it != last; ++it) {
		if (it->pending) {
			const uint64_t lo = std::max(it->image.address, image->address);
			const uint64_t hi = std::min(it->image.address + it->image.size, image->address + image->size);
			A64::Jit::DiscardCachedRange(*process->code, lo, hi);
		}
	}
	cache.cut_out(first, last, image->address, image->size, [](const auto&) { return true; });
	static const uint8_t no_uuid[16] = {};
	if (std::memcmp(image->uuid, no_uuid, sizeof(no_uuid)) != 0) {
		// The same part of the same file elsewhere (it moved since the file was saved): what was translated
		// there is not used any more.
		cache.images.erase(std::remove_if(cache.images.begin(), cache.images.end(), [&](const auto& r) {
			if (!r.pending || std::memcmp(r.image.uuid, image->uuid, sizeof(image->uuid)) != 0 ||
				r.image.inode != image->inode || r.image.file_offset != image->file_offset)
				return false;
			A64::Jit::DiscardCachedRange(*process->code, r.image.address, r.image.address + r.image.size);
			return true;
		}), cache.images.end());
		const auto position = std::lower_bound(cache.images.begin(), cache.images.end(), image->address,
			[](const auto& r, uint64_t address) { return r.image.address < address; });
		cache.images.insert(position, {*image, false});
	}
	A64::Jit::DiscardCachedRange(*process->code, image->address, image->address + image->size);
	A64::Jit::InvalidateCacheRange(*process->code, image->address, image->size);
}

// The library's file is the one the translations were made from (its UUID, size and modification time in seconds; not
// its inode nor the fraction of a second, which differ where the installation was copied, as from a package), mapped
// from the same offset at the same address.
bool same_mapping(const darling_emu_arm64_image& recorded, const darling_emu_arm64_image& image)
{
	return recorded.address == image.address && recorded.size <= image.size &&
		std::memcmp(recorded.uuid, image.uuid, sizeof(image.uuid)) == 0 && recorded.cputype == image.cputype &&
		recorded.cpusubtype == image.cpusubtype && recorded.file_offset == image.file_offset &&
		recorded.file_size == image.file_size && recorded.mtime_sec == image.mtime_sec;
}

void aot_key(const aot_file_header& header, uint8_t key[16])
{
	const uint64_t first = hash_bytes(&header, sizeof(header));
	const uint64_t second = hash_bytes(&header, sizeof(header), 0x84222325cbf29ce4ull);
	std::memcpy(key, &first, 8);
	std::memcpy(key + 8, &second, 8);
}

std::string aot_path(const std::string& directory, const darling_emu_arm64_image& image)
{
	char name[64];
	int n = 0;
	for (uint8_t b : image.uuid)
		n += std::snprintf(name + n, sizeof(name) - n, "%02x", b);
	std::snprintf(name + n, sizeof(name) - n, "-%x%s", image.cputype, aot_suffix);
	return directory + "/" + name;
}

aot_store::file_identity file_identity(const struct stat& st)
{
	return {st.st_dev, st.st_ino, int64_t{st.st_mtim.tv_sec} * 1000000000 + st.st_mtim.tv_nsec};
}

// Opens the library's file when the store has one made for this mapping, with its header, key and status.
int aot_file(const aot_store& aot, const std::string& directory, const darling_emu_arm64_image& image,
	aot_file_header& header, uint8_t key[16], struct stat& st)
{
	const int fd = open(aot_path(directory, image).c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
	if (fd < 0)
		return -1;
	// The file is code every process runs: only one that root (the installation) or this user can have written.
	if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && (st.st_uid == 0 || st.st_uid == geteuid()) && !(st.st_mode & 022) &&
		pread(fd, &header, sizeof(header), 0) == static_cast<ssize_t>(sizeof(header)) &&
		std::memcmp(header.magic, aot_magic, sizeof(header.magic)) == 0 &&
		header.abi_version == DARLING_EMU_ARM64_ABI_VERSION && header.build_id == aot.build_id &&
		header.config_hash == aot.config_hash && same_mapping(header.image, image) &&
		header.code_start >= image.address && header.code_end <= image.address + image.size) {
		aot_key(header, key);
		return fd;
	}
	close(fd);
	return -1;
}

// Loads the library's region when the store has one made for this mapping. Called with the store's lock.
bool aot_load(darling_emu_arm64_process& process, aot_store& aot, const std::string& directory,
	const darling_emu_arm64_image& image, aot_store::entry& entry)
{
	struct stat st;
	aot_file_header header;
	uint8_t key[16];
	const int fd = aot_file(aot, directory, image, header, key, st);
	if (fd < 0)
		return false;
	// The region follows the header from the next page on (its code is mapped from the file at page offsets).
	const size_t blocks = A64::Jit::LoadImageRegion(*process.code, fd, aot_region_offset, key, aot.build_id);
	close(fd);
	if (!blocks)
		return false;
	aot.regions++;
	aot.blocks += blocks;
	entry.header = header;
	entry.file = file_identity(st);
	entry.loaded = true;
	return true;
}

// The guest address in a block's descriptor
uint64_t aot_pc(uint64_t descriptor)
{
	return descriptor & ((uint64_t{1} << 56) - 1);
}

std::array<uint8_t, 20> aot_id(const darling_emu_arm64_image& image)
{
	std::array<uint8_t, 20> id;
	std::memcpy(id.data(), image.uuid, 16);
	std::memcpy(id.data() + 16, &image.cputype, 4);
	return id;
}

void aot_map(darling_emu_arm64_process& process, const std::string& directory, const darling_emu_arm64_image& image)
{
	static const uint8_t no_uuid[16] = {};
	if (std::memcmp(image.uuid, no_uuid, sizeof(no_uuid)) == 0)
		return;
	auto& aot = *process.aot;
	std::lock_guard lock(aot.mutex);
	auto [it, fresh] = aot.seen.try_emplace(aot_id(image));
	if (fresh)
		aot_load(process, aot, directory, image, it->second);
	const auto& header = it->second.header;
	// The library's code is mapped where its translations were made: they are used from now on.
	if (it->second.loaded && same_mapping(header.image, image))
		aot.activated += A64::Jit::ActivateCachedRange(*process.code, header.code_start, header.code_end);
}

// Where the translations of shared caches are, for this backend.
std::string shared_aot_directory(const aot_store& aot)
{
	return aot.shared_directory + "/" + aot.directory.substr(aot.directory.rfind('/') + 1);
}

// Whether there are other translations of a shared cache than the ones this process loaded, which have most of what it
// translated of the cache by itself.
bool newer_translations(darling_emu_arm64_process& process)
{
	auto& aot = *process.aot;
	if (A64::Jit::ImageCacheGrowth(*process.code) < adoption_threshold)
		return false;
	std::lock_guard lock(aot.mutex);
	return std::any_of(aot.shared_caches.begin(), aot.shared_caches.end(), [&](const auto& image) {
		const auto it = aot.seen.find(aot_id(image));
		struct stat st;
		if (it == aot.seen.end() || stat(aot_path(shared_aot_directory(aot), image).c_str(), &st) != 0 ||
			it->second.file == file_identity(st))
			return false;
		auto blocks = A64::Jit::GetDynamicDescriptors(*process.code, image.address, image.address + image.size);
		if (blocks.size() < adoption_threshold)
			return false;
		aot_file_header header;
		uint8_t key[16];
		const int fd = aot_file(aot, shared_aot_directory(aot), image, header, key, st);
		if (fd < 0)
			return false;
		std::sort(blocks.begin(), blocks.end(), [](uint64_t a, uint64_t b) { return aot_pc(a) < aot_pc(b); });
		const size_t there = A64::Jit::CountInImageRegion(fd, aot_region_offset, key, header.build_id, blocks);
		close(fd);
		return there >= adoption_threshold && blocks.size() - there <= blocks.size() / adoption_missing;
	});
}

// Translations a process makes are its own memory, those from a file are shared by all. Programs that start together
// before a shared cache has translations each make the same ones: when the file is there, or has more than before, they
// empty their cache as when it is full, and load it again. What is in no file is translated again when it is needed.
// Called by a CPU between two runs.
void adopt_newer_translations(darling_emu_arm64_process& process)
{
	auto& aot = *process.aot;
	if (aot.shared_cache_changed || (process.cache && process.cache->reset)) {
		aot.next_adoption = INT64_MAX;
		return;
	}
	if (!newer_translations(process))
		return;
	if (process.cache)
		save_cache(process);

	std::unique_lock lock(process.mutex);
	pthread_mutex_lock(&process.run_mutex);
	// A fork is being prepared, or another CPU empties the cache: next time.
	const bool free = !process.stopping;
	if (free) {
		process.resetting = true;
		process.stopping = true;
		for (auto* cpu : process.cpus) {
			if (cpu && cpu->running.load())
				cpu->jit.HaltExecution(code_low_halt);
		}
	}
	pthread_mutex_unlock(&process.run_mutex);
	lock.unlock();
	if (!free)
		return;
	wait_until_stopped(process);
	{
		std::lock_guard mapping_lock(process.mapping_mutex);
		if (!aot.shared_cache_changed) {
			A64::Jit::ResetCode(*process.code);
			std::vector<darling_emu_arm64_image> mapped, shared_caches;
			if (process.cache) {
				auto& cache = *process.cache;
				std::scoped_lock cache_lock(cache.save_mutex, cache.mutex);
				for (const auto& r : cache.images) {
					if (!r.pending)
						mapped.push_back(r.image);
				}
				cache.images.clear();
				load_cache(process, cache);
				cache.saved_growth = 0;
			}
			{
				std::lock_guard aot_lock(aot.mutex);
				aot.seen.clear();
				shared_caches = aot.shared_caches;
			}
			{
				std::lock_guard record_lock(aot.record_mutex);
				aot.recorded_growth = 0;
			}
			for (const auto& image : mapped) {
				map_image_translations(&process, &image);
				aot_map(process, aot.directory, image);
			}
			for (const auto& image : shared_caches)
				aot_map(process, shared_aot_directory(aot), image);
		}
	}
	process.resetting = false;
	process.stopping = process.paused;
	pthread_cond_broadcast(&process.run_changed);
	pthread_mutex_unlock(&process.run_mutex);
}

} // namespace

void darling_emu_arm64_map_image(darling_emu_arm64_process* process, const darling_emu_arm64_image* image)
{
	if (!process || !image || !image->size)
		return;
	std::lock_guard lock(process->mapping_mutex);
	map_image_translations(process, image);
	// After the persistent cache's handling, which drops translations it does not know for this range.
	if (process->aot && process->code)
		aot_map(*process, process->aot->directory, *image);
}

long darling_emu_arm64_shared_cache_open(darling_emu_arm64_process* process, const char* directory)
{
	if (!process || !directory || !process->aot)
		return -1;
	process->aot->shared_directory = directory;
	return 0;
}

int darling_emu_arm64_shared_cache_record_name(const darling_emu_arm64_image* image, char* buffer, size_t size)
{
	size_t n = 0;
	for (uint8_t b : image->uuid) {
		if (n + 3 > size)
			return -1;
		n += std::snprintf(buffer + n, size - n, "%02x", b);
	}
	const int rest = std::snprintf(buffer + n, size - n, "-%x.used", image->cputype);
	return rest > 0 && static_cast<size_t>(rest) < size - n ? static_cast<int>(n) + rest : -1;
}

void darling_emu_arm64_shared_cache_remember_file(darling_emu_arm64_process* process, const darling_emu_arm64_image* image,
	int fd)
{
	char name[64], path[PATH_MAX], known[PATH_MAX];
	if (!process || !image || !process->aot || process->aot->shared_directory.empty() ||
		darling_emu_arm64_shared_cache_record_name(image, name, sizeof(name)) <= 0)
		return;
	const ssize_t length = readlink(("/proc/self/fd/" + std::to_string(fd)).c_str(), path, sizeof(path) - 1);
	if (length <= 0 || length >= static_cast<ssize_t>(sizeof(path)) - 1 || path[0] != '/')
		return;
	path[length] = 0;
	const std::string base = process->aot->shared_directory + "/" + std::string(name, std::strcspn(name, "."));
	const std::string link = base + ".file";
	if (symlink(path, link.c_str()) == 0 || errno != EEXIST)
		return;
	const ssize_t old = readlink(link.c_str(), known, sizeof(known));
	if (old == length && std::memcmp(known, path, static_cast<size_t>(length)) == 0)
		return;
	const std::string temporary = base + ".file.tmp." + std::to_string(getpid());
	if (symlink(path, temporary.c_str()) == 0 && rename(temporary.c_str(), link.c_str()) != 0)
		unlink(temporary.c_str());
}

void darling_emu_arm64_map_shared_cache(darling_emu_arm64_process* process, const darling_emu_arm64_image* image)
{
	if (!process || !image || !image->size)
		return;
	std::lock_guard mapping_lock(process->mapping_mutex);
	invalidate_all(*process, image->address, image->size, false);
	if (!process->aot || !process->code || process->aot->shared_directory.empty())
		return;
	auto& aot = *process->aot;
	{
		std::lock_guard lock(aot.mutex);
		if (std::none_of(aot.shared_caches.begin(), aot.shared_caches.end(), [&](const auto& c) { return same_image(c, *image); }))
			aot.shared_caches.push_back(*image);
	}
	const uint64_t regions = aot.regions;
	aot_map(*process, shared_aot_directory(aot), *image);
	const int64_t now = monotonic_now();
	if (aot.regions == regions)
		aot.next_record = now + record_interval;
	aot.next_adoption = now + adoption_interval;
}

long darling_emu_arm64_aot_open(darling_emu_arm64_process* process, const char* directory)
{
	if (!process || !directory || !process->code || process->aot || !backend_build_id())
		return -1;
	uint64_t area = 0, pool_begin = 0, pool_end = 0;
	A64::Jit::ImageAreaLayout(*process->code, area, pool_begin, pool_end);
	if (!area)
		return -1;
	auto aot = std::make_unique<aot_store>();
	char name[32];
	std::snprintf(name, sizeof(name), "%016llx", static_cast<unsigned long long>(backend_build_id()));
	aot->directory = std::string(directory) + "/" + name;
	aot->build_id = backend_build_id();
	aot->config_hash = config_hash(process->config(), process->flags);
	process->aot = std::move(aot);
	return 0;
}

void darling_emu_arm64_aot_get_stats(darling_emu_arm64_process* process, darling_emu_arm64_aot_stats* stats)
{
	*stats = {};
	if (!process || !process->aot)
		return;
	stats->regions = process->aot->regions;
	stats->blocks = process->aot->blocks;
	stats->activated = process->aot->activated;
	stats->translated = A64::Jit::ImageCacheGrowth(*process->code);
}

int darling_emu_arm64_aot_build_name(char* buffer, size_t size)
{
	if (!backend_build_id())
		return -1;
	return std::snprintf(buffer, size, "%016llx", static_cast<unsigned long long>(backend_build_id()));
}

void darling_emu_arm64_aot_layout(darling_emu_arm64_process* process, uint64_t* area_size, uint64_t* pool_begin,
	uint64_t* pool_end)
{
	*area_size = *pool_begin = *pool_end = 0;
	if (process && process->code)
		A64::Jit::ImageAreaLayout(*process->code, *area_size, *pool_begin, *pool_end);
}

long darling_emu_arm64_aot_translate(darling_emu_arm64* cpu, const darling_emu_arm64_image* image,
	uint64_t code_start, uint64_t code_end, const uint64_t* seeds, size_t seed_count,
	darling_emu_arm64_aot_region* region, const char* directory)
{
	if (!cpu || !image || !region || !directory || code_start >= code_end || !backend_build_id())
		return -1;
	auto& process = cpu->process;
	{
		std::lock_guard lock(process.mutex);
		if (any_running(process))
			return -1;
	}
	if (!process.code ||
		!A64::Jit::BeginImageRegion(*process.code, region->region_offset, region->region_size, region->pool_offset,
			region->pool_size))
		return -1;
	aot_file_header header{};
	std::memcpy(header.magic, aot_magic, sizeof(header.magic));
	header.abi_version = DARLING_EMU_ARM64_ABI_VERSION;
	header.build_id = backend_build_id();
	header.config_hash = config_hash(process.config(), process.flags);
	header.image = *image;
	header.code_start = code_start;
	header.code_end = code_end;
	uint8_t key[16];
	aot_key(header, key);
	char name[32];
	std::snprintf(name, sizeof(name), "%016llx", static_cast<unsigned long long>(backend_build_id()));
	const std::string sub = std::string(directory) + "/" + name;
	const std::string path = aot_path(sub, *image);
	if (region->extend) {
		const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
		const size_t blocks = fd >= 0 ? A64::Jit::ExtendImageRegion(*process.code, fd, aot_region_offset, key, header.build_id) : 0;
		if (fd >= 0)
			close(fd);
		if (!blocks) {
			A64::Jit::EndImageRegion(*process.code);
			return -1;
		}
	}
	darling_emu_arm64* const outer = running_cpu;
	running_cpu = cpu;
	// Every seed and every block a translation leads to directly (branch targets, return addresses after calls)
	// within the library's code, at the FPCR processes start with (0: the location descriptor is the address).
	std::vector<uint64_t> work(seeds, seeds + seed_count);
	std::reverse(work.begin(), work.end());
	std::unordered_set<uint64_t> queued(work.begin(), work.end());
	std::vector<uint64_t> successors;
	long translated = 0;
	bool failed = false;
	constexpr uint64_t pc_mask = (uint64_t{1} << 56) - 1;
	while (!work.empty()) {
		if (A64::Jit::ImageRegionUsed(*process.code) + aot_region_margin > region->region_size)
			break;
		const uint64_t pc = work.back();
		work.pop_back();
		if (pc < code_start || pc >= code_end || pc % 4)
			continue;
		successors.clear();
		try {
			if (cpu->jit.PretranslateCollect(pc, successors))
				translated++;
		} catch (const std::exception&) {
			// The region's constant pool slice is full: the translation stopped half way.
			failed = true;
			break;
		}
		cpu->event.reset();
		if (region->seeds_only)
			continue;
		for (uint64_t next : successors) {
			next &= pc_mask;
			if (next >= code_start && next < code_end && queued.insert(next).second)
				work.push_back(next);
		}
	}
	running_cpu = outer;
	region->region_used = A64::Jit::ImageRegionUsed(*process.code, &region->pool_used);
	region->blocks = static_cast<uint64_t>(translated);
	region->file_size = 0;
	long result = !failed && region->extend ? 0 : -1;
	int error = 0;
	if (!failed && translated) {
		mkdir(sub.c_str(), 0755);
		const std::string temporary = path + ".tmp." + std::to_string(getpid());
		const int fd = open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0644);
		FILE* file = fd >= 0 ? fdopen(fd, "wb") : nullptr;
		result = -2;
		error = errno;
		if (file) {
			errno = 0;
			static const char zeros[aot_region_offset] = {};
			bool ok = std::fwrite(&header, sizeof(header), 1, file) == 1 &&
				std::fwrite(zeros, 1, aot_region_offset - sizeof(header), file) == aot_region_offset - sizeof(header);
			const size_t written = ok ? A64::Jit::SaveImageRegion(*process.code, file, key, header.build_id) : 0;
			// None of the blocks can be kept, as in a library without functions of its own: that is no write error.
			const bool nothing = ok && !written && !std::ferror(file);
			ok = written != 0 && std::fflush(file) == 0;
			ok = std::fclose(file) == 0 && ok;
			if (nothing) {
				result = -1;
				unlink(temporary.c_str());
			} else if (ok && rename(temporary.c_str(), path.c_str()) == 0) {
				region->file_size = aot_region_offset + written;
				result = translated;
			} else {
				error = errno ? errno : EIO;
				unlink(temporary.c_str());
			}
		} else if (fd >= 0) {
			close(fd);
			unlink(temporary.c_str());
		}
	}
	A64::Jit::EndImageRegion(*process.code);
	if (result == -2)
		errno = error;
	return result;
}

void darling_emu_arm64_cache_save(darling_emu_arm64_process* process)
{
	if (process && process->cache)
		save_cache(*process);
}

void darling_emu_arm64_cache_get_stats(darling_emu_arm64_process* process, darling_emu_arm64_cache_stats* stats)
{
	*stats = {};
	if (!process || !process->cache)
		return;
	stats->loaded = process->cache->loaded;
	stats->activated = process->cache->activated;
	stats->translated = A64::Jit::ImageCacheGrowth(*process->code);
	stats->saved = process->cache->saved;
}
