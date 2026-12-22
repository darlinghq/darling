// CFLAGS: -framework WebKit -Wl,-no_implicit_dylibs
//
// WebKit.framework re-exports /usr/lib/libobjc.A.dylib, as on macOS 26.1, where a binary linked only against
// WebKit binds _OBJC_EHTYPE_id to libobjc through it. Images built that way (Sparkle.framework in iTerm2 2.0)
// otherwise fail in dyld with "Symbol not found: _OBJC_EHTYPE_id ... Expected in WebKit.framework".
// -no_implicit_dylibs keeps the linker from adding libobjc as a direct dependency, so the @catch (id) below
// binds two-level to WebKit; the load commands of the loaded WebKit are checked as well.
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

// the image path is the install name, or its tail under a DYLD_FRAMEWORK_PATH directory
#define WEBKIT_TAIL "/WebKit.framework/Versions/A/WebKit"

static int webkitReexportsLibobjc(void)
{
	for (uint32_t i = 0; i < _dyld_image_count(); i++) {
		const char *path = _dyld_get_image_name(i);
		size_t n = strlen(path), tail = sizeof(WEBKIT_TAIL) - 1;
		if (n < tail || strcmp(path + n - tail, WEBKIT_TAIL) != 0)
			continue;
		const struct mach_header *mh = _dyld_get_image_header(i);
		uint32_t ncmds = mh->ncmds;
		const char *p = (const char *) mh + (mh->magic == MH_MAGIC_64 ? sizeof(struct mach_header_64) : sizeof(struct mach_header));
		for (uint32_t c = 0; c < ncmds; c++, p += ((const struct load_command *) p)->cmdsize) {
			const struct load_command *lc = (const struct load_command *) p;
			if (lc->cmd == LC_REEXPORT_DYLIB && strcmp(p + ((const struct dylib_command *) lc)->dylib.name.offset, "/usr/lib/libobjc.A.dylib") == 0)
				return 1;
		}
	}
	return 0;
}

int main(void)
{
	int ok = 1;
	@try {
		@throw (id) objc_getClass("NSObject");
	} @catch (id e) {
		puts("caught through _OBJC_EHTYPE_id");
	}
	if (!webkitReexportsLibobjc()) {
		puts("FAIL: WebKit has no LC_REEXPORT_DYLIB for /usr/lib/libobjc.A.dylib");
		ok = 0;
	}
	if (ok)
		puts("PASS");
	return !ok;
}
