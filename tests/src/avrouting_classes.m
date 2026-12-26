// CFLAGS: -framework AVFoundation -framework Foundation -lobjc
//
// AVRouting owns the output device and output context classes. AVFoundation re-exports them, so a program that
// imports one from either framework gets the same class, and no class is implemented twice.
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#import <AVFoundation/AVFoundation.h>

static const char *const names[] = {
	"AVExecutionEnvironment",
	"AVFigEndpointFigRoutingContextOutputDeviceTranslator",
	"AVFigEndpointOutputDeviceImpl",
	"AVFigEndpointUIAgentOutputContextManagerImpl",
	"AVFigEndpointUIAgentOutputDeviceAuthorizationSessionImpl",
	"AVFigRouteDescriptorFigRoutingContextOutputDeviceTranslator",
	"AVFigRouteDescriptorOutputDeviceImpl",
	"AVFigRouteDiscovererOutputDeviceDiscoverySessionFactory",
	"AVFigRouteDiscovererOutputDeviceDiscoverySessionImpl",
	"AVFigRoutingContextOutputContextImpl",
	"AVOutputContext",
	"AVOutputContextCommunicationChannel",
	"AVOutputContextDestinationChange",
	"AVOutputContextManager",
	"AVOutputDevice",
	"AVOutputDeviceAuthorizationRequest",
	"AVOutputDeviceAuthorizationSession",
	"AVOutputDeviceAuthorizedPeer",
	"AVOutputDeviceDiscoverySession",
	"AVOutputDeviceDiscoverySessionAvailableOutputDevices",
	"AVPairedDevice",
};

int main(void)
{
	int failures = 0;
	// linked through AVFoundation only
	Class linked = [AVOutputDevice class];

	void *routing = dlopen("/System/Library/Frameworks/AVRouting.framework/AVRouting", RTLD_NOW);
	void *foundation = dlopen("/System/Library/Frameworks/AVFoundation.framework/AVFoundation", RTLD_NOW);
	if (!routing || !foundation) {
		printf("FAIL dlopen: %s\n", dlerror());
		return 1;
	}
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		void *a = objc_getClass(names[i]), *b = a;
#ifdef __LP64__ // class symbols have another form in the i386 ABI
		char symbol[128];
		snprintf(symbol, sizeof(symbol), "OBJC_CLASS_$_%s", names[i]);
		a = dlsym(routing, symbol);
		b = dlsym(foundation, symbol);
#endif
		const char *image = a ? class_getImageName((Class)a) : NULL;
		const char *base = image ? strrchr(image, '/') : NULL;
		if (!a || a != b || (Class)a != objc_getClass(names[i]) || !base || strcmp(base, "/AVRouting") != 0) {
			printf("FAIL %s: AVRouting %p, AVFoundation %p, image %s\n", names[i], a, b, image ? image : "none");
			failures++;
		}
	}
	if (linked != objc_getClass("AVOutputDevice")) {
		printf("FAIL the linked AVOutputDevice is another class\n");
		failures++;
	}
	printf("%s: %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures != 0;
}
