// CFLAGS: -framework Foundation -framework AuthenticationServices
// +[ASAuthorizationWebBrowserPublicKeyCredentialManager isDeviceConfiguredForPasskeys], a class property since macOS 26.2.
// Its value depends on the settings of the device, so only the declaration and the call are checked here.
// https://developer.apple.com/documentation/authenticationservices/asauthorizationwebbrowserpublickeycredentialmanager/isdeviceconfiguredforpasskeys
#import <Foundation/Foundation.h>
#import <AuthenticationServices/AuthenticationServices.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wunguarded-availability-new"

#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		Class cls = [ASAuthorizationWebBrowserPublicKeyCredentialManager class];
		CHECK([cls respondsToSelector:@selector(isDeviceConfiguredForPasskeys)]);

		objc_property_t property = class_getProperty(object_getClass(cls), "isDeviceConfiguredForPasskeys");
		CHECK(property != NULL);
		CHECK(strcmp(property_getAttributes(property), [[NSString stringWithFormat:@"T%s,R,N", @encode(BOOL)] UTF8String]) == 0);

		(void)ASAuthorizationWebBrowserPublicKeyCredentialManager.isDeviceConfiguredForPasskeys;
	}
	puts("PASS");
	return 0;
}
