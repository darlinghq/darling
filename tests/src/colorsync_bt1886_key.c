#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	const char *path = "/System/Library/Frameworks/ColorSync.framework/Versions/A/ColorSync";
	void *h = dlopen(path, RTLD_NOW | RTLD_FIRST);
	if (!h) {
		fprintf(stderr, "FAIL: dlopen %s: %s\n", path, dlerror());
		return 1;
	}

	CFStringRef *sym = (CFStringRef *)dlsym(h, "kColorSyncUseBT1886ForCoreVideoGamma");
	if (!sym || !*sym) {
		fprintf(stderr, "FAIL: missing or NULL kColorSyncUseBT1886ForCoreVideoGamma\n");
		return 1;
	}
	if (CFGetTypeID(*sym) != CFStringGetTypeID() || CFStringGetLength(*sym) == 0) {
		fprintf(stderr, "FAIL: kColorSyncUseBT1886ForCoreVideoGamma is not a non-empty CFString\n");
		return 1;
	}

	printf("PASS: colorsync_bt1886_key\n");
	return 0;
}
