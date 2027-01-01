// CFLAGS: -framework ForceFeedback -framework CoreFoundation
//
// The constants and effect type UUIDs are those of the public headers and hold
// on macOS too. The calls are only made under Darling, which has no force
// feedback devices: the answers there must say so.
#include <ForceFeedback/ForceFeedback.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;

#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL: %s (line %d)\n", #__VA_ARGS__, __LINE__); failures++; } } while (0)
#define CHECK_INVALID(...) CHECK((__VA_ARGS__) == FFERR_INVALIDPARAM)

static void checkType(CFUUIDRef uuid, UInt8 number)
{
	CFUUIDBytes b = CFUUIDGetUUIDBytes(uuid);
	CHECK(b.byte0 == 0xE5 && b.byte1 == 0x59 && b.byte2 == 0xC4 && b.byte3 == number);
	CHECK(b.byte4 == 0xC5 && b.byte6 == 0x11 && b.byte8 == 0x8A && b.byte15 == 0x00);
}

static void checkHeader(void)
{
	checkType(kFFEffectType_ConstantForce_ID, 0x60);
	checkType(kFFEffectType_Sine_ID, 0x63);
	checkType(kFFEffectType_CustomForce_ID, 0x6B);
	CHECK(FF_OK == 0);
	CHECK((UInt32) FFERR_INVALIDPARAM == 0x80000003U);
	CHECK((UInt32) FFERR_NOINTERFACE == 0x80000004U);
	CHECK((UInt32) FFERR_DEVICERELEASED == 0x80040307U);
	CHECK(FFEP_ALLPARAMS == 0x3FF && FFSFFC_SETACTUATORSOFF == 0x20 && FFJOFS_BUTTON31 == 79);
}

static void checkNoDevice(void)
{
	const io_service_t service = 1234;
	FFDeviceObjectReference device = (FFDeviceObjectReference) 1;
	FFEffectObjectReference effect = (FFEffectObjectReference) 1;
	FFCAPABILITIES caps, empty;
	FFEFFESCAPE escape = { sizeof(escape) };
	FFEFFECT parameters = { sizeof(parameters) };
	FFState state = 0xFFFF;
	FFEffectStatusFlag status = 0xFFFF;
	UInt32 value = 0xFFFF;
	UInt8 narrow = 0x55;

	CHECK(FFIsForceFeedback(service) == FFERR_NOINTERFACE);
	CHECK_INVALID(FFIsForceFeedback(0));
	CHECK(FFCreateDevice(service, &device) == FFERR_NOINTERFACE);
	CHECK(device == NULL);
	CHECK_INVALID(FFCreateDevice(service, NULL));
	CHECK_INVALID(FFReleaseDevice(NULL));

	CHECK_INVALID(FFDeviceCreateEffect(NULL, kFFEffectType_Sine_ID, NULL, &effect));
	CHECK(effect == NULL);
	CHECK_INVALID(FFDeviceCreateEffect(NULL, NULL, NULL, NULL));
	CHECK_INVALID(FFDeviceReleaseEffect(NULL, NULL));

	escape.cbOutBuffer = 16;
	CHECK_INVALID(FFDeviceEscape(NULL, &escape));
	CHECK(escape.cbOutBuffer == 16);
	CHECK_INVALID(FFDeviceGetForceFeedbackState(NULL, &state));
	CHECK(state == 0);
	CHECK_INVALID(FFDeviceSendForceFeedbackCommand(NULL, FFSFFC_RESET));
	CHECK_INVALID(FFDeviceSetForceFeedbackProperty(NULL, FFPROP_FFGAIN, &value));
	CHECK_INVALID(FFDeviceGetForceFeedbackProperty(NULL, FFPROP_FFGAIN, &value, sizeof(value)));
	CHECK(value == 0);
	CHECK_INVALID(FFDeviceGetForceFeedbackProperty(NULL, FFPROP_FFGAIN, &narrow, sizeof(narrow)));
	CHECK(narrow == 0x55);
	CHECK_INVALID(FFDeviceSetCooperativeLevel(NULL, NULL, FFSCL_BACKGROUND));
	memset(&caps, 0x55, sizeof(caps));
	memset(&empty, 0, sizeof(empty));
	CHECK_INVALID(FFDeviceGetForceFeedbackCapabilities(NULL, &caps));
	CHECK(memcmp(&caps, &empty, sizeof(caps)) == 0);

	CHECK_INVALID(FFEffectDownload(NULL));
	escape.cbOutBuffer = 16;
	CHECK_INVALID(FFEffectEscape(NULL, &escape));
	CHECK(escape.cbOutBuffer == 16);
	CHECK_INVALID(FFEffectGetEffectStatus(NULL, &status));
	CHECK(status == FFEGES_NOTPLAYING);
	CHECK_INVALID(FFEffectGetParameters(NULL, &parameters, FFEP_ALLPARAMS));
	CHECK(parameters.dwSize == sizeof(parameters));
	CHECK_INVALID(FFEffectSetParameters(NULL, &parameters, FFEP_ALLPARAMS));
	CHECK_INVALID(FFEffectStart(NULL, 1, FFES_SOLO));
	CHECK_INVALID(FFEffectStop(NULL));
	CHECK_INVALID(FFEffectUnload(NULL));
}

int main(void)
{
	checkHeader();
	if (access("/Volumes/SystemRoot", F_OK) == 0)
		checkNoDevice();
	else
		puts("not Darling: calls not made");
	if (!failures)
		puts("PASS");
	return failures != 0;
}
