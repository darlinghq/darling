// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import <DiskArbitration/DiskArbitration.h>
#import <Foundation/Foundation.h>

#include <darling-dmg/darling_dmg.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <sys/mount.h>

static void reportError(NSError **error, int code)
{
    if (error)
        *error = [NSError errorWithDomain:NSPOSIXErrorDomain code:code userInfo:nil];
}

@interface SKDisk : NSObject {
    NSString *_BSDName;
    NSString *_mountPoint;
    NSString *_volumeName;
}
@property(nonatomic, readonly, copy) NSString *BSDName;
@property(nonatomic, readonly, copy) NSString *mountPoint;
@property(nonatomic, readonly, copy) NSString *volumeName;
- (instancetype)initWithDisk:(DADiskRef)disk;
@end

@implementation SKDisk
@synthesize BSDName = _BSDName, mountPoint = _mountPoint, volumeName = _volumeName;

- (instancetype)initWithDisk:(DADiskRef)disk
{
    self = [super init];
    if (!self)
        return nil;

    NSDictionary *description = CFBridgingRelease(DADiskCopyDescription(disk));
    NSURL *volumeURL = description[(__bridge NSString *)kDADiskDescriptionVolumePathKey];
    const char *name = DADiskGetBSDName(disk);
    if (!volumeURL || !name)
        return nil;
    _BSDName = [[NSString alloc] initWithUTF8String:name];
    _mountPoint = [volumeURL.path copy];
    _volumeName = [description[(__bridge NSString *)kDADiskDescriptionVolumeNameKey] copy];
    return self;
}

@end

// Minimal stub superclass and unpopulated disk set; SKManager does not track a live disk set.
@interface SKBaseManager : NSObject
@end

@implementation SKBaseManager
@end

@interface SKManager : SKBaseManager {
@public
    NSMutableSet *allDisks;
}
+ (instancetype)sharedManager;
- (SKDisk *)diskForPath:(NSString *)path;
@end

@implementation SKManager

- (instancetype)init
{
    self = [super init];
    if (self)
        allDisks = [[NSMutableSet alloc] init];
    return self;
}

+ (instancetype)sharedManager
{
    static SKManager *manager;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        manager = [[SKManager alloc] init];
    });
    return manager;
}

- (SKDisk *)diskForPath:(NSString *)path
{
    const char *filePath = path.fileSystemRepresentation;
    struct statfs info;
    if (!filePath || statfs(filePath, &info) != 0)
        return nil;

    NSURL *mount = [NSURL fileURLWithFileSystemRepresentation:info.f_mntonname
                                                 isDirectory:YES
                                               relativeToURL:nil];
    DASessionRef session = DASessionCreate(kCFAllocatorDefault);
    if (!session)
        return nil;
    DADiskRef disk = DADiskCreateFromVolumePath(kCFAllocatorDefault, session, (__bridge CFURLRef)mount);
    CFRelease(session);
    if (!disk)
        return nil;
    SKDisk *result = [[SKDisk alloc] initWithDisk:disk];
    CFRelease(disk);
    return result;
}

@end

@interface SKDiskImageAttachParams : NSObject {
    _Bool _readOnly;
    long long _policy;
}
@property(nonatomic) _Bool readOnly;
@property(nonatomic) long long policy;
@end

@implementation SKDiskImageAttachParams
@synthesize readOnly = _readOnly, policy = _policy;

- (instancetype)init
{
    self = [super init];
    if (self)
        _policy = 2;
    return self;
}

@end

@interface SKDiskImage : NSObject {
    NSURL *_imageURL;
}
@property(nonatomic, readonly, copy) NSURL *imageURL;
@property(nonatomic, readonly) signed char isAttached;
- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error;
- (SKDisk *)attachWithParams:(SKDiskImageAttachParams *)params error:(NSError **)error;
- (signed char)ejectWithError:(NSError **)error;
@end

