// SPDX-License-Identifier: GPL-3.0-only
// The dyld calls Apple's objc4 makes: forwarders to the entries our dyld publishes through _dyld_func_lookup, like libsystem_dl.c.
// Interface facts only, see src/startup/mldr/macos/PROVENANCE.md. Names and signatures are those of mach-o/dyld_priv.h.
typedef unsigned long size_t;
typedef unsigned int u32;
struct mach_header;

extern void *libsystem_dyld_entry(const char *);
extern void libsystem_dyld_lock(void);
extern void libsystem_dyld_unlock(void);

#define ENTRY(slot, name) (slot ? slot : (slot = libsystem_dyld_entry(name)))
// The slots are zero-initialised data, so the image needs no rebase.
static void *objc_register_fn, *dlopen_header_fn, *image_slide_fn, *header_of_addr_fn, *path_of_addr_fn, *immutable_fn, *cache_range_fn, *cache_over_fn, *prog_header_fn;

// dyld calls mapped for every loaded image from inside this call, so the dyld lock is held, as Apple's libdyld holds it.
void _dyld_objc_notify_register(void *mapped, void *init, void *unmapped)
{
	ENTRY(objc_register_fn, "__dyld_objc_notify_register");
	libsystem_dyld_lock();
	((void (*)(void *, void *, void *))objc_register_fn)(mapped, init, unmapped);
	libsystem_dyld_unlock();
}

const struct mach_header *_dyld_get_dlopen_image_header(void *handle)
{
	return ((const struct mach_header *(*)(void *))ENTRY(dlopen_header_fn, "__dyld_get_dlopen_image_header"))(handle);
}

// dyld walks the load commands of whatever it is handed; the host answers 0 for a buffer that is not a header, so do we.
long _dyld_get_image_slide(const struct mach_header *mh)
{
	if (!mh || *(const u32 *)mh != 0xfeedfacf) return 0;
	return ((long (*)(const struct mach_header *))ENTRY(image_slide_fn, "__dyld_get_image_slide"))(mh);
}

const struct mach_header *dyld_image_header_containing_address(const void *addr)
{
	return ((const struct mach_header *(*)(const void *))ENTRY(header_of_addr_fn, "__dyld_get_image_header_containing_address"))(addr);
}

const char *dyld_image_path_containing_address(const void *addr)
{
	return ((const char *(*)(const void *))ENTRY(path_of_addr_fn, "__dyld_image_path_containing_address"))(addr);
}

_Bool _dyld_is_memory_immutable(const void *addr, size_t length)
{
	return ((_Bool (*)(const void *, size_t))ENTRY(immutable_fn, "__dyld_is_memory_immutable"))(addr, length);
}

// dyld leaves *length alone when there is no shared cache; objc4 reads it only after a non-NULL return, but a caller that does not gets 0.
const void *_dyld_get_shared_cache_range(size_t *length)
{
	if (length) *length = 0;
	return ((const void *(*)(size_t *))ENTRY(cache_range_fn, "__dyld_get_shared_cache_range"))(length);
}

_Bool dyld_shared_cache_some_image_overridden(void)
{
	return ((_Bool (*)(void))ENTRY(cache_over_fn, "__dyld_shared_cache_some_image_overridden"))();
}

// The mach header of the main executable, which dyld maps and keeps for the life of the process.
void *_NSGetMachExecuteHeader(void)
{
	return ((void *(*)(void))ENTRY(prog_header_fn, "__dyld_get_prog_image_header"))();
}

// ---- what a shared cache would answer; there is none, so every lookup finds nothing
// The class and protocol callbacks are blocks in Apple's header; none is ever called, so they are plain pointers here.
const void *_dyld_get_objc_selector(const char *name) { (void)name; return 0; }
void _dyld_for_each_objc_class(const char *name, void *callback) { (void)name; (void)callback; }
void _dyld_for_each_objc_protocol(const char *name, void *callback) { (void)name; (void)callback; }

// ---- the program's SDK version
struct build_version { u32 platform, version; };
struct mh64 { u32 magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; };
struct lcmd { u32 cmd, cmdsize; };
extern long write(int, const void *, size_t);
extern void _exit(int);

// The macOS version each os-version set of dyld_priv.h stands for. Only the sets objc4 asks about have a row; another one stops
// the process, because a guess would answer yes or no for a binary whose SDK we have not compared.
static const struct { u32 set, macos; } os_sets[] = {
	{ 0x007e20901, 0x000a0e00 }, // dyld_fall_2018_os_versions: macOS 10.14
	{ 0x007e40901, 0x000a1000 }, // dyld_fall_2020_os_versions: macOS 10.16
};

_Bool dyld_program_sdk_at_least(struct build_version want)
{
	if (want.platform == 0xffffffffu) {
		unsigned i = 0;
		while (i < sizeof os_sets / sizeof os_sets[0] && os_sets[i].set != want.version) i++;
		if (i == sizeof os_sets / sizeof os_sets[0]) {
			static const char msg[] = "libSystem: dyld_program_sdk_at_least does not know this os-version set\n";
			write(2, msg, sizeof msg - 1);
			_exit(72);
		}
		want.platform = 1; // PLATFORM_MACOS: the sets name no platform, and our guests are macOS programs
		want.version = os_sets[i].macos;
	}
	const struct mh64 *mh = _NSGetMachExecuteHeader();
	if (mh->magic != 0xfeedfacf) return 0;
	const char *p = (const char *)(mh + 1), *end = p + mh->sizeofcmds;
	for (u32 i = 0; i < mh->ncmds && p + sizeof(struct lcmd) <= end; i++) {
		const u32 *c = (const u32 *)p;
		if (c[1] < 8 || c[1] > (size_t)(end - p)) break;
		if (c[0] == 0x32 && c[1] >= 24 && c[2] == want.platform && c[4] >= want.version) return 1; // LC_BUILD_VERSION: platform, minos, sdk
		if (c[0] == 0x24 && c[1] >= 16 && want.platform == 1 && c[3] >= want.version) return 1; // LC_VERSION_MIN_MACOSX: version, sdk
		p += c[1];
	}
	return 0;
}
