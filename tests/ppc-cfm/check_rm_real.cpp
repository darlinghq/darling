// SPDX-License-Identifier: GPL-3.0-only
// What an application's resource calls find after the launch setup of LaunchCFMApp (cfm_file_load, cfm_resfork_open), on
// Darling's own reader of resource files: src/frameworks/CoreServices/src/CarbonCore/ResourcesImpl.cpp, compiled as it is
// (tests/ppc-cfm/rm_shim stands in for the Carbon headers). The host's open_resource_file does what FSOpenResourceFile does
// with the class (Resources(path, mode, resourceFork), a thrown OSErr for an error) and makes the file current; getxattr is a
// table of this test. The limit: the parser and the Resources class are Darling's; FSOpenResFile, ResError and UseResFile are not run
// here, and cfm_rm_open's use of them is pinned by check_resource.c. The forks are made by hand from "More Macintosh Toolbox",
// Resource Manager (the resource file format): a 16-byte header, the data (each resource a 4-byte length and its bytes), and the map
// (a copy of the header, the attributes, the type list with its reference lists, and the names). A synthetic cursor stands for what
// GetCursor reads.
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Endian.h>
#include "ResourcesImpl.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <map>
#include <string>
#include <vector>

extern "C" {
#include "cfm_file.h"
#include "cfm_host_posix.h"
#include "cfm_low_probe.h"
#include "cfm_resfork.h"
#include "cfm_tmp.h"

}

// Resources.cpp, which this test is without, has the list of open files: here no loader closes one
bool _ResourceStillThere(const Resources::ResourceData *, uint64_t, ResType, Handle)
{
	return true;
}

// ResourcesImpl.cpp asks the File Manager where a file's content is; here it is the file itself
const std::string& fsContentPath(const std::string& path) { return path; }

static int checks, failures;
#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

// ---- what ResourcesImpl.cpp calls of the rest of CarbonCore ----

static int disposed_handles;
extern "C" void _MemorySetResourceHandle(Handle, bool) {}  // the handle's resource bit: tests/src/resource_handle_state.c
void DisposeHandle(Handle h) { if (h) { disposed_handles++; free(*h); free(h); } }
long GetHandleSize(Handle h) { return h && *h ? 0 : 0; }
OSErr PtrToHand(const void *src, Handle *dst, long size)
{
	*dst = (Handle)malloc(sizeof(Ptr));
	**dst = (Ptr)malloc(size ? size : 1);
	memcpy(**dst, src, size);
	return 0;
}
Handle NewEmptyHandle(void) { Handle h = (Handle)malloc(sizeof(Ptr)); *h = nullptr; return h; }
void ReallocateHandle(Handle h, Size n) { free(*h); *h = (Ptr)malloc(n ? n : 1); }
int32_t CoreEndianFlipData(uint32_t, uint32_t, int16_t, void *, unsigned long, Boolean) { return 0; }

// the extended attributes of the files of this test, by path
static std::map<std::string, std::vector<uint8_t>> xattrs;

extern "C" ssize_t cfm_test_getxattr(const char *path, const char *name, void *value, size_t size, uint32_t, int)
{
	auto it = xattrs.find(path);

	if (strcmp(name, "com.apple.ResourceFork") != 0 || it == xattrs.end()) {
		errno = ENODATA;
		return -1;
	}
	if (size != 0)
		memcpy(value, it->second.data(), size < it->second.size() ? size : it->second.size());
	return (ssize_t)it->second.size();
}

extern "C" int cfm_test_setxattr(const char*, const char*, const void*, size_t, uint32_t, int)
{
	errno = ENOTSUP;
	return -1;
}

extern "C" int cfm_test_removexattr(const char*, const char*, int)
{
	errno = ENOTSUP;
	return -1;
}

// ---- the Resource Manager as far as the launcher uses it: the open resource files, and the current one ----

static std::vector<Resources *> open_files;
static Resources *current;

static void reset_manager()
{
	for (Resources *r : open_files)
		delete r;
	open_files.clear();
	current = nullptr;
}

static enum cfm_resfork_status open_resource_file(void *, const char *path, int data_fork, char *err, size_t cap)
{
	try {
		Resources *r = new Resources(path, fsRdPerm, !data_fork);

		open_files.push_back(r);
		current = r;
		return CFM_RESFORK_OPENED;
	} catch (OSErr e) {
		if (e == eofErr)
			return CFM_RESFORK_NONE;
		snprintf(err, cap, "error %d", e);
		return CFM_RESFORK_FAILED;
	}
}

// what Get1Resource finds in the current resource file
static bool get1(uint32_t type, int16_t id, std::vector<uint8_t> &out)
{
	if (!current)
		return false;
	auto t = current->data().find(type);
	if (t == current->data().end())
		return false;
	auto r = t->second.idMap.find(id);
	if (r == t->second.idMap.end())
		return false;
	out = r->second->dataBacking;
	return true;
}

// ---- resource files made by hand ----

