#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	const char *path = "/System/Library/Frameworks/ImageIO.framework/Versions/A/ImageIO";
	void *h = dlopen(path, RTLD_NOW | RTLD_FIRST);
	if (!h) {
		fprintf(stderr, "FAIL: dlopen %s: %s\n", path, dlerror());
		return 1;
	}

	const char *keys[] = {
		"kCGImageSourceCreateUnpremultipliedPNG",
		"kCGImageSourceEnableRestrictedDecoding",
		"kCGImageSurfaceFormatRequest",
	};
	const size_t nkeys = sizeof(keys) / sizeof(keys[0]);
	CFMutableSetRef seen = CFSetCreateMutable(kCFAllocatorDefault, (CFIndex)nkeys, &kCFTypeSetCallBacks);
	if (!seen) {
		fprintf(stderr, "FAIL: CFSetCreateMutable returned NULL\n");
		return 1;
	}

	int failures = 0;
	for (size_t i = 0; i < nkeys; i++) {
		CFStringRef *sym = (CFStringRef *)dlsym(h, keys[i]);
		if (!sym || !*sym) {
			fprintf(stderr, "FAIL: missing or NULL key %s\n", keys[i]);
			failures++;
			continue;
		}
		if (CFGetTypeID(*sym) != CFStringGetTypeID() || CFStringGetLength(*sym) == 0) {
			fprintf(stderr, "FAIL: %s is not a non-empty CFString\n", keys[i]);
			failures++;
			continue;
		}
		CFSetAddValue(seen, *sym);
	}
	if (failures == 0 && CFSetGetCount(seen) != (CFIndex)nkeys) {
		fprintf(stderr, "FAIL: duplicate ImageIO key values\n");
		failures++;
	}
	CFRelease(seen);

	if (failures != 0)
		return 1;
	printf("PASS: imageio_private_keys\n");
	return 0;
}
