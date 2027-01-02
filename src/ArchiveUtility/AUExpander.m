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

#import "AUExpander.h"
#import "XADSimpleUnarchiver.h"
#import "XADException.h"
#include <sys/stat.h>

NSErrorDomain const AUExpanderErrorDomain = @"AUExpanderErrorDomain";

static NSError *AUError(AUExpanderError code, NSString *description)
{
    return [NSError errorWithDomain:AUExpanderErrorDomain
                               code:code
                           userInfo:@{ NSLocalizedDescriptionKey : description }];
}

static BOOL AUExists(NSURL *url)
{
    struct stat st;
    return lstat([url fileSystemRepresentation], &st) == 0;
}

// What XADSimpleUnarchiver asks of its delegate, on behalf of the expander
@interface AUExpanderBridge : NSObject
@property (weak) AUExpander *expander;
@property (weak) id<AUExpanderDelegate> delegate;
@property BOOL stopped;
@end

@implementation AUExpanderBridge

- (void)simpleUnarchiverNeedsPassword:(XADSimpleUnarchiver *)unarchiver
{
    id<AUExpanderDelegate> delegate = _delegate;
    NSString *password = [delegate respondsToSelector:@selector(expanderNeedsPassword:)]
                             ? [delegate expanderNeedsPassword:_expander]
                             : nil;
    if (password != nil)
        [unarchiver setPassword:password];
}

- (BOOL)extractionShouldStopForSimpleUnarchiver:(XADSimpleUnarchiver *)unarchiver
{
    id<AUExpanderDelegate> delegate = _delegate;
    if ([delegate respondsToSelector:@selector(expanderShouldStop:)] && [delegate expanderShouldStop:_expander])
        _stopped = YES;
    return _stopped;
}

- (void)simpleUnarchiver:(XADSimpleUnarchiver *)unarchiver
    extractionProgressForEntryWithDictionary:(NSDictionary *)dict
                                fileProgress:(off_t)fileProgress
                                          of:(off_t)fileSize
                               totalProgress:(off_t)totalProgress
                                          of:(off_t)totalSize
{
    id<AUExpanderDelegate> delegate = _delegate;
    if (![delegate respondsToSelector:@selector(expander:didProgress:)])
        return;
    [delegate expander:_expander didProgress:totalSize > 0 ? (double) totalProgress / (double) totalSize : -1];
}

@end

@implementation AUExpander

- (instancetype)initWithArchiveURL:(NSURL *)archive
{
    self = [super init];
    if (self != nil)
        _archiveURL = [archive copy];
    return self;
}

+ (NSURL *)URLForName:(NSString *)name inFolder:(NSURL *)folder
{
    NSURL *url = [folder URLByAppendingPathComponent:name];
    if (!AUExists(url))
        return url;
    NSString *extension = [name pathExtension];
    NSString *base = [extension length] > 0 ? [name stringByDeletingPathExtension] : name;
    for (NSInteger n = 2;; n++) {
        NSString *candidate = [extension length] > 0 ? [NSString stringWithFormat:@"%@ %ld.%@", base, (long) n, extension]
                                                     : [NSString stringWithFormat:@"%@ %ld", base, (long) n];
        url = [folder URLByAppendingPathComponent:candidate];
        if (!AUExists(url))
            return url;
    }
}

- (NSURL *)expand:(NSError **)error
{
    NSFileManager *fm = [NSFileManager defaultManager];
    NSURL *folder = [_archiveURL URLByDeletingLastPathComponent];

    XADError openError = XADNoError;
    XADSimpleUnarchiver *unarchiver = [XADSimpleUnarchiver simpleUnarchiverForPath:[_archiveURL path] error:&openError];
    if (unarchiver == nil) {
        if (error)
            *error = openError != XADNoError
                         ? AUError(AUExpanderErrorFailed, [NSString stringWithFormat:@"The archive can't be opened (%@).",
                                                                                     [XADException describeXADError:openError]])
                         : AUError(AUExpanderErrorUnrecognized, @"The format of the archive isn't recognized.");
        return nil;
    }

    // Everything is expanded into a folder of its own next to the archive (so that renaming its results into place
    // stays on the one file system), and the results are moved out of it to names that are free
    NSURL *work = [folder URLByAppendingPathComponent:[NSString stringWithFormat:@".ArchiveUtility.%@", [[NSUUID UUID] UUIDString]]];
    NSError *failure = nil;
    if (![fm createDirectoryAtURL:work withIntermediateDirectories:NO attributes:nil error:&failure]) {
        if (error)
            *error = failure;
        return nil;
    }

    AUExpanderBridge *bridge = [[AUExpanderBridge alloc] init];
    bridge.expander = self;
    bridge.delegate = _delegate;
    [unarchiver setDelegate:bridge];
    [unarchiver setDestination:[work path]];
    [unarchiver setMacResourceForkStyle:XADMacOSXForkStyle];
    [unarchiver setExtractsSubArchives:YES];
    [unarchiver setPropagatesRelevantMetadata:YES];
    [unarchiver setRemovesEnclosingDirectoryForSoloItems:YES];
    // Two entries of one name in the archive both stay
    [unarchiver setAlwaysRenamesFiles:YES];

    XADError parseError = [unarchiver parse];
    XADError unarchiveError = parseError == XADNoError || parseError == XADBreakError ? [unarchiver unarchive] : parseError;
    BOOL stopped = bridge.stopped || unarchiveError == XADBreakError;
    NSInteger extracted = [unarchiver numberOfItemsExtracted];

    NSError *result = nil;
    NSURL *created = nil;
    if (stopped) {
        result = [NSError errorWithDomain:NSCocoaErrorDomain code:NSUserCancelledError userInfo:nil];
    } else if (unarchiveError == XADPasswordError) {
        result = AUError(AUExpanderErrorPassword, @"The archive needs a password.");
    } else if (unarchiveError != XADNoError && extracted == 0) {
        result = AUError(AUExpanderErrorFailed, [NSString stringWithFormat:@"The archive can't be expanded (%@).",
                                                                           [XADException describeXADError:unarchiveError]]);
    } else if (extracted == 0) {
        result = AUError(AUExpanderErrorEmpty, @"The archive has nothing in it to expand.");
    } else {
        // One item: the archive's own result. Entries that failed leave the others in place.
        NSArray<NSString *> *top = [fm contentsOfDirectoryAtPath:[work path] error:NULL];
        for (NSString *item in top) {
            NSURL *target = [AUExpander URLForName:item inFolder:folder];
            if ([fm moveItemAtURL:[work URLByAppendingPathComponent:item] toURL:target error:&failure]) {
                if (created == nil)
                    created = target;
            } else if (result == nil) {
                result = failure;
            }
        }
        if (created != nil && result != nil)
            result = nil; // some of it was expanded
        if (created == nil && result == nil)
            result = AUError(AUExpanderErrorEmpty, @"The archive has nothing in it to expand.");
    }
    [fm removeItemAtURL:work error:NULL];
    if (created == nil && error)
        *error = result;
    return created;
}

@end
