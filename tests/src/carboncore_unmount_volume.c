// CFLAGS: -framework CoreServices
// FSUnmountVolumeSync (Files.h), error paths only: no volume is unmounted. Numbers that name no volume are nsvErr
// and the startup volume is refused with fBsyErr, as FSEjectVolumeSync does in Darling. The nsvErr cases, with dissenter left alone, were run on macOS 10.14.4 and 26.7.3;
// the startup volume case is Darling's own.
#include <CoreServices/CoreServices.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_ERR(expr, expected) do { OSStatus e_ = (expr); if (e_ != (expected)) { printf("FAIL line %d: %s returned %d, expected %d\n", __LINE__, #expr, (int) e_, (int) (expected)); g_failures++; } } while (0)

int main(void)
{
	pid_t dissenter = -1;

	CHECK_ERR(FSUnmountVolumeSync(0, 0, &dissenter), nsvErr);
	CHECK(dissenter == -1);
	dissenter = -1;
	CHECK_ERR(FSUnmountVolumeSync(12345, 0, &dissenter), nsvErr);
	CHECK(dissenter == -1);
	dissenter = -1;
	CHECK_ERR(FSEjectVolumeSync(12345, 0, &dissenter), nsvErr);
	CHECK(dissenter == -1);
	CHECK_ERR(FSUnmountVolumeSync(-32768, kFSUnmountVolumeForceUnmount, NULL), nsvErr);
	// -100 is the startup volume; never pass the force flag with it
	dissenter = -1;
	CHECK_ERR(FSUnmountVolumeSync(-100, 0, &dissenter), fBsyErr);
	CHECK(dissenter == -1);
	CHECK_ERR(FSGetVolumeInfo(-100, 0, NULL, kFSVolInfoNone, NULL, NULL, NULL), noErr);

	printf("%s carboncore_unmount_volume: %d failures\n", g_failures ? "FAILED" : "PASSED", g_failures);
	return g_failures != 0;
}
