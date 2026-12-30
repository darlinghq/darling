#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	const char *path = "/System/Library/Frameworks/VideoToolbox.framework/Versions/A/VideoToolbox";
	void *h = dlopen(path, RTLD_NOW | RTLD_FIRST);
	if (!h) {
		fprintf(stderr, "FAIL: dlopen %s: %s\n", path, dlerror());
		return 1;
	}

	CFStringRef *sym = (CFStringRef *)dlsym(h, "kVTCompressionPropertyKey_ThrottleForBackground");
	if (!sym || !*sym) {
		fprintf(stderr, "FAIL: missing or NULL kVTCompressionPropertyKey_ThrottleForBackground\n");
		return 1;
	}
	if (CFGetTypeID(*sym) != CFStringGetTypeID() || CFStringGetLength(*sym) == 0) {
		fprintf(stderr, "FAIL: kVTCompressionPropertyKey_ThrottleForBackground is not a non-empty CFString\n");
		return 1;
	}

	printf("PASS: videotoolbox_throttle_key\n");
	return 0;
}
