/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#import "DAIIdentityStore.h"
#import "DAIError.h"
#import "DarlingAnisetteClient.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static NSError *FileError(NSString *action, NSString *path, int code)
{
    return DAIMakeError(DAIErrorGeneral, @"%@ %@: %s.", action, path, strerror(code));
}

static BOOL WriteAll(int descriptor, NSData *data)
{
    const char *bytes = [data bytes];
    size_t left = [data length];

    while (left > 0) {
        ssize_t count = write(descriptor, bytes, left);

        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return NO;
        }
        bytes += count;
        left -= count;
    }
    return YES;
}

@implementation DAIIdentityStore

+ (BOOL)hasIdentity
{
    struct stat info;

    // lstat, so that a symbolic link to nowhere counts too.
    return lstat([[DarlingAnisetteClient identityPath] fileSystemRepresentation], &info) == 0;
}

+ (NSDictionary *)identityWithError:(NSError **)error
{
    NSString *path = [DarlingAnisetteClient identityPath];
    NSData *data = [NSData dataWithContentsOfFile:path];

    if (data == nil) {
        return DAIFail(error, [self hasIdentity]
            ? DAIMakeError(DAIErrorGeneral, @"The machine identity %@ cannot be read.", path)
            : DAIMakeError(DAIErrorGeneral, @"There is no machine identity yet. Create one with: darling-appleid create-identity"));
    }

    id identity = [NSPropertyListSerialization propertyListWithData:data options:NSPropertyListImmutable format:NULL error:NULL];

    if (![identity isKindOfClass:[NSDictionary class]]) {
        return DAIFail(error, DAIMakeError(DAIErrorGeneral, @"The machine identity %@ is not valid.", path));
    }
    return identity;
}

// Gives the present file a second name, so that it survives being replaced. Returns nil and sets errno on failure.
+ (NSString *)backUpFile:(NSString *)path
{
    NSString *base = [path stringByAppendingFormat:@".backup-%lld", (long long)time(NULL)];
    NSString *backup = base;

    for (int number = 2; link([path fileSystemRepresentation], [backup fileSystemRepresentation]) != 0; number++) {
        if (errno != EEXIST || number > 1000) {
            return nil;
        }
        backup = [base stringByAppendingFormat:@"-%d", number];
    }
    return backup;
}

+ (BOOL)saveIdentity:(NSDictionary *)identity
           replacing:(BOOL)replacing
          backupPath:(NSString **)backupPath
               error:(NSError **)error
{
    NSString *path = [DarlingAnisetteClient identityPath];
    NSString *directory = [path stringByDeletingLastPathComponent];
    NSData *data = [NSPropertyListSerialization dataWithPropertyList:identity format:NSPropertyListXMLFormat_v1_0 options:0 error:NULL];
    char temporary[PATH_MAX];
    NSError *problem = nil;
    NSString *backup = nil;

    if (backupPath) {
        *backupPath = nil;
    }
    if (data == nil) {
        DAIFail(error, DAIMakeError(DAIErrorGeneral, @"The machine identity could not be written as a property list."));
        return NO;
    }
    [[NSFileManager defaultManager] createDirectoryAtPath:directory withIntermediateDirectories:YES
        attributes:[NSDictionary dictionaryWithObject:[NSNumber numberWithShort:0700] forKey:NSFilePosixPermissions] error:NULL];
    // The directory may have been there with another mode.
    if (chmod([directory fileSystemRepresentation], 0700) != 0) {
        DAIFail(error, FileError(@"Cannot use the directory", directory, errno));
        return NO;
    }

    strlcpy(temporary, [[directory stringByAppendingPathComponent:@".identity.XXXXXX"] fileSystemRepresentation], sizeof temporary);

    int descriptor = mkstemp(temporary); // creates it with mode 0600

    if (descriptor < 0) {
        DAIFail(error, FileError(@"Cannot create a file in", directory, errno));
        return NO;
    }
    if (fchmod(descriptor, 0600) != 0 || !WriteAll(descriptor, data) || fsync(descriptor) != 0) {
        problem = FileError(@"Cannot write", path, errno);
    }
    if (close(descriptor) != 0 && problem == nil) {
        problem = FileError(@"Cannot write", path, errno);
    }

    if (problem == nil && replacing && [self hasIdentity]) {
        backup = [self backUpFile:path];
        if (backup == nil) {
            problem = FileError(@"Cannot make a backup of", path, errno);
        } else if (rename(temporary, [path fileSystemRepresentation]) != 0) {
            problem = FileError(@"Cannot replace", path, errno);
            unlink([backup fileSystemRepresentation]); // the original is still in its place
        }
    } else if (problem == nil && link(temporary, [path fileSystemRepresentation]) != 0) {
        // Unlike rename(), link() does not replace a file that appeared in the meantime.
        problem = errno == EEXIST ? DAIMakeError(DAIErrorIdentityExists, @"There is a machine identity already: %@", path)
            : FileError(@"Cannot create", path, errno);
    }
    unlink(temporary); // fails if it was renamed

    if (problem) {
        DAIFail(error, problem);
        return NO;
    }
    if (backupPath) {
        *backupPath = backup;
    }
    return YES;
}

@end
