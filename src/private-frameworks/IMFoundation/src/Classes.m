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

@interface IMAllocTracking : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMAllocTracking)
@interface IMCallMonitor : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMCallMonitor)
@interface IMConnectionMonitor : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMConnectionMonitor)
@interface IMDeviceSupport : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMDeviceSupport)
@interface IMDispatchTimer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMDispatchTimer)
@interface IMDoubleLinkedList : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMDoubleLinkedList)
@interface IMDoubleLinkedListNode : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMDoubleLinkedListNode)
@interface IMFileCopier : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMFileCopier)
@interface IMFileManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMFileManager)
@interface IMIDSLog : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMIDSLog)
@interface IMInvocationQueue : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMInvocationQueue)
@interface IMLocalObject : NSObject {
	id _internal;
}
@end
STUBGEN_CLASS_IMPL(IMLocalObject)
@interface IMLockdownManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMLockdownManager)
@interface IMLogging : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMLogging)
@interface IMMacNotificationCenterManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMMacNotificationCenterManager)
@interface IMManualUpdater : NSObject {
	id _action;
	id _needsUpdate;
	id _target;
}
@end
STUBGEN_CLASS_IMPL(IMManualUpdater)
@interface IMMessageContext : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMMessageContext)
@interface IMMobileNetworkManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMMobileNetworkManager)
@interface IMMockURLResponse : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMMockURLResponse)
@interface IMMultiDict : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMMultiDict)
@interface IMMultiQueue : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMMultiQueue)
@interface IMNetworkAvailability : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMNetworkAvailability)
@interface IMNetworkConnectionMonitor : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMNetworkConnectionMonitor)
@interface IMOrderedMutableDictionary : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMOrderedMutableDictionary)
@interface IMPair : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMPair)
@interface IMPingStatistics : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMPingStatistics)
@interface IMPingTest : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMPingTest)
@interface IMPowerAssertion : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMPowerAssertion)
@interface IMRGLog : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMRGLog)
@interface IMRKMessageResponseManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMRKMessageResponseManager)
@interface IMRKResponse : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMRKResponse)
@interface IMReachability : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMReachability)
@interface IMRemoteObject : NSObject {
	id _internal;
}
@end
STUBGEN_CLASS_IMPL(IMRemoteObject)
@interface IMRemoteObjectBroadcaster : NSObject {
	id _queue;
}
@end
STUBGEN_CLASS_IMPL(IMRemoteObjectBroadcaster)
@interface IMRemoteURLConnection : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMRemoteURLConnection)
@interface IMRemoteURLConnectionMockScheduler : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMRemoteURLConnectionMockScheduler)
@interface IMScheduledUpdater : NSObject {
	id _holdingUpdatesKeys;
}
@end
STUBGEN_CLASS_IMPL(IMScheduledUpdater)
@interface IMSystemMonitor : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMSystemMonitor)
@interface IMSystemProxySettingsFetcher : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMSystemProxySettingsFetcher)
@interface IMTimer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMTimer)
@interface IMTimingCollection : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMTimingCollection)
@interface IMURLRequestSession : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMURLRequestSession)
@interface IMURLResponseToPlist : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMURLResponseToPlist)
@interface IMUserDefaults : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMUserDefaults)
@interface IMUserNotification : NSObject {
	id _reserved;
}
@end
STUBGEN_CLASS_IMPL(IMUserNotification)
@interface IMUserNotificationCenter : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMUserNotificationCenter)
@interface IMWeakObjectCache : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMWeakObjectCache)
@interface IMWeakReference : NSObject {
}
@end
STUBGEN_CLASS_IMPL(IMWeakReference)
@interface NetworkChangeNotifier : NSObject {
}
@end
STUBGEN_CLASS_IMPL(NetworkChangeNotifier)
@interface OSLogHandleManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(OSLogHandleManager)
