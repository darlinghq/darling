#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	const char *versioned = "/System/iOSSupport/System/Library/Frameworks/CarPlay.framework/Versions/A/CarPlay";
	const char *current = "/System/iOSSupport/System/Library/Frameworks/CarPlay.framework/CarPlay";

	void *h1 = dlopen(versioned, RTLD_NOW);
	if (!h1) {
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", versioned, dlerror());
		return 1;
	}
	printf("PASS dlopen %s\n", versioned);

	void *h2 = dlopen(current, RTLD_NOW);
	if (!h2) {
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", current, dlerror());
		dlclose(h1);
		return 1;
	}
	printf("PASS dlopen %s\n", current);

	if (h1 != h2) {
		fprintf(stderr, "FAIL: versioned and current CarPlay handles differ (%p != %p)\n", h1, h2);
		dlclose(h2);
		dlclose(h1);
		return 1;
	}
	printf("PASS versioned and current handles match\n");

	if (dlclose(h2) != 0 || dlclose(h1) != 0) {
		fprintf(stderr, "FAIL: dlclose: %s\n", dlerror());
		return 1;
	}
	printf("PASS dlclose\n");
	printf("PASS all\n");
	return 0;
}
