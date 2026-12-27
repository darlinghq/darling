/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <ImageIO/ImageIO.h>
#import <QuickLookThumbnailing/QLThumbnailGenerator.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <dispatch/dispatch.h>
#import "QLThumbnailImage.h"
#import "QLThumbnailing-Private.h"

// Thumbnails of the files that QLThumbnailImageCreate can draw, made on a global queue. There is no cache, so there is
// never a low-quality thumbnail ahead of the real one.
//
// Not done yet: icons. A request for one ends with an error, which has NSFeatureUnsupportedError as its reason.
//
// Every QUIRK here is Tier 2 (black-box), macOS 26.7.3, tests/src/quicklook_thumbnails.m.

typedef QLThumbnailGenerationRequestRepresentationTypes Types;
static const Types thumbnailTypes =
    QLThumbnailGenerationRequestRepresentationTypeLowQualityThumbnail | QLThumbnailGenerationRequestRepresentationTypeThumbnail;

static NSError *errorWithCode(QLThumbnailError code)
{
    return [NSError errorWithDomain:QLThumbnailErrorDomain code:code userInfo:nil];
}

static NSError *iconError(void)
{
    NSError *reason = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFeatureUnsupportedError userInfo:nil];
    return [NSError errorWithDomain:QLThumbnailErrorDomain code:QLThumbnailErrorGenerationFailed userInfo:@{NSUnderlyingErrorKey: reason}];
}

// The request is a copy, because its owner can change it in the meantime; only the original can be cancelled.
static QLThumbnailRepresentation *thumbnail(QLThumbnailGenerationRequest *request, QLThumbnailGenerationRequest *original, NSError **error)
{
    NSURL *url = [request _darlingFileURL];
    CGRect contentRect = CGRectZero;
    *error = nil;
    if ([original _darlingWasCancelledSinceStart:request]) {
        *error = errorWithCode(QLThumbnailErrorRequestCancelled);
        return nil;
    }
    // QUIRK: a missing file is an error of Cocoa's.
    if ([url isFileURL] && ![[NSFileManager defaultManager] fileExistsAtPath:[url path]]) {
        *error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileNoSuchFileError userInfo:@{NSURLErrorKey: url}];
        return nil;
    }
    CGImageRef image = _DarlingQLThumbnailCreate(url, request.contentType, request.size, request.scale, request.iconMode, &contentRect);
    if (!image) {
        *error = errorWithCode(QLThumbnailErrorGenerationFailed);
        return nil;
    }
    if ([original _darlingWasCancelledSinceStart:request]) {
        CGImageRelease(image);
        *error = errorWithCode(QLThumbnailErrorRequestCancelled);
        return nil;
    }
    QLThumbnailRepresentation *result = [[[QLThumbnailRepresentation alloc] _darlingInitWithImage:image scale:request.scale contentRect:contentRect] autorelease];
    CGImageRelease(image);
    return result;
}

static void later(dispatch_block_t block)
{
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ @autoreleasepool { block(); } });
}

@implementation QLThumbnailGenerator

+ (QLThumbnailGenerator *)sharedGenerator
{
    static QLThumbnailGenerator *generator;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        generator = [[QLThumbnailGenerator alloc] init];
    });
    return generator;
}

- (void)generateBestRepresentationForRequest:(QLThumbnailGenerationRequest *)request
                           completionHandler:(void (^)(QLThumbnailRepresentation *thumbnail, NSError *error))completionHandler
{
    if (!completionHandler)
        return;
    QLThumbnailGenerationRequest *copy = [request _darlingStart];
    later(^{
        Types types = copy.representationTypes;
        NSError *error = nil;
        QLThumbnailRepresentation *best = nil;
        // QUIRK: without any type there is neither a thumbnail nor an error.
        if (types & thumbnailTypes)
            best = thumbnail(copy, request, &error);
        else if (types != 0)
            error = iconError();
        completionHandler(best, error);
    });
}

