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

long _dyld_get_image_slide(const struct mach_header *mh)
{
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
