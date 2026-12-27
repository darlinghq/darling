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

@interface BSMutableServiceInterface : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSMutableServiceInterface)
@interface BSNSXPCTransport : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSNSXPCTransport)
@interface BSRBSService : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSRBSService)
@interface BSService : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSService)
@interface BSServiceCompoundQueue : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceCompoundQueue)
@interface BSServiceConnection : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceConnection)
@interface BSServiceConnectionEndpoint : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceConnectionEndpoint)
@interface BSServiceConnectionEndpointInjector : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceConnectionEndpointInjector)
@interface BSServiceConnectionEndpointInjectorConfiguration : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceConnectionEndpointInjectorConfiguration)
@interface BSServiceConnectionEndpointMonitor : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceConnectionEndpointMonitor)
@interface BSServiceConnectionListener : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceConnectionListener)
@interface BSServiceConnectionListenerConfiguration : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceConnectionListenerConfiguration)
@interface BSServiceDispatchQueue : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceDispatchQueue)
@interface BSServiceDomain : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceDomain)
@interface BSServiceDomainSpecification : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceDomainSpecification)
@interface BSServiceFeatureFlag : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceFeatureFlag)
@interface BSServiceInitiatingConnection : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceInitiatingConnection)
@interface BSServiceInitiatingConnectionMultiplexer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceInitiatingConnectionMultiplexer)
@interface BSServiceInterface : NSObject {
	id _client;
	id _clientWaitsForActivation;
	id _identifier;
	id _server;
}
@end
STUBGEN_CLASS_IMPL(BSServiceInterface)
@interface BSServiceListenerConnection : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceListenerConnection)
@interface BSServiceListenerConnectionRevocationEvent : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceListenerConnectionRevocationEvent)
@interface BSServiceMainRunLoopQueue : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceMainRunLoopQueue)
@interface BSServiceManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceManager)
@interface BSServiceQuality : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceQuality)
@interface BSServiceQueue : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceQueue)
@interface BSServiceReplyFallbackQueue : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceReplyFallbackQueue)
@interface BSServiceSpecification : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServiceSpecification)
@interface BSServicesConfiguration : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServicesConfiguration)
@interface BSServicesConfigurationRegistration : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSServicesConfigurationRegistration)
@interface BSXPCServiceConnection : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnection)
@interface BSXPCServiceConnectionActivationMessage : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionActivationMessage)
@interface BSXPCServiceConnectionChildContext : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionChildContext)
@interface BSXPCServiceConnectionContext : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionContext)
@interface BSXPCServiceConnectionEndpoint : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionEndpoint)
@interface BSXPCServiceConnectionEventHandler : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionEventHandler)
@interface BSXPCServiceConnectionEventObservers : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionEventObservers)
@interface BSXPCServiceConnectionListener : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionListener)
@interface BSXPCServiceConnectionMessage : NSObject {
	id _delegate;
	id _handshake;
	id _sendFlag;
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionMessage)
@interface BSXPCServiceConnectionMessageBatch : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionMessageBatch)
@interface BSXPCServiceConnectionMessageReply : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionMessageReply)
@interface BSXPCServiceConnectionPeer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionPeer)
@interface BSXPCServiceConnectionProxy : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionProxy)
@interface BSXPCServiceConnectionRootClientContext : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionRootClientContext)
@interface BSXPCServiceConnectionRootContext : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionRootContext)
@interface BSXPCServiceConnectionRootServerContext : NSObject {
}
@end
STUBGEN_CLASS_IMPL(BSXPCServiceConnectionRootServerContext)
@interface _BSNSXPCCallbackTracking : NSObject {
}
@end
STUBGEN_CLASS_IMPL(_BSNSXPCCallbackTracking)
@interface _BSNSXPCConnectionEvent : NSObject {
}
@end
STUBGEN_CLASS_IMPL(_BSNSXPCConnectionEvent)
@interface _BSServiceConnectionConfiguration : NSObject {
}
@end
STUBGEN_CLASS_IMPL(_BSServiceConnectionConfiguration)
