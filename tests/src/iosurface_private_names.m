#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

typedef void (*fail_loud_fn)(void);

static int check_fail_loud(void *handle, const char *sym, const char *expected_msg)
{
	fail_loud_fn fn = (fail_loud_fn)dlsym(handle, sym);
	if (!fn) {
		fprintf(stderr, "FAIL: missing symbol %s\n", sym);
		return 1;
	}

	int fds[2];
	if (pipe(fds) != 0) {
		perror("pipe");
		return 1;
	}

	fflush(stdout);
	fflush(stderr);
	pid_t child = fork();
	if (child < 0) {
		perror("fork");
		close(fds[0]);
		close(fds[1]);
		return 1;
	}
	if (child == 0) {
		if (fds[0] != STDERR_FILENO)
			close(fds[0]);
		if (dup2(fds[1], STDERR_FILENO) < 0)
			_exit(126);
		if (fds[1] != STDERR_FILENO)
			close(fds[1]);
		fn();
		_exit(0);
	}

	close(fds[1]);
	char buf[4096];
	char discard[256];
	size_t used = 0;
	for (;;) {
		ssize_t n;
		if (used < sizeof(buf) - 1)
			n = read(fds[0], buf + used, sizeof(buf) - 1 - used);
		else
			n = read(fds[0], discard, sizeof(discard));
		if (n < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (n == 0)
			break;
		if (used < sizeof(buf) - 1)
			used += (size_t)n;
	}
	buf[used] = '\0';
	close(fds[0]);

	int status = 0;
	while (waitpid(child, &status, 0) < 0) {
		if (errno != EINTR) {
			perror("waitpid");
			return 1;
		}
	}

	if (!WIFSIGNALED(status) || WTERMSIG(status) != SIGABRT) {
		fprintf(stderr, "FAIL: %s did not SIGABRT (status=%d)\n", sym, status);
		return 1;
	}
	if (strstr(buf, expected_msg) == NULL) {
		fprintf(stderr, "FAIL: %s stderr missing '%s' (got '%s')\n", sym, expected_msg, buf);
		return 1;
	}
	return 0;
}

int main(void)
{
	@autoreleasepool {
		const char *path = "/System/Library/Frameworks/IOSurface.framework/Versions/A/IOSurface";
		void *h = dlopen(path, RTLD_NOW | RTLD_FIRST);
		if (!h) {
			fprintf(stderr, "FAIL: dlopen %s: %s\n", path, dlerror());
			return 1;
		}

		int failures = 0;

		const char *keys[] = {
			"kIOSurfaceEDRFactor",
			"kIOSurfacePlaneCompressionType",
			"kIOSurfacePreallocPages",
		};
		const size_t nkeys = sizeof(keys) / sizeof(keys[0]);
		CFMutableSetRef seen = CFSetCreateMutable(kCFAllocatorDefault, (CFIndex)nkeys, &kCFTypeSetCallBacks);
		if (!seen) {
			fprintf(stderr, "FAIL: CFSetCreateMutable returned NULL\n");
			return 1;
		}
		int key_failures = 0;
		for (size_t i = 0; i < nkeys; i++) {
			CFStringRef *sym = (CFStringRef *)dlsym(h, keys[i]);
			if (!sym || !*sym) {
				fprintf(stderr, "FAIL: missing or NULL key %s\n", keys[i]);
				key_failures++;
				continue;
			}
			if (CFGetTypeID(*sym) != CFStringGetTypeID() || CFStringGetLength(*sym) == 0) {
				fprintf(stderr, "FAIL: %s is not a non-empty CFString\n", keys[i]);
				key_failures++;
				continue;
			}
			CFSetAddValue(seen, *sym);
		}
		if (key_failures == 0 && CFSetGetCount(seen) != (CFIndex)nkeys) {
			fprintf(stderr, "FAIL: duplicate IOSurface key values\n");
			key_failures++;
		}
		CFRelease(seen);
		failures += key_failures;

		const char *classes[] = {
			"IOSurfaceSharedEvent",
			"IOSurfaceSharedEventListener",
		};
		for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
#ifdef __OBJC2__
			char symname[128];
			snprintf(symname, sizeof(symname), "OBJC_CLASS_$_%s", classes[i]);
			if (!dlsym(h, symname)) {
				fprintf(stderr, "FAIL: missing class symbol %s\n", symname);
				failures++;
			}
#endif
			Class cls = NSClassFromString([NSString stringWithUTF8String:classes[i]]);
			if (!cls || ![cls isSubclassOfClass:[NSObject class]]) {
				fprintf(stderr, "FAIL: NSClassFromString(%s) invalid\n", classes[i]);
				failures++;
				continue;
			}
			id obj = [[cls alloc] init];
			if (!obj) {
				fprintf(stderr, "FAIL: [[%s alloc] init] returned nil\n", classes[i]);
				failures++;
			}
			[obj release];
		}

		failures += check_fail_loud(h, "IOSurfaceGetProtectionOptions", "IOSurface: IOSurfaceGetProtectionOptions is not implemented");
		failures += check_fail_loud(h, "IOSurfaceGetYCbCrMatrix", "IOSurface: IOSurfaceGetYCbCrMatrix is not implemented");
		failures += check_fail_loud(h, "IOSurfaceSetOwnership", "IOSurface: IOSurfaceSetOwnership is not implemented");

		if (failures != 0)
			return 1;
		printf("PASS: iosurface_private_names\n");
		return 0;
	}
}
