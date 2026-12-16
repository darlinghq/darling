/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <CoreFoundation/CFXPCBridge.h>
#import <Foundation/Foundation.h>
#import <ServiceManagement/ServiceManagement.h>
#include <errno.h>
#include <xpc/xpc.h>

@interface OSLaunchdDomain : NSObject {
    CFStringRef _name;
}
+ (instancetype)systemDomain;
+ (instancetype)currentDomain;
- (instancetype)initWithName:(CFStringRef)name;
- (CFStringRef)name;
@end

@implementation OSLaunchdDomain

+ (instancetype)systemDomain
{
    return [[[self alloc] initWithName:kSMDomainSystemLaunchd] autorelease];
}

+ (instancetype)currentDomain
{
    return [[[self alloc] initWithName:kSMDomainUserLaunchd] autorelease];
}

- (instancetype)initWithName:(CFStringRef)name
{
    if ((self = [super init]))
        _name = name ? CFStringCreateCopy(NULL, name) : NULL;
    return self;
}

- (void)dealloc
{
    if (_name)
        CFRelease(_name);
    [super dealloc];
}

- (CFStringRef)name
{
    return _name;
}

- (BOOL)isEqual:(id)other
{
    if (self == other)
        return YES;
    if (!_name || ![other isKindOfClass:[OSLaunchdDomain class]])
        return NO;
    CFStringRef name = [(OSLaunchdDomain *)other name];
    return name && CFEqual(_name, name);
}

- (NSUInteger)hash
{
    return _name ? CFHash(_name) : 0;
}

@end

@interface OSLaunchdJob : NSObject {
    OSLaunchdDomain *_domain;
    NSString *_label;
    NSDictionary *_plist;
}
+ (instancetype)copyJobWithLabel:(NSString *)label domain:(OSLaunchdDomain *)domain;
- (instancetype)initWithPlist:(xpc_object_t)plist domain:(OSLaunchdDomain *)domain;
- (BOOL)submit:(NSError **)error;
- (BOOL)remove:(NSError **)error;
@end

/* The CF bridge accepts the property-list scalar types used by launchd.
 * Reject unsupported XPC values before passing collections to the bridge. */
static bool canConvertJobValue(xpc_object_t value)
{
    xpc_type_t type = xpc_get_type(value);
    if (type == XPC_TYPE_DICTIONARY) {
        return xpc_dictionary_apply(value, ^bool(const char *key, xpc_object_t child) {
            (void)key;
            return canConvertJobValue(child);
        });
    }
    if (type == XPC_TYPE_ARRAY) {
        return xpc_array_apply(value, ^bool(size_t index, xpc_object_t child) {
            (void)index;
            return canConvertJobValue(child);
        });
    }
    return type == XPC_TYPE_STRING || type == XPC_TYPE_BOOL || type == XPC_TYPE_DATA ||
           type == XPC_TYPE_INT64 || type == XPC_TYPE_UINT64;
}

@implementation OSLaunchdJob

+ (instancetype)copyJobWithLabel:(NSString *)label domain:(OSLaunchdDomain *)domain
{
    if (![label isKindOfClass:[NSString class]] || !label.length ||
        ![domain isKindOfClass:[OSLaunchdDomain class]])
        return nil;

    CFDictionaryRef snapshot = SMJobCopyDictionary([domain name], (CFStringRef)label);
    if (!snapshot)
        return nil;

    OSLaunchdJob *job = [[self alloc] init];
    if (job) {
        job->_label = [label copy];
        job->_domain = [domain retain];
    }
    CFRelease(snapshot);
    return job;
}

- (instancetype)initWithPlist:(xpc_object_t)plist domain:(OSLaunchdDomain *)domain
{
    if (!(self = [super init]))
        return nil;

    if (!plist || xpc_get_type(plist) != XPC_TYPE_DICTIONARY ||
        ![domain isKindOfClass:[OSLaunchdDomain class]] || !canConvertJobValue(plist)) {
        [self release];
        return nil;
    }
    _plist = (NSDictionary *)_CFXPCCreateCFObjectFromXPCObject(plist);
    NSString *label = [_plist objectForKey:@"Label"];
    if (![label isKindOfClass:[NSString class]] || ![label length]) {
        [self release];
        return nil;
    }
    _label = [label copy];
    _domain = [domain retain];
    return self;
}

- (void)dealloc
{
    [_domain release];
    [_label release];
    [_plist release];
    [super dealloc];
}

- (BOOL)submit:(NSError **)error
{
    if (!_plist) {
        if (error)
            *error = [NSError errorWithDomain:NSPOSIXErrorDomain code:EINVAL userInfo:nil];
        return NO;
    }

    CFErrorRef failure = NULL;
    BOOL ok = SMJobSubmit([_domain name], (CFDictionaryRef)_plist, NULL, error ? &failure : NULL);
    if (error)
        *error = [(NSError *)failure autorelease];
    return ok;
}

- (BOOL)remove:(NSError **)error
{
    CFErrorRef failure = NULL;
    BOOL ok = SMJobRemove([_domain name], (CFStringRef)_label, NULL, false, error ? &failure : NULL);
    if (error)
        *error = [(NSError *)failure autorelease];
    return ok;
}

@end
