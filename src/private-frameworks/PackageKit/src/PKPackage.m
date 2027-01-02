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

#import <Foundation/Foundation.h>
#import <PackageKit/PKLeopardPackage.h>
#import <PackageKit/PKPackage.h>
#import <PackageKit/PKPackageInfo.h>
#import <darling-stub-forwarding.h>
#import "PKPackageMetadata.h"
#import <objc/runtime.h>

#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <xar/xar.h>

@interface PKPackageInfo (PKPackageCreation)
- (instancetype)initWithIdentifier:(NSString *)identifier version:(NSString *)version;
@end

static NSData *ReadPackageInfoEntry(xar_t archive)
{
    xar_iter_t iterator = xar_iter_new();
    if (!iterator)
        return nil;

    xar_file_t entry = xar_file_first(archive, iterator);
    for (; entry; entry = xar_file_next(iterator)) {
        char *path = xar_get_path(entry);
        BOOL matches = path && strcmp(path, "PackageInfo") == 0;
        free(path);
        if (matches)
            break;
    }
    xar_iter_free(iterator);

    const char *type = NULL;
    const char *length = NULL;
    if (!entry || xar_prop_get(entry, "type", &type) != 0 || !type ||
        strcmp(type, "file") != 0 ||
        xar_prop_get(entry, "data/size", &length) != 0 || !length)
        return nil;

    char *end;
    unsigned long long expectedSize = strtoull(length, &end, 10);
    // NSXMLDocument's underlying XML reader takes a signed int length.
    if (end == length || *end != '\0' || expectedSize == 0 || expectedSize > INT_MAX)
        return nil;

    char *buffer = NULL;
    size_t size = 0;
    if (xar_extract_tobuffersz(archive, entry, &buffer, &size) != 0 || size != expectedSize) {
        free(buffer);
        return nil;
    }
    return [NSData dataWithBytesNoCopy:buffer length:size freeWhenDone:YES];
}

static NSData *ReadFlatPackageInfo(NSURL *url)
{
    const char *path = url.fileSystemRepresentation;
    if (!path)
        return nil;

    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0)
        return nil;

    NSData *data = nil;
    struct stat status;
    if (fstat(fd, &status) == 0 && S_ISREG(status.st_mode)) {
        // Give XAR the file already checked above so reopening cannot follow a replacement path.
        char descriptorPath[32];
        snprintf(descriptorPath, sizeof(descriptorPath), "/dev/fd/%d", fd);
        xar_t archive = xar_open(descriptorPath, READ);
        if (archive) {
            data = ReadPackageInfoEntry(archive);
            xar_close(archive);
        }
    }
    close(fd);
    return data;
}

// Keep the instance layout used by clients of the i386 Objective-C runtime.
static char packageInfoKey;
static char packageURLKey;

@implementation PKPackage

+ (instancetype)packageWithPath:(NSString *)path
{
    NSData *data = ReadFlatPackageInfo([NSURL fileURLWithPath:path]);
    if (data.length == 0)
        return nil;

    NSXMLDocument *document = [[NSXMLDocument alloc] initWithData:data
        options:NSXMLNodeLoadExternalEntitiesNever error:NULL];
    NSXMLElement *root = document.rootElement;
    if (![root.name isEqualToString:@"pkg-info"])
        return nil;

    NSString *identifier = [[root attributeForName:@"identifier"] stringValue];
    if (!identifier)
        return nil;

    NSString *version = [[root attributeForName:@"version"] stringValue];
    PKPackageInfo *info = [[PKPackageInfo alloc] initWithIdentifier:identifier version:version];
    PKPackage *package = [[PKLeopardPackage alloc] initWithPackageInfo:info metadata:root];
    objc_setAssociatedObject(package, &packageURLKey, [NSURL fileURLWithPath:path], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    return package;
}

- (NSURL *)url
{
    return objc_getAssociatedObject(self, &packageURLKey);
}

- (instancetype)initWithPackageInfo:(PKPackageInfo *)info
{
    self = [super init];
    if (self)
        objc_setAssociatedObject(self, &packageInfoKey, info, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    return self;
}

- (PKPackageInfo *)packageInfo
{
    return objc_getAssociatedObject(self, &packageInfoKey);
}

- (NSString *)packageIdentifier
{
    return self.packageInfo.identifier;
}

- (NSString *)packageVersion
{
    return self.packageInfo.version;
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