struct res { uint32_t type; int16_t id; std::vector<uint8_t> data; };

static void p16(std::vector<uint8_t> &b, size_t at, unsigned v) { b[at] = (uint8_t)(v >> 8); b[at + 1] = (uint8_t)v; }
static void p32(std::vector<uint8_t> &b, size_t at, uint32_t v) { p16(b, at, v >> 16); p16(b, at + 2, v & 0xFFFF); }

// resources of one type are next to each other
static std::vector<uint8_t> resource_file(const std::vector<res> &list)
{
	size_t data_len = 0, types = 0, map_len, map_at, ref_at;
	std::vector<uint32_t> order;

	for (const res &r : list) {
		data_len += 4 + r.data.size();
		if (order.empty() || order.back() != r.type)
			order.push_back(r.type);
	}
	types = order.size();
	map_len = 28 + 2 + 8 * types + 12 * list.size();
	map_at = 256 + data_len;
	std::vector<uint8_t> f(map_at + map_len, 0);
	p32(f, 0, 256); p32(f, 4, (uint32_t)map_at); p32(f, 8, (uint32_t)data_len); p32(f, 12, (uint32_t)map_len);
	std::vector<size_t> offsets;
	size_t at = 256;
	for (const res &r : list) {
		offsets.push_back(at - 256);
		p32(f, at, (uint32_t)r.data.size());
		memcpy(&f[at + 4], r.data.data(), r.data.size());
		at += 4 + r.data.size();
	}
	memcpy(&f[map_at], &f[0], 16);
	p16(f, map_at + 24, 28);                // the type list is at 28 of the map
	p16(f, map_at + 26, (unsigned)map_len); // the name list is after the map: there are no names
	p16(f, map_at + 28, (unsigned)types - 1);
	ref_at = 2 + 8 * types;                 // of the type list: the reference lists follow the types
	size_t listed = 0;
	for (size_t t = 0; t < types; t++) {
		size_t count = 0;
		for (const res &r : list)
			count += r.type == order[t];
		p32(f, map_at + 30 + 8 * t, order[t]);
		p16(f, map_at + 30 + 8 * t + 4, (unsigned)count - 1);
		p16(f, map_at + 30 + 8 * t + 6, (unsigned)(ref_at + 12 * listed));
		for (size_t i = 0; i < count; i++, listed++) {
			size_t ref = map_at + 28 + ref_at + 12 * listed;

			p16(f, ref, (uint16_t)list[listed].id);
			p16(f, ref + 2, 0xFFFF);                      // no name
			f[ref + 4] = 0;                               // attributes
			f[ref + 5] = (uint8_t)(offsets[listed] >> 16); f[ref + 6] = (uint8_t)(offsets[listed] >> 8); f[ref + 7] = (uint8_t)offsets[listed];
		}
	}
	return f;
}

static std::vector<uint8_t> cursor_bytes()
{
	std::vector<uint8_t> cursor(68);

	for (size_t i = 0; i < cursor.size(); i++)
		cursor[i] = (uint8_t)(0x11 + i);
	return cursor;
}

static std::vector<uint8_t> app_fork_bytes()
{
	return resource_file({ { 'CURS', 5, cursor_bytes() }, { 'TEST', 128, { 'h', 'e', 'l', 'l', 'o' } }, { 'TEST', 129, { 'w', 'o', 'r', 'l', 'd' } } });
}

// ---- the launch setup ----

static struct cfm_posix posix_state;
static int windowed;

static uint32_t fake_call(uint32_t, uint32_t) { return 0; }

static unsigned files_in_tmp()
{
	DIR *d = opendir(tmp_dir);
	struct dirent *e;
	unsigned n = 0;

	while (d && (e = readdir(d)))
		n += e->d_name[0] != '.';
	if (d)
		closedir(d);
	return n;
}

// the setup cfm_main does between loading the file and running it, on a file at path: its status; err has the reason
static enum cfm_resfork_status setup(const char *path, char *err, size_t cap)
{
	static uintptr_t hint = 0x50000000u;
	struct cfm_host h;
	struct cfm_file f;

	if (windowed) {
		cfm_posix_destroy_window(&posix_state);
		if (!cfm_posix_init_window(&posix_state, 64ULL * 1024 * 1024, 0x00100000u, fake_call, &h)) {
			if (err != NULL && cap > 0)
				snprintf(err, cap, "cannot initialize guest window");
			return CFM_RESFORK_FAILED;
		}
	} else {
		cfm_posix_init(&posix_state, hint, fake_call, &h);
		hint += 0x01000000u;
	}
	h.open_resource_file = open_resource_file;
	memset(&f, 0, sizeof f);
	if (!cfm_file_load(path, &h, &f, err, cap))
		return CFM_RESFORK_FAILED;
	return cfm_resfork_open(path, &f, &h, err, cap);
}

static const std::vector<uint8_t> container = { 'J', 'o', 'y', '!', 'p', 'e', 'f', 'f', 'p', 'w', 'p', 'c', 1, 2, 3, 4 };