- (void)generateRepresentationsForRequest:(QLThumbnailGenerationRequest *)request
                            updateHandler:(void (^)(QLThumbnailRepresentation *thumbnail, QLThumbnailRepresentationType type, NSError *error))updateHandler
{
    if (!updateHandler)
        return;
    QLThumbnailGenerationRequest *copy = [request _darlingStart];
    later(^{
        // QUIRK: one call for each type, from the icon to the thumbnail; none without any type.
        Types types = copy.representationTypes;
        if (types & QLThumbnailGenerationRequestRepresentationTypeIcon)
            updateHandler(nil, QLThumbnailRepresentationTypeIcon, iconError());
        if (!(types & thumbnailTypes))
            return;
        NSError *error = nil;
        QLThumbnailRepresentation *best = thumbnail(copy, request, &error);
        // QUIRK: a missing low-quality thumbnail matters only if the other one failed, and not for a missing file.
        if ([error.domain isEqualToString:QLThumbnailErrorDomain] && (types & QLThumbnailGenerationRequestRepresentationTypeLowQualityThumbnail))
            updateHandler(nil, QLThumbnailRepresentationTypeLowQualityThumbnail, errorWithCode(QLThumbnailErrorNoCachedThumbnail));
        if (best || (types & QLThumbnailGenerationRequestRepresentationTypeThumbnail))
            updateHandler(best, QLThumbnailRepresentationTypeThumbnail, error);
        else if (![error.domain isEqualToString:QLThumbnailErrorDomain])
            updateHandler(nil, QLThumbnailRepresentationTypeLowQualityThumbnail, error);
    });
}

- (void)saveBestRepresentationForRequest:(QLThumbnailGenerationRequest *)request
                             toFileAtURL:(NSURL *)fileURL
                         withContentType:(NSString *)contentType
                       completionHandler:(void (^)(NSError *error))completionHandler
{
    [self saveBestRepresentationForRequest:request toFileAtURL:fileURL asContentType:[UTType typeWithIdentifier:contentType] completionHandler:completionHandler];
}

- (void)saveBestRepresentationForRequest:(QLThumbnailGenerationRequest *)request
                             toFileAtURL:(NSURL *)fileURL
                           asContentType:(UTType *)contentType
                       completionHandler:(void (^)(NSError *error))completionHandler
{
    // QUIRK: a type that is no image is a mistake of the caller, not an error.
    if (![contentType conformsToType:UTTypeImage])
        [NSException raise:NSInvalidArgumentException format:@"A thumbnail cannot be saved as %@.", contentType.identifier];
    QLThumbnailGenerationRequest *copy = [request _darlingStart];
    later(^{
        NSError *error = nil;
        QLThumbnailRepresentation *best = nil;
        if (copy.representationTypes & thumbnailTypes)
            best = thumbnail(copy, request, &error);
        else
            error = iconError();
        if (best) {
            NSMutableData *data = [NSMutableData data];
            CGImageDestinationRef destination = CGImageDestinationCreateWithData((CFMutableDataRef)data, (CFStringRef)contentType.identifier, 1, NULL);
            if (destination)
                CGImageDestinationAddImage(destination, best.CGImage, NULL);
            if (!destination || !CGImageDestinationFinalize(destination))
                error = errorWithCode(QLThumbnailErrorSavingToURLFailed);
            else if (![data writeToURL:fileURL options:NSDataWritingAtomic error:&error])
                error = error.userInfo[NSUnderlyingErrorKey] ?: error; // QUIRK: the error is that of the system.
            if (destination)
                CFRelease(destination);
        }
        if (completionHandler)
            completionHandler(error);
    });
}

// GUESS: a cancel counts until the picture is drawn; the drawing itself is not interrupted.
- (void)cancelRequest:(QLThumbnailGenerationRequest *)request
{
    [request _darlingCancel];
}

@end
