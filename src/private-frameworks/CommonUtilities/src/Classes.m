// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Answers every message it does not implement with a zero result and reports it to libdarlingstubs.
#define STUBGEN_CLASS_IMPL(name) \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	@end

@interface CUTAsyncReducer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTAsyncReducer)
@interface CUTAsyncReducerState : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTAsyncReducerState)
@interface CUTDeferredTaskQueue : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTDeferredTaskQueue)
@interface CUTFileCopier : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTFileCopier)
@interface CUTNetworkInterfaceListener : NSObject {
	id _IPv4Addresses;
	id _IPv6Addresses;
	id _cellState;
	id _delegateMap;
	id _delegateQueue;
	id _dynamicStore;
	id _wifiState;
}
@end
STUBGEN_CLASS_IMPL(CUTNetworkInterfaceListener)
@interface CUTPowerAssertion : NSObject {
	id _internal;
}
@end
STUBGEN_CLASS_IMPL(CUTPowerAssertion)
@interface CUTPowerMonitor : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTPowerMonitor)
@interface CUTPromise : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTPromise)
@interface CUTPromiseSeal : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTPromiseSeal)
@interface CUTReachability : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTReachability)
@interface CUTReporting : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTReporting)
@interface CUTResult : NSObject {
	id _inError;
	id _inValue;
	id _state;
}
@end
STUBGEN_CLASS_IMPL(CUTResult)
@interface CUTTelephonyManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTTelephonyManager)
@interface CUTUnsafePromise : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTUnsafePromise)
@interface CUTUnsafePromiseSeal : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTUnsafePromiseSeal)
@interface CUTWeakReference : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTWeakReference)
@interface CUTWiFiManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(CUTWiFiManager)
