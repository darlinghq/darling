// SPDX-License-Identifier: GPL-3.0-only
// dlopen and friends: forwarders to the entry points dyld publishes through _dyld_func_lookup (names and signatures: PROVENANCE.md, stage 5).
typedef unsigned long size_t;
typedef struct { const char *dli_fname; void *dli_fbase; const char *dli_sname; void *dli_saddr; } Dl_info;

extern int _dyld_func_lookup(const char *, void **);
extern long write(int, const void *, size_t);
extern void libsystem_dyld_lock(void); // the global dyld lock dlopen itself takes through the helper table
extern void libsystem_dyld_unlock(void);
extern void _exit(int);

// Resolved on first use and kept; the slots are zero-initialised data, so the image needs no rebase.
__attribute__((visibility("hidden"))) void *libsystem_dyld_entry(const char *name)
{
	void *f = 0;
	if (!_dyld_func_lookup(name, &f) || !f) {
		size_t n = 0;
		while (name[n]) n++;
		write(2, "libSystem: dyld has no ", 23);
		write(2, name, n);
		write(2, "\n", 1);
		_exit(72);
	}
	return f;
}

static void *dl_open_fn, *dl_sym_fn, *dl_close_fn, *dl_error_fn, *dl_addr_fn;

void *dlopen(const char *path, int mode)
{
	if (!dl_open_fn) dl_open_fn = libsystem_dyld_entry("__dyld_dlopen_internal");
	return ((void *(*)(const char *, int, void *))dl_open_fn)(path, mode, __builtin_return_address(0));
}

void *dlsym(void *handle, const char *name)
{
	if (!dl_sym_fn) dl_sym_fn = libsystem_dyld_entry("__dyld_dlsym_internal");
	libsystem_dyld_lock();
	void *r = ((void *(*)(void *, const char *, void *))dl_sym_fn)(handle, name, __builtin_return_address(0));
	libsystem_dyld_unlock();
	return r;
}

int dlclose(void *handle)
{
	if (!dl_close_fn) dl_close_fn = libsystem_dyld_entry("__dyld_dlclose");
	libsystem_dyld_lock();
	int r = ((int (*)(void *))dl_close_fn)(handle);
	libsystem_dyld_unlock();
	return r;
}

char *dlerror(void)
{
	if (!dl_error_fn) dl_error_fn = libsystem_dyld_entry("__dyld_dlerror");
	return ((char *(*)(void))dl_error_fn)();
}

int dladdr(const void *addr, Dl_info *info)
{
	if (!dl_addr_fn) dl_addr_fn = libsystem_dyld_entry("__dyld_dladdr");
	libsystem_dyld_lock();
	int r = ((int (*)(const void *, Dl_info *))dl_addr_fn)(addr, info);
	libsystem_dyld_unlock();
	return r;
}

// ---- the image list: forwarders to the dyld entry points of the same names (PROVENANCE.md, stage 5)
typedef unsigned int u32;
struct mach_header;
static void *im_count_fn, *im_header_fn, *im_slide_fn, *im_name_fn, *im_add_fn, *im_remove_fn;

u32 _dyld_image_count(void)
{
	if (!im_count_fn) im_count_fn = libsystem_dyld_entry("__dyld_image_count");
	return ((u32(*)(void))im_count_fn)();
}

const struct mach_header *_dyld_get_image_header(u32 index)
{
	if (!im_header_fn) im_header_fn = libsystem_dyld_entry("__dyld_get_image_header");
	return ((const struct mach_header *(*)(u32))im_header_fn)(index);
}

long _dyld_get_image_vmaddr_slide(u32 index)
{
	if (!im_slide_fn) im_slide_fn = libsystem_dyld_entry("__dyld_get_image_vmaddr_slide");
	return ((long (*)(u32))im_slide_fn)(index);
}

const char *_dyld_get_image_name(u32 index)
{
	if (!im_name_fn) im_name_fn = libsystem_dyld_entry("__dyld_get_image_name");
	return ((const char *(*)(u32))im_name_fn)(index);
}

void _dyld_register_func_for_add_image(void (*fn)(const struct mach_header *, long))
{
	if (!im_add_fn) im_add_fn = libsystem_dyld_entry("__dyld_register_func_for_add_image");
	libsystem_dyld_lock(); // the callback runs for every loaded image: no image may load or unload meanwhile
	((void (*)(void (*)(const struct mach_header *, long)))im_add_fn)(fn);
	libsystem_dyld_unlock();
}

void _dyld_register_func_for_remove_image(void (*fn)(const struct mach_header *, long))
{
	if (!im_remove_fn) im_remove_fn = libsystem_dyld_entry("__dyld_register_func_for_remove_image");
	libsystem_dyld_lock(); // the callback runs for every loaded image: no image may load or unload meanwhile
	((void (*)(void (*)(const struct mach_header *, long)))im_remove_fn)(fn);
	libsystem_dyld_unlock();
}