@implementation SKDiskImage
@synthesize imageURL = _imageURL;

- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error
{
    self = [super init];
    if (!self)
        return nil;
    if (!url.isFileURL) {
        reportError(error, url ? ENOTSUP : EINVAL);
        return nil;
    }
    _imageURL = [url copy];
    return self;
}

- (signed char)isAttached
{
    darling_dmg_image *image = NULL;
    if (darling_dmg_open(self.imageURL.fileSystemRepresentation, &image) != 0)
        return 0;
    char mountPoint[PATH_MAX];
    int status = darling_dmg_attached_mount_point(image, mountPoint, sizeof(mountPoint));
    darling_dmg_close(image);
    return status == 0;
}

- (SKDisk *)attachWithParams:(SKDiskImageAttachParams *)params error:(NSError **)error
{
    if (!params.readOnly || params.policy != 2) {
        reportError(error, params ? ENOTSUP : EINVAL);
        return nil;
    }

    @synchronized (self) {
        darling_dmg_image *image = NULL;
        int status = darling_dmg_open(self.imageURL.fileSystemRepresentation, &image);
        if (status != 0) {
            reportError(error, status);
            return nil;
        }

        char mountPoint[PATH_MAX];
        status = darling_dmg_attached_mount_point(image, mountPoint, sizeof(mountPoint));
        BOOL alreadyAttached = status == 0;
        if (status == ENOENT) {
            if (darling_dmg_license_count(image) != 0)
                status = EACCES;
            else
                status = darling_dmg_attach(image, NULL, mountPoint, sizeof(mountPoint));
        }
        darling_dmg_close(image);
        if (status != 0) {
            reportError(error, status);
            return nil;
        }

        NSString *path = [[NSFileManager defaultManager] stringWithFileSystemRepresentation:mountPoint
                                                                                    length:strlen(mountPoint)];
        SKDisk *disk = [[SKManager sharedManager] diskForPath:path];
        if (!disk) {
            if (!alreadyAttached)
                darling_dmg_detach(mountPoint, 0);
            reportError(error, ENODEV);
        }
        return disk;
    }
}

- (signed char)ejectWithError:(NSError **)error
{
    @synchronized (self) {
        darling_dmg_image *image = NULL;
        int status = darling_dmg_open(self.imageURL.fileSystemRepresentation, &image);
        if (status == 0) {
            char mountPoint[PATH_MAX];
            status = darling_dmg_attached_mount_point(image, mountPoint, sizeof(mountPoint));
            darling_dmg_close(image);
            if (status == 0)
                status = darling_dmg_detach(mountPoint, 0);
        }
        if (status != 0)
            reportError(error, status);
        return status == 0;
    }
}

@end

// Minimal stub classes matching the runtime class hierarchy; methods and properties are not implemented.
@interface SKAPFSContainerDisk : SKDisk
@end

@implementation SKAPFSContainerDisk
@end

@interface SKAPFSDisk : SKDisk
@end

@implementation SKAPFSDisk
@end

@interface SKAPFSStoreDisk : SKDisk
@end

@implementation SKAPFSStoreDisk
@end

@interface SKBindableDisk : NSObject
@end

@implementation SKBindableDisk
@end

@interface SKCSDisk : SKDisk
@end

@implementation SKCSDisk
@end

@interface SKCSLVGDisk : SKDisk
@end

@implementation SKCSLVGDisk
@end

@interface SKDiskImageCreateParams : NSObject
@end

@implementation SKDiskImageCreateParams
@end

@interface SKDiskImageResizeLimitsParams : NSObject
@end

@implementation SKDiskImageResizeLimitsParams
@end

@interface SKDiskImageResizeParams : NSObject
@end

@implementation SKDiskImageResizeParams
@end

@interface SKMountParams : NSObject <NSCopying>
@end

@implementation SKMountParams

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] init];
}

@end

@interface SKRAIDDisk : SKDisk
@end

@implementation SKRAIDDisk
@end
