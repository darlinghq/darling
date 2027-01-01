/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#import "AUCompressor.h"
#import "AUExpander.h"
#include <copyfile.h>
#include <dirent.h>
#include <errno.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

NSErrorDomain const AUCompressorErrorDomain = @"AUCompressorErrorDomain";

static NSError *AUCompressorPOSIXError(int code, NSString *path)
{
    return [NSError errorWithDomain:NSPOSIXErrorDomain
                               code:code
                           userInfo:@{ NSLocalizedDescriptionKey : [NSString stringWithFormat:@"%@: %s", path, strerror(code)] }];
}

@implementation AUCompressor {
    atomic_bool _stopped;
    NSTask *_task;
}

- (instancetype)initWithItems:(NSArray<NSURL *> *)items
{
    self = [super init];
    if (self != nil)
        _items = [items copy];
    return self;
}

- (NSString *)archiveName
{
    return [_items count] == 1 ? [[_items[0] lastPathComponent] stringByAppendingPathExtension:@"zip"] : @"Archive.zip";
}

- (void)stop
{
    atomic_store(&_stopped, true);
    @synchronized(self) {
        if ([_task isRunning])
            [_task terminate];
    }
}

// A copy of item at path that costs no space for file data: directories are made again, symbolic links recreated and
// files hard-linked (copied where the file system can't link). The originals are only read.
- (int)stageItem:(const char *)item at:(const char *)path
{
    struct stat st;

    if (atomic_load(&_stopped))
        return ECANCELED;
    if (lstat(item, &st) != 0)
        return errno;
    if (S_ISREG(st.st_mode)) {
        if (link(item, path) == 0)
            return 0;
        return copyfile(item, path, NULL, COPYFILE_ALL | COPYFILE_EXCL | COPYFILE_NOFOLLOW) == 0 ? 0 : errno;
    }
    if (S_ISLNK(st.st_mode))
        return copyfile(item, path, NULL, COPYFILE_ALL | COPYFILE_EXCL | COPYFILE_NOFOLLOW) == 0 ? 0 : errno;
    if (!S_ISDIR(st.st_mode))
        return ENOTSUP;

    if (mkdir(path, 0700) != 0)
        return errno;
    DIR *directory = opendir(item);
    if (directory == NULL)
        return errno;
    int result = 0;
    struct dirent *entry;
    while (result == 0 && (entry = readdir(directory)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        char *child = NULL, *copy = NULL;
        if (asprintf(&child, "%s/%s", item, entry->d_name) < 0 || asprintf(&copy, "%s/%s", path, entry->d_name) < 0)
            result = ENOMEM;
        else
            result = [self stageItem:child at:copy];
        free(child);
        free(copy);
    }
    closedir(directory);
    // The permissions, times and extended attributes, once nothing more is written into it
    if (result == 0 && copyfile(item, path, NULL, COPYFILE_METADATA | COPYFILE_NOFOLLOW) != 0)
        result = errno;
    return result;
}

- (BOOL)runDitto:(NSArray<NSString *> *)arguments error:(NSError **)error
{
    NSTask *task = [[NSTask alloc] init];
    task.launchPath = @"/usr/bin/ditto";
    task.arguments = arguments;
    NSPipe *pipe = [NSPipe pipe];
    task.standardError = pipe;
    @synchronized(self) {
        if (atomic_load(&_stopped))
            return NO;
        @try {
            [task launch];
        } @catch (NSException *exception) {
            if (error)
                *error = [NSError errorWithDomain:AUCompressorErrorDomain
                                             code:1
                                         userInfo:@{ NSLocalizedDescriptionKey : [exception reason] ?: @"ditto can't be run." }];
            return NO;
        }
        _task = task;
    }
    NSData *messages = [[pipe fileHandleForReading] readDataToEndOfFile];
    [task waitUntilExit];
    @synchronized(self) {
        _task = nil;
    }
    if (task.terminationStatus == 0)
        return YES;
    if (error) {
        NSString *text = [[NSString alloc] initWithData:messages encoding:NSUTF8StringEncoding];
        text = [text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
        *error = [NSError errorWithDomain:AUCompressorErrorDomain
                                     code:1
                                 userInfo:@{ NSLocalizedDescriptionKey : [text length] > 0 ? text : @"ditto failed." }];
    }
    return NO;
}

- (NSURL *)compress:(NSError **)error
{
    NSError *failure = nil;
    NSURL *result = nil;
    NSFileManager *fm = [NSFileManager defaultManager];
    NSURL *folder = [_items.firstObject URLByDeletingLastPathComponent];
    char *work = NULL;

    // The archive is written in a folder of its own beside the destination, then renamed into place
    if ([_items count] == 0 || asprintf(&work, "%s/.compress-XXXXXX", [folder fileSystemRepresentation]) < 0
        || mkdtemp(work) == NULL) {
        if (error)
            *error = AUCompressorPOSIXError([_items count] == 0 ? EINVAL : errno, [folder path] ?: @"");
        free(work);
        return nil;
    }
    NSURL *workURL = [NSURL fileURLWithPath:[fm stringWithFileSystemRepresentation:work length:strlen(work)] isDirectory:YES];
    free(work);
    NSURL *archive = [workURL URLByAppendingPathComponent:@"archive.zip"];

    NSMutableArray<NSString *> *arguments = [NSMutableArray arrayWithObjects:@"-c", @"-k", @"--sequesterRsrc", nil];
    NSString *source = nil;
    struct stat st;
    // ditto archives one folder or file, following a symbolic link given to it
    if ([_items count] == 1 && lstat([_items[0] fileSystemRepresentation], &st) == 0 && !S_ISLNK(st.st_mode)) {
        source = [_items[0] path];
        if (S_ISDIR(st.st_mode))
            [arguments addObject:@"--keepParent"];
    } else {
        NSURL *stage = [workURL URLByAppendingPathComponent:@"items" isDirectory:YES];
        if (mkdir([stage fileSystemRepresentation], 0700) != 0)
            failure = AUCompressorPOSIXError(errno, [stage path]);
        for (NSURL *item in _items) {
            if (failure != nil)
                break;
            NSURL *copy = [AUExpander URLForName:[item lastPathComponent] inFolder:stage];
            int code = [self stageItem:[item fileSystemRepresentation] at:[copy fileSystemRepresentation]];
            if (code != 0)
                failure = AUCompressorPOSIXError(code, [item path]);
        }
        source = [stage path];
    }

    if (failure == nil) {
        [arguments addObject:source];
        [arguments addObject:[archive path]];
        if ([self runDitto:arguments error:&failure]) {
            // Never over an item that has the name by now
            for (;;) {
                NSURL *target = [AUExpander URLForName:self.archiveName inFolder:folder];
                if (atomic_load(&_stopped))
                    break;
                if (renamex_np([archive fileSystemRepresentation], [target fileSystemRepresentation], RENAME_EXCL) == 0) {
                    result = target;
                    break;
                }
                if (errno != EEXIST) {
                    failure = AUCompressorPOSIXError(errno, [target path]);
                    break;
                }
            }
        }
    }
    [fm removeItemAtURL:workURL error:NULL];

    if (result == nil && atomic_load(&_stopped))
        failure = [NSError errorWithDomain:NSCocoaErrorDomain code:NSUserCancelledError userInfo:nil];
    if (result == nil && error)
        *error = failure;
    return result;
}

@end