static void check_found(const char *what)
{
	std::vector<uint8_t> got;
	std::string s(what);

	CHECK((s + ": one resource file is open").c_str(), open_files.size() == 1);
	CHECK((s + ": and it is the current one").c_str(), current == open_files[0]);
	CHECK((s + ": the cursor is found, byte for byte").c_str(), get1('CURS', 5, got) && got == cursor_bytes());
	CHECK((s + ": TEST 128 is found").c_str(), get1('TEST', 128, got) && std::string(got.begin(), got.end()) == "hello");
	CHECK((s + ": TEST 129 is found").c_str(), get1('TEST', 129, got) && std::string(got.begin(), got.end()) == "world");
	CHECK((s + ": a resource the fork does not have is not").c_str(), !get1('TEST', 130, got) && !get1('CURS', 6, got));
}

int main()
{
	if (!cfm_test_probe_low_space(0x50000000u))
		windowed = 1;
	char path[TMP_PATH], err[200];
	std::vector<uint8_t> fork = app_fork_bytes(), file, got;

	tmp_init("cfm_rm_real");
	setenv("TMPDIR", tmp_dir, 1);

	// a MacBinary file: the fork it carries
	file.resize(MACBINARY_HEADER + 128 + fork.size() + MACBINARY_TRAILER);
	file.resize(tmp_macbinary_forked(file.data(), container.data(), container.size(), fork.data(), fork.size()));
	tmp_write("app.bin", file.data(), file.size(), path);
	reset_manager();
	CHECK("a MacBinary file's fork is opened", setup(path, err, sizeof err) == CFM_RESFORK_OPENED);
	check_found("MacBinary");
	CHECK("MacBinary: the temporary file stays while the fork is open", files_in_tmp() == 2);
	cfm_resfork_remove_temporaries();
	CHECK("and is gone when the temporaries are removed (at exit)", files_in_tmp() == 1);

	// a bare file whose fork is the extended attribute
	tmp_write("app.pef", container.data(), container.size(), path);
	xattrs[path] = fork;
	reset_manager();
	CHECK("a bare file's fork is opened", setup(path, err, sizeof err) == CFM_RESFORK_OPENED);
	check_found("xattr");

	// RemoveResource takes the resource out of the file's map; its handle is the caller's afterwards, to dispose of with
	// DisposeHandle (More Macintosh Toolbox, Resource Manager, "RemoveResource"), so removing it must not dispose of it
	{
		Resources::ResourceData *rd = current->data().at('TEST').idMap.at(128);
		OSErr error;
		Handle h = rd->getHandle(error);
		int before = disposed_handles;
		CHECK("RemoveResource: a resource of the file is removed", h != nullptr && current->remove(h));
		CHECK("RemoveResource: its handle is not disposed of", disposed_handles == before);
		CHECK("RemoveResource: the handle keeps its data", h != nullptr && *h != nullptr && memcmp(*h, "hello", 5) == 0);
		CHECK("RemoveResource: the handle is no resource any more", current->dataByHandle(h) == nullptr);
		CHECK("RemoveResource: the resource is gone from the file", !get1('TEST', 128, got) && get1('TEST', 129, got));
		CHECK("RemoveResource: removing the handle again fails", !current->remove(h));
		DisposeHandle(h);
		reset_manager();
		CHECK("RemoveResource: closing the file does not dispose of the removed handle", disposed_handles == before + 1);
	}

	// a bare file with no fork
	xattrs.clear();
	reset_manager();
	CHECK("a bare file with no fork has none", setup(path, err, sizeof err) == CFM_RESFORK_NONE);
	CHECK("no resource file is open and nothing is found", open_files.empty() && current == nullptr && !get1('TEST', 128, got));

	// a MacBinary file whose header says it has no resource fork
	file.resize(MACBINARY_HEADER + 128 + MACBINARY_TRAILER);
	file.resize(tmp_macbinary_forked(file.data(), container.data(), container.size(), container.data(), 0));
	tmp_write("empty.bin", file.data(), file.size(), path);
	reset_manager();
	CHECK("a MacBinary file with no fork has none", setup(path, err, sizeof err) == CFM_RESFORK_NONE && open_files.empty());

	// a MacBinary file whose fork is not a resource file
	std::vector<uint8_t> junk(40, 0x7F);
	file.resize(MACBINARY_HEADER + 128 + junk.size() + MACBINARY_TRAILER);
	file.resize(tmp_macbinary_forked(file.data(), container.data(), container.size(), junk.data(), junk.size()));
	tmp_write("junk.bin", file.data(), file.size(), path);
	reset_manager();
	CHECK("a MacBinary file whose fork is not a resource file is refused",
		setup(path, err, sizeof err) == CFM_RESFORK_FAILED && strstr(err, "not a resource file") != nullptr && open_files.empty());
	CHECK("and leaves no temporary file", files_in_tmp() == 4);

	reset_manager();
	cfm_posix_destroy_window(&posix_state);
	tmp_cleanup();
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
