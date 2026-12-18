/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <DiskManagement/DiskManagement.h>
#import <darling-stub-forwarding.h>

#include <errno.h>

typedef struct {
    DAReturn status;
    BOOL completed;
} DMDiskOperationResult;

static void DMDiskOperationFinished(DADiskRef disk, DADissenterRef dissenter, void *context)
{
    DMDiskOperationResult *result = context;
    result->status = dissenter ? DADissenterGetStatus(dissenter) : kDAReturnSuccess;
    result->completed = YES;
    CFRunLoopStop(CFRunLoopGetCurrent());
}

static DMDiskOperationResult DMRunDiskOperation(DADiskRef disk, DADiskUnmountOptions options, BOOL eject, double timeout)
{
    DMDiskOperationResult result = { kDAReturnBadArgument, YES };
    const char *name = disk ? DADiskGetBSDName(disk) : NULL;
    if (!name)
        return result;

    DASessionRef session = DASessionCreate(NULL);
    if (!session)
        return (DMDiskOperationResult){ kDAReturnNoResources, YES };

    DADiskRef operationDisk = DADiskCreateFromBSDName(NULL, session, name);
    if (operationDisk)
    {
        // Use an operation-local run loop so this synchronous call leaves
        // the client's Disk Arbitration scheduling and callbacks intact.
        CFRunLoopRef runLoop = CFRunLoopGetCurrent();
        CFStringRef mode = CFSTR("org.darling.diskmanagement.operation");
        DASessionScheduleWithRunLoop(session, runLoop, mode);
        result = (DMDiskOperationResult){ kDAReturnNotReady, NO };
        if (eject)
            DADiskEject(operationDisk, kDADiskEjectOptionDefault, DMDiskOperationFinished, &result);
        else
            DADiskUnmount(operationDisk, options, DMDiskOperationFinished, &result);

        if (!result.completed)
            CFRunLoopRunInMode(mode, timeout, false);
        DASessionUnscheduleFromRunLoop(session, runLoop, mode);
        CFRelease(operationDisk);
    }
    CFRelease(session);
    return result;
}

static NSDictionary *DMOperationDetails(NSString *action, DADiskRef disk, DMDiskOperationResult result, BOOL eject)
{
    const char *name = disk ? DADiskGetBSDName(disk) : NULL;
    NSMutableDictionary *details = [NSMutableDictionary dictionaryWithObject:action forKey:@"Action"];
    NSString *target = name ? [NSString stringWithUTF8String:name] : nil;
    if (target)
        details[@"Target"] = target;

    if (!result.completed)
    {
        details[@"TimedOut"] = @YES;
        return details;
    }

    BOOL dissented = result.status != kDAReturnSuccess;
    details[@"Dissenter"] = @(dissented);
    if (dissented)
    {
        details[@"DissenterStatus"] = @((int32_t)result.status);
        details[@"DissenterPID"] = @0;
    }
    if (eject)
        details[@"Error"] = @((int32_t)result.status);
    return details;
}

NSError *DMNSError(int status)
{
    // QUIRK: the native conversion produces no NSError for the observed status
    // ranges, including Disk Arbitration returns. Black-box macOS 26.7.3.
    // Test: tests/diskmanagement-error-conversion.m.
    (void)status;
    return nil;
}

@implementation DMManager

- (void)dealloc
{
    DASessionRef session = _defaultSession;
    _defaultSession = NULL;
    if (session)
        CFRelease(session);
    [super dealloc];
}

- (void)setDefaultDASession:(DASessionRef)session
{
    if (session)
        CFRetain(session);
    DASessionRef previous = _defaultSession;
    _defaultSession = session;
    if (previous)
        CFRelease(previous);
}

- (DASessionRef)defaultDASession
{
    return _defaultSession;
}

- (DADiskRef)copyRootDisk:(int *)error
{
    if (!_defaultSession)
    {
        // QUIRK: returns NULL with *error = -69807 when no default DA session is set.
        // Evidence: black-box observation on macOS 26.1 (tier 2, X55).
        // Test: tests/src/diskmanagement_root_disk_done.m.
        if (error)
            *error = -69807;
        return NULL;
    }

    CFURLRef rootURL = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, CFSTR("/"), kCFURLPOSIXPathStyle, true);
    DADiskRef disk = rootURL ? DADiskCreateFromVolumePath(kCFAllocatorDefault, _defaultSession, rootURL) : NULL;
    if (rootURL)
        CFRelease(rootURL);

    // Fallback negative DiskManagement error when DiskArbitration finds no root disk.
    if (error)
        *error = disk ? 0 : -69808;
    return disk;
}

- (void)done
{
    DASessionRef session = _defaultSession;
    _defaultSession = NULL;
    if (session)
        CFRelease(session);
}

- (DADiskRef)copyWholeDiskForDisk:(DADiskRef)disk error:(int *)error
{
    DADiskRef whole = disk ? DADiskCopyWholeDisk(disk) : NULL;
    if (error)
        *error = whole ? 0 : (disk ? ENODEV : EINVAL);
    return whole;
}

- (BOOL)unmountDisk:(DADiskRef)disk entireDisk:(BOOL)entireDisk force:(BOOL)force
{
    return [self unmountDisk:disk entireDisk:entireDisk force:force errorDict:NULL];
}

- (BOOL)unmountDisk:(DADiskRef)disk entireDisk:(BOOL)entireDisk force:(BOOL)force errorDict:(NSDictionary **)error
{
    return [self unmountDisk:disk entireDisk:entireDisk force:force timeout:60.0 errorDict:error];
}

- (BOOL)unmountDisk:(DADiskRef)disk entireDisk:(BOOL)entireDisk force:(BOOL)force timeout:(double)timeout errorDict:(NSDictionary **)error
{
    DADiskUnmountOptions options = kDADiskUnmountOptionDefault;
    if (entireDisk)
        options |= kDADiskUnmountOptionWhole;
    if (force)
        options |= kDADiskUnmountOptionForce;
    DMDiskOperationResult result = DMRunDiskOperation(disk, options, NO, timeout > 0.0 ? timeout : 60.0);
    if (error)
        *error = DMOperationDetails(@"Unmount", disk, result, NO);
    return result.completed && result.status == kDAReturnSuccess;
}

- (BOOL)ejectDisk:(DADiskRef)disk
{
    return [self ejectDisk:disk errorDict:NULL];
}

- (BOOL)ejectDisk:(DADiskRef)disk errorDict:(NSDictionary **)error
{
    DADiskRef whole = [self copyWholeDiskForDisk:disk error:NULL];
    DMDiskOperationResult result = DMRunDiskOperation(whole, kDADiskUnmountOptionWhole, NO, 60.0);
    if (result.completed && (result.status == kDAReturnSuccess || result.status == kDAReturnNotMounted))
        result = DMRunDiskOperation(whole, kDADiskUnmountOptionDefault, YES, 60.0);
    if (error)
        *error = DMOperationDetails(@"Eject", whole ? whole : disk, result, YES);
    if (whole)
        CFRelease(whole);
    return result.completed && result.status == kDAReturnSuccess;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
