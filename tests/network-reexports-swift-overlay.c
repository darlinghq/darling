// Copyright (C) 2026 Lubos Dolezel
//
// Network.framework re-exports /usr/lib/swift/libswiftNetwork.dylib, so a symbol of the Swift Network overlay (the
// NWPathMonitor metadata accessor, which Xcode's ContentDelivery.framework binds to Network) resolves when looked up
// through the Network image, and loading Network loads the overlay image. 64-bit guests only; the 32-bit Network
// must merely keep loading.
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
static int image_loaded(const char *suffix)
{
	size_t sl = strlen(suffix);
	for (uint32_t i = 0; i < _dyld_image_count(); i++) {
		const char *n = _dyld_get_image_name(i);
		size_t nl = n ? strlen(n) : 0;
		if (nl >= sl && strcmp(n + nl - sl, suffix) == 0)
			return 1;
	}
	return 0;
}

// dlsym through a handle can also see symbols of plain dependencies, so only the load command proves a re-export.
static int image_reexports(const char *image_suffix, const char *reexported)
{
	size_t sl = strlen(image_suffix);
	for (uint32_t i = 0; i < _dyld_image_count(); i++) {
		const char *n = _dyld_get_image_name(i);
		size_t nl = n ? strlen(n) : 0;
		if (nl < sl || strcmp(n + nl - sl, image_suffix) != 0)
			continue;
		const struct mach_header_64 *mh = (const struct mach_header_64 *) _dyld_get_image_header(i);
		const struct load_command *lc = (const struct load_command *) (mh + 1);
		for (uint32_t c = 0; c < mh->ncmds; c++) {
			if (lc->cmd == LC_REEXPORT_DYLIB) {
				const struct dylib_command *dc = (const struct dylib_command *) lc;
				if (strcmp((const char *) dc + dc->dylib.name.offset, reexported) == 0)
					return 1;
			}
			lc = (const struct load_command *) ((const char *) lc + lc->cmdsize);
		}
	}
	return 0;
}
#endif

int main(void)
{
	int failures = 0;
	void *nw = dlopen("/System/Library/Frameworks/Network.framework/Versions/A/Network", RTLD_LAZY | RTLD_FIRST);
	if (!nw) {
		printf("FAIL: dlopen Network: %s\n", dlerror());
		return 1;
	}
#ifdef __LP64__
	if (!image_loaded("/usr/lib/swift/libswiftNetwork.dylib")) {
		printf("FAIL: libswiftNetwork.dylib was not loaded with Network\n");
		failures++;
	}
	if (!image_reexports("/Network.framework/Versions/A/Network", "/usr/lib/swift/libswiftNetwork.dylib")) {
		printf("FAIL: Network has no LC_REEXPORT_DYLIB for the Swift overlay\n");
		failures++;
	}
	const char *sym = "$s7Network13NWPathMonitorCMa";
	if (!dlsym(nw, sym)) {
		printf("FAIL: %s not found through Network: %s\n", sym, dlerror());
		failures++;
	}
#endif
	if (failures == 0)
		printf("PASS: Network re-exports the Swift overlay\n");
	return failures != 0;
}
