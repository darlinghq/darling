// Copyright (C) 2026 Lubos Dolezel

#import <Foundation/Foundation.h>

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <sys/mount.h>

@interface SKDisk : NSObject
@property(nonatomic, readonly) NSString *BSDName;
@property(nonatomic, readonly) NSString *mountPoint;
@property(nonatomic, readonly) NSString *volumeName;
@end

@interface SKManager : NSObject
+ (instancetype)sharedManager;
- (SKDisk *)diskForPath:(NSString *)path;
@end

@interface SKDiskImageAttachParams : NSObject
@property(nonatomic) _Bool readOnly;
@property(nonatomic) long long policy;
@end

@interface SKDiskImage : NSObject
@property(nonatomic, readonly) NSURL *imageURL;
@property(nonatomic, readonly) signed char isAttached;
- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error;
- (SKDisk *)attachWithParams:(SKDiskImageAttachParams *)params error:(NSError **)error;
- (signed char)ejectWithError:(NSError **)error;
@end

int main(int argc, char **argv)
{
    assert(argc == 2);
    @autoreleasepool {
        NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
        NSError *error = nil;
        SKDiskImage *image = [[SKDiskImage alloc] initWithURL:url error:&error];
        assert(image && [image.imageURL isEqual:url] && !image.isAttached);

        SKDiskImageAttachParams *params = [[SKDiskImageAttachParams alloc] init];
        assert(!params.readOnly && params.policy == 2);
        assert(![image attachWithParams:params error:&error]);
        assert([[error domain] isEqualToString:NSPOSIXErrorDomain] && [error code] == ENOTSUP);
        params.readOnly = 1;

        error = nil;
        SKDisk *disk = [image attachWithParams:params error:&error];
        if (!disk) {
            NSLog(@"attach failed: %@", error);
            return 1;
        }
        BOOL passed = image.isAttached && [disk.volumeName isEqualToString:@"DarlingStorageKitFixture"];
        SKDisk *lookup = [[SKManager sharedManager] diskForPath:disk.mountPoint];
        passed = passed && [lookup.BSDName isEqualToString:disk.BSDName];
        struct statfs info;
        passed = passed && statfs(disk.mountPoint.fileSystemRepresentation, &info) == 0 &&
            (info.f_flags & MNT_RDONLY) != 0;
        BOOL ejected = [image ejectWithError:&error];
        if (!ejected)
            NSLog(@"eject failed: %@", error);
        assert(passed && ejected && !image.isAttached);
        puts("PASS: StorageKit attached, found and ejected a read-only APFS image");
    }
}
