/* Copyright (C) 2026 Lubos Dolezel */

#import "selection.h"
#import <Foundation/NSArray.h>
#import <Foundation/NSData.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSPropertyList.h>
#import <Foundation/NSString.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

@implementation CryptexImage
@synthesize imageDescriptor = _imageDescriptor;
@synthesize personalizedManifest = _personalizedManifest;

- (instancetype)initWithImageDescriptor:(int *)descriptor
{
    self = [super init];
    if (self) {
        _imageDescriptor = *descriptor;
        *descriptor = -1;
    }
    return self;
}

- (void)dealloc
{
    if (_imageDescriptor >= 0)
        close(_imageDescriptor);
}
@end

static NSDictionary *dictionary(id object)
{
    return [object isKindOfClass:[NSDictionary class]] ? object : nil;
}

static BOOL matchesHexField(id field, uint32_t expected)
{
    if (![field isKindOfClass:[NSString class]])
        return NO;
    const char *value = [field UTF8String];
    if (!value || strncmp(value, "0x", 2) != 0 || !value[2])
        return NO;
    char *end;
    unsigned long long parsed = strtoull(value + 2, &end, 16);
    return !*end && parsed == expected;
}

static NSDictionary *readManifest(int restoreDirectory)
{
    int descriptor = openat(restoreDirectory, "BuildManifest.plist", O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (descriptor < 0)
        return nil;

    struct stat status;
    const off_t maximumManifestSize = 16 * 1024 * 1024;
    NSData *data = nil;
    if (fstat(descriptor, &status) == 0 && S_ISREG(status.st_mode) &&
            status.st_size > 0 && status.st_size <= maximumManifestSize) {
        NSUInteger length = (NSUInteger)status.st_size;
        NSMutableData *buffer = [NSMutableData dataWithLength:length];
        char *bytes = buffer.mutableBytes;
        NSUInteger received = 0;
        while (received < length) {
            ssize_t count = read(descriptor, bytes + received, length - received);
            if (count < 0 && errno == EINTR)
                continue;
            if (count <= 0)
                break;
            received += (NSUInteger)count;
        }
        if (received == length)
            data = buffer;
    }
    close(descriptor);

    if (!data)
        return nil;
    return dictionary([NSPropertyListSerialization propertyListWithData:data
        options:NSPropertyListImmutable format:NULL error:NULL]);
}

static int openImage(int restoreDirectory, NSString *relativePath)
{
    if (![relativePath isKindOfClass:[NSString class]]) {
        errno = ENOENT;
        return -1;
    }

    int directory = fcntl(restoreDirectory, F_DUPFD_CLOEXEC, 0);
    if (directory < 0)
        return -1;
    NSArray<NSString *> *parts = [relativePath componentsSeparatedByString:@"/"];
    NSUInteger remaining = parts.count;
    for (NSString *part in parts) {
        const char *component = part.UTF8String;
        if (!component || !*component || !strcmp(component, ".") || !strcmp(component, "..") ||
                strlen(component) != [part lengthOfBytesUsingEncoding:NSUTF8StringEncoding]) {
            close(directory);
            errno = EINVAL;
            return -1;
        }
        --remaining;
        int flags = O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK;
        int next = openat(directory, component, remaining ? flags | O_DIRECTORY : flags);
        int error = errno;
        close(directory);
        if (next < 0) {
            errno = error;
            return -1;
        }
        directory = next;
    }

    struct stat status;
    if (fstat(directory, &status) < 0) {
        int error = errno;
        close(directory);
        errno = error;
        return -1;
    }
    if (!S_ISREG(status.st_mode)) {
        close(directory);
        errno = ENOENT;
        return -1;
    }
    return directory;
}

int cryptex_bundle_copy_cryptex_for_chip(CryptexBundle *bundle,
    const struct img4_chip_instance *chip, const char *variant, CryptexImage *__strong *result)
{
    if (!result || !chip || chip->version < 6)
        return EINVAL;
    *result = nil;
    if (!bundle || bundle.directoryDescriptor < 0)
        return ESRCH;

    int restoreDirectory = openat(bundle.directoryDescriptor, "Restore", O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_DIRECTORY);
    if (restoreDirectory < 0)
        return errno;

    NSDictionary *manifest = readManifest(restoreDirectory);
    NSArray *identities = manifest[@"BuildIdentities"];
    if (![identities isKindOfClass:[NSArray class]]) {
        close(restoreDirectory);
        return ENOENT;
    }

    NSString *name = variant ? [NSString stringWithUTF8String:variant] : nil;
    NSDictionary *selected = nil;
    for (id entry in identities) {
        NSDictionary *identity = dictionary(entry);
        NSDictionary *info = dictionary(identity[@"Info"]);
        if (name && [name isEqual:info[@"Variant"]] &&
                matchesHexField(identity[@"Cryptex1,ChipID"], chip->cryptex_chip) &&
                matchesHexField(identity[@"Cryptex1,ProductClass"], chip->product_class)) {
            if (selected) {
                close(restoreDirectory);
                return EINVAL;
            }
            selected = identity;
        }
    }
    if (!selected) {
        close(restoreDirectory);
        return ESRCH;
    }

    NSDictionary *components = dictionary(selected[@"Manifest"]);
    NSDictionary *image = dictionary(components[@"Cryptex1,GenericDmg"]);
    int descriptor = openImage(restoreDirectory, dictionary(image[@"Info"])[@"Path"]);
    int error = errno;
    close(restoreDirectory);
    if (descriptor < 0)
        return error;

    *result = [[CryptexImage alloc] initWithImageDescriptor:&descriptor];
    if (descriptor >= 0)
        close(descriptor);
    return *result ? 0 : ENOMEM;
}
