// CFLAGS: -fno-objc-arc -framework Foundation -framework SceneKit
// Verifies kC3DGeometryKey measured by black-box runtime probe p-scenekit (09h) on macOS.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

extern NSString * const kC3DGeometryKey;

static int fail_count = 0;

static void expect_cond(int cond, const char *msg)
{
	if (!cond) {
		fprintf(stderr, "FAIL: %s\n", msg);
		fail_count++;
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	expect_cond(kC3DGeometryKey != nil, "kC3DGeometryKey is non-nil");
	if (kC3DGeometryKey != nil) {
		expect_cond([kC3DGeometryKey isKindOfClass:[NSString class]], "kC3DGeometryKey is NSString");
		expect_cond([kC3DGeometryKey isEqualToString:@"kMeshKey"], "kC3DGeometryKey equals kMeshKey");
		expect_cond([kC3DGeometryKey length] == 8, "kC3DGeometryKey length is 8");
	}
	void *sym = dlsym(RTLD_DEFAULT, "kC3DGeometryKey");
	expect_cond(sym == (const void *)&kC3DGeometryKey, "dlsym kC3DGeometryKey matches linked symbol");

	[pool release];
	if (fail_count != 0) {
		fprintf(stderr, "FAILED (%d checks)\n", fail_count);
		return 1;
	}
	printf("OK\n");
	return 0;
}
