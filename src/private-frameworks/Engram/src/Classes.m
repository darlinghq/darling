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

@interface ENAccountIdentity : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENAccountIdentity)
@interface ENAsyncReducer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENAsyncReducer)
@interface ENAsyncReducerState : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENAsyncReducerState)
@interface ENCypher : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENCypher)
@interface ENCypher_AES128 : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENCypher_AES128)
@interface ENGroup : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENGroup)
@interface ENGroupContext : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENGroupContext)
@interface ENGroupContextCoreDataCache : NSObject {
	id _container;
	id _queue;
}
@end
STUBGEN_CLASS_IMPL(ENGroupContextCoreDataCache)
@interface ENGroupContextInMemoryCache : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENGroupContextInMemoryCache)
@interface ENGroupContextNotifyingObserver : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENGroupContextNotifyingObserver)
@interface ENGroupID : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENGroupID)
@interface ENKeyClassRegister : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENKeyClassRegister)
@interface ENLog : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENLog)
@interface ENPair : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENPair)
@interface ENParticipant : NSObject {
	id _accountPublicKey;
	id _aliases;
	id _devices;
}
@end
STUBGEN_CLASS_IMPL(ENParticipant)
@interface ENParticipantDevice : NSObject {
	id _cypher;
	id _devicePublicKey;
	id _identifier;
}
@end
STUBGEN_CLASS_IMPL(ENParticipantDevice)
@interface ENStableGroupID : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ENStableGroupID)
@interface _ENGroupInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(_ENGroupInfo)
