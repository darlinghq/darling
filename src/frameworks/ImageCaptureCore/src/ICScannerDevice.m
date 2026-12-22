/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import "ICScannerPrivate.h"
#import <darling-stub-forwarding.h>
#import <CoreServices/CoreServices.h>
#import <ImageIO/ImageIO.h>
#include <libkern/OSAtomic.h>
#include <stdlib.h>
#include <string.h>

// The documentation gives no string values; macOS 26.7.3 and 10.14.4 report the symbol name for each of these
// (black-box observation). Test: tests/src/imagecapturecore_constants.m
NSString* const ICScannerStatusWarmingUp = @"ICScannerStatusWarmingUp";
NSString* const ICScannerStatusWarmUpDone = @"ICScannerStatusWarmUpDone";

#define DEFAULT_BAND_BYTES (1024 * 1024)

enum { SessionClosed, SessionOpening, SessionOpen, SessionClosing };

typedef struct {
    volatile int32_t *cancelled;
    ICScannerFunctionalUnit *unit;
    int percent;
} Progress;

// Called on the backend's queue while a page is read.
static BOOL progressed(void *context, size_t received, size_t expected)
{
    Progress *progress = context;
    if (expected) {
        int percent = (int)(received >= expected ? 100 : received * 100.0 / expected);
        if (percent != progress->percent) {
            progress->percent = percent;
            ICScannerFunctionalUnit *unit = progress->unit;
            dispatch_async(dispatch_get_main_queue(), ^{
                [unit setProgress:percent];
            });
        }
    }
    return !*progress->cancelled;
}

static void releasePixels(void *info, const void *data, size_t size)
{
    free(info);
}

// One bit images become gray ones and color gets a fourth byte: forms that every encoder takes.
static CGImageRef createImage(const SANEImage *image)
{
    BOOL color = image->bitsPerPixel == 24;
    size_t rowBytes = (size_t)image->width * (color ? 4 : 1);
    uint8_t *pixels = malloc(rowBytes * image->height);
    if (!pixels) {
        return NULL;
    }
    for (int y = 0; y < image->height; y++) {
        const uint8_t *in = image->pixels + (size_t)y * image->bytesPerRow;
        uint8_t *out = pixels + (size_t)y * rowBytes;
        if (color) {
            for (int x = 0; x < image->width; x++) {
                memcpy(out + x * 4, in + x * 3, 3);
                out[x * 4 + 3] = 255;
            }
        } else if (image->bitsPerPixel == 1) {
            for (int x = 0; x < image->width; x++) {
                out[x] = (in[x / 8] & (0x80 >> (x % 8))) ? 255 : 0;
            }
        } else {
            memcpy(out, in, rowBytes);
        }
    }
    CGColorSpaceRef space = color ? CGColorSpaceCreateDeviceRGB() : CGColorSpaceCreateDeviceGray();
    CGDataProviderRef provider = CGDataProviderCreateWithData(pixels, pixels, rowBytes * image->height, releasePixels);
    CGImageRef result = CGImageCreate(image->width, image->height, 8, color ? 32 : 8, rowBytes, space,
        color ? (CGBitmapInfo)kCGImageAlphaNoneSkipLast : (CGBitmapInfo)kCGImageAlphaNone, provider, NULL, NO,
        kCGRenderingIntentDefault);
    CGDataProviderRelease(provider);
    CGColorSpaceRelease(space);
    return result;
}

// The formats ImageIO can write here.
static NSString *extensionFor(NSString *uti)
{
    return [@{ @"public.tiff": @"tiff", @"public.jpeg": @"jpeg", @"public.png": @"png" } objectForKey:uti];
}

// Never replaces a file that is there.
static NSURL *writeImage(const SANEImage *image, NSURL *directory, NSString *name, NSString *uti, NSUInteger dpi)
{
    NSString *extension = extensionFor(uti);
    if ([[name pathExtension] caseInsensitiveCompare:extension] == NSOrderedSame) {
        name = [name stringByDeletingPathExtension];
    }
    NSURL *url = [directory URLByAppendingPathComponent:[name stringByAppendingPathExtension:extension]];
    for (int i = 1; [[NSFileManager defaultManager] fileExistsAtPath:[url path]]; i++) {
        url = [directory URLByAppendingPathComponent:
            [[NSString stringWithFormat:@"%@ %d", name, i] stringByAppendingPathExtension:extension]];
    }
    CGImageRef cgImage = createImage(image);
    CGImageDestinationRef destination = cgImage
        ? CGImageDestinationCreateWithURL((CFURLRef)url, (CFStringRef)uti, 1, NULL) : NULL;
    BOOL written = NO;
    if (destination) {
        NSDictionary *properties = @{ (NSString *)kCGImagePropertyDPIWidth: @(dpi),
            (NSString *)kCGImagePropertyDPIHeight: @(dpi) };
        CGImageDestinationAddImage(destination, cgImage, (CFDictionaryRef)properties);
        written = CGImageDestinationFinalize(destination)
            && [[NSFileManager defaultManager] fileExistsAtPath:[url path]];
        CFRelease(destination);
    }
    CGImageRelease(cgImage);
    return written ? url : nil;
}

@implementation ICScannerDevice

@synthesize transferMode = _transferMode;
@synthesize downloadsDirectory = _downloadsDirectory;
@synthesize documentName = _documentName;
@synthesize documentUTI = _documentUTI;
@synthesize maxMemoryBandSize = _maxMemoryBandSize;
@synthesize selectedFunctionalUnit = _selectedFunctionalUnit;

- (instancetype)initWithSANEName:(NSString *)name
{
    if ((self = [super init])) {
        _SANEName = [name copy];
        _transferMode = ICScannerTransferModeFileBased;
        _documentName = [@"Scan" copy];
        _documentUTI = [@"public.tiff" copy];
        NSString *pictures = [NSSearchPathForDirectoriesInDomains(NSPicturesDirectory, NSUserDomainMask, YES)
            firstObject];
        _downloadsDirectory = [[NSURL fileURLWithPath:pictures ?: NSHomeDirectory() isDirectory:YES] retain];
    }
    return self;
}

- (void)dealloc
{
    // Blocks on the queue keep the device alive, so nothing uses the handle any more.
    if (_handle) {
        int32_t handle = _handle;
        dispatch_async(ICScannerBackendQueue(), ^{
            ICScannerBackendClose(handle);
            ICScannerBackendRelease();
        });
    }
    [_SANEName release];
    [_downloadsDirectory release];
    [_documentName release];
    [_documentUTI release];
    [_units release];
    [_selectedFunctionalUnit release];
    [super dealloc];
}

- (id<ICScannerDeviceDelegate>)scannerDelegate
{
    return (id<ICScannerDeviceDelegate>)_delegate;
}

#pragma mark Session

- (void)reportOpen:(NSError *)error
{
    if ([_delegate respondsToSelector:@selector(device:didOpenSessionWithError:)]) {
        [_delegate device:self didOpenSessionWithError:error];
    }
}

- (void)opened:(NSArray *)descriptions error:(NSError *)error
{
    if (_sessionState != SessionOpening) {
        return;     // closed in the meantime
    }
    if (error) {
        _sessionState = SessionClosed;
        [self reportOpen:error];
        return;
    }
    NSMutableArray *units = [NSMutableArray array];
    for (ICScannerUnitDescription *description in descriptions) {
        [units addObject:[ICScannerFunctionalUnit unitWithDescription:description]];
    }
    _units = [units copy];
    // The flatbed, which comes first, when there is one.
    _selectedFunctionalUnit = [[_units firstObject] retain];
    _sessionState = SessionOpen;
    _hasOpenSession = YES;
    [self reportOpen:nil];
    if (_sessionState == SessionOpen && [_delegate respondsToSelector:@selector(deviceDidBecomeReady:)]) {
        [_delegate deviceDidBecomeReady:self];
    }
}

- (void)requestOpenSession
{
    if (_sessionState != SessionClosed) {
        dispatch_async(dispatch_get_main_queue(), ^{
            [self reportOpen:ICError(ICReturnDeviceFailedToOpenSession, @"The device already has a session.")];
        });
        return;
    }
    _sessionState = SessionOpening;
    dispatch_async(ICScannerBackendQueue(), ^{
        NSError *error = nil;
        NSArray *descriptions = nil;
        int32_t status = DARLING_SANE_UNSUPPORTED;
        if (ICScannerBackendAcquire()) {
            status = ICScannerBackendOpen(_SANEName, &_handle);
            if (status == DARLING_SANE_GOOD) {
                descriptions = ICScannerBackendDescribe(_handle);
            } else {
                _handle = 0;
                ICScannerBackendRelease();
            }
        }
        if (status != DARLING_SANE_GOOD) {
            error = ICError(status == DARLING_SANE_DEVICE_BUSY
                ? ICReturnScannerInUseByLocalUser : ICReturnDeviceFailedToOpenSession,
                @"The scanner could not be opened.");
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            [self opened:descriptions error:error];
        });
    });
}

- (void)closed
{
    _sessionState = SessionClosed;
    _hasOpenSession = NO;
    [_units release];
    _units = nil;
    [_selectedFunctionalUnit release];
    _selectedFunctionalUnit = nil;
}

// Ends the session on the queue, behind whatever it is doing.
- (void)close:(void (^)(void))then
{
    _sessionState = SessionClosing;
    OSAtomicCompareAndSwap32Barrier(0, 1, &_cancelled);
    dispatch_async(ICScannerBackendQueue(), ^{
        if (_handle) {
            ICScannerBackendClose(_handle);
            ICScannerBackendRelease();
            _handle = 0;
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            [self closed];
            then();
        });
    });
}

- (void)requestCloseSession
{
    void (^report)(NSError *) = ^(NSError *error) {
        if ([_delegate respondsToSelector:@selector(device:didCloseSessionWithError:)]) {
            [_delegate device:self didCloseSessionWithError:error];
        }
    };
    if (_sessionState == SessionClosed || _sessionState == SessionClosing) {
        dispatch_async(dispatch_get_main_queue(), ^{
            report(ICError(ICReturnSessionNotOpened, @"The device has no session."));
        });
        return;
    }
    [self close:^{
        report(nil);
    }];
}

- (void)wasRemoved
{
    if (_sessionState == SessionOpening || _sessionState == SessionOpen) {
        [self close:^{}];
    }
    if ([_delegate respondsToSelector:@selector(didRemoveDevice:)]) {
        [_delegate didRemoveDevice:self];
    }
}

#pragma mark Functional units

- (NSArray *)availableFunctionalUnitTypes
{
    NSMutableArray *types = [NSMutableArray array];
    for (ICScannerFunctionalUnit *unit in _units) {
        [types addObject:@([unit type])];
    }
    return types;
}

- (void)requestSelectFunctionalUnit:(ICScannerFunctionalUnitType)type
{
    dispatch_async(dispatch_get_main_queue(), ^{
        NSError *error = nil;
        ICScannerFunctionalUnit *found = nil;
        for (ICScannerFunctionalUnit *unit in _units) {
            if ([unit type] == type) {
                found = unit;
            }
        }
        if (_sessionState != SessionOpen) {
            error = ICError(ICReturnSessionNotOpened, @"The device has no session.");
        } else if (!found || _busy) {
            error = ICError(ICReturnScannerFailedToSelectFunctionalUnit,
                @"The functional unit could not be selected.");
        } else {
            [found retain];
            [_selectedFunctionalUnit release];
            _selectedFunctionalUnit = found;
        }
        if ([_delegate respondsToSelector:@selector(scannerDevice:didSelectFunctionalUnit:error:)]) {
            [[self scannerDelegate] scannerDevice:self didSelectFunctionalUnit:_selectedFunctionalUnit error:error];
        }
    });
}

#pragma mark Scanning

- (void)finished:(ICScannerFunctionalUnit *)unit overview:(BOOL)overview error:(NSError *)error
{
    _busy = NO;
    [unit setScanning:NO overview:overview];
    if (overview) {
        if ([_delegate respondsToSelector:@selector(scannerDevice:didCompleteOverviewScanWithError:)]) {
            [[self scannerDelegate] scannerDevice:self didCompleteOverviewScanWithError:error];
        }
    } else if ([_delegate respondsToSelector:@selector(scannerDevice:didCompleteScanWithError:)]) {
        [[self scannerDelegate] scannerDevice:self didCompleteScanWithError:error];
    }
}

// Hands a page to the main thread. Returns NO when its file could not be written.
- (BOOL)deliver:(const SANEImage *)image unit:(ICScannerFunctionalUnit *)unit overview:(BOOL)overview
    mode:(ICScannerTransferMode)mode directory:(NSURL *)directory name:(NSString *)name uti:(NSString *)uti
    bandBytes:(size_t)bandBytes resolution:(NSUInteger)resolution
{
    if (overview) {
        CGImageRef picture = createImage(image);
        if (!picture) {
            return NO;
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            [unit setOverviewImage:picture];
            CGImageRelease(picture);
        });
    } else if (mode == ICScannerTransferModeMemoryBased) {
        int rows = (int)(bandBytes / image->bytesPerRow);
        rows = rows < 1 ? 1 : rows;
        for (int row = 0; row < image->height; row += rows) {
            ICScannerBandData *band = [[[ICScannerBandData alloc] initWithImage:image firstRow:row
                rows:image->height - row < rows ? image->height - row : rows] autorelease];
            dispatch_async(dispatch_get_main_queue(), ^{
                if (_sessionState == SessionOpen && !_cancelled
                    && [_delegate respondsToSelector:@selector(scannerDevice:didScanToBandData:)]) {
                    [[self scannerDelegate] scannerDevice:self didScanToBandData:band];
                }
            });
        }
    } else {
        NSURL *url = writeImage(image, directory, name, uti, resolution);
        if (!url) {
            return NO;
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            if ([_delegate respondsToSelector:@selector(scannerDevice:didScanToURL:)]) {
                [[self scannerDelegate] scannerDevice:self didScanToURL:url];
            }
        });
    }
    return YES;
}

- (void)scanOverview:(BOOL)overview
{
    ICScannerFunctionalUnit *unit = _selectedFunctionalUnit;
    ICReturnCode failure = overview ? ICReturnScannerFailedToCompleteOverviewScan
        : ICReturnScannerFailedToCompleteScan;
    ICScannerTransferMode mode = _transferMode;
    NSError *refusal = nil;
    if (_sessionState != SessionOpen) {
        refusal = ICError(ICReturnSessionNotOpened, @"The device has no session.");
    } else if (_busy || (overview && ![unit canPerformOverviewScan])) {
        refusal = ICError(failure, @"The scanner cannot scan now.");
    } else if (!overview && mode == ICScannerTransferModeFileBased && !extensionFor(_documentUTI)) {
        refusal = ICError(ICReturnInvalidParam, @"Images of this type cannot be written.");
    }
    if (refusal) {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (overview) {
                if ([_delegate respondsToSelector:@selector(scannerDevice:didCompleteOverviewScanWithError:)]) {
                    [[self scannerDelegate] scannerDevice:self didCompleteOverviewScanWithError:refusal];
                }
            } else if ([_delegate respondsToSelector:@selector(scannerDevice:didCompleteScanWithError:)]) {
                [[self scannerDelegate] scannerDevice:self didCompleteScanWithError:refusal];
            }
        });
        return;
    }

    _busy = YES;
    OSAtomicCompareAndSwap32Barrier(1, 0, &_cancelled);
    [unit setScanning:YES overview:overview];
    ICScanSettings settings;
    [unit getSettings:&settings overview:overview];
    // The strings belong to the unit, which the block keeps alive.
    BOOL feeder = [unit type] == ICScannerFunctionalUnitTypeDocumentFeeder;
    NSURL *directory = _downloadsDirectory ? [[_downloadsDirectory copy] autorelease]
        : [NSURL fileURLWithPath:NSHomeDirectory() isDirectory:YES];
    NSString *name = [_documentName length] ? [[_documentName copy] autorelease] : @"Scan";
    NSString *uti = [[_documentUTI copy] autorelease];
    size_t bandBytes = _maxMemoryBandSize ? _maxMemoryBandSize : DEFAULT_BAND_BYTES;

    dispatch_async(ICScannerBackendQueue(), ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
        int32_t status = DARLING_SANE_CANCELLED;
        BOOL written = YES;
        if (_handle && !_cancelled) {
            status = ICScannerBackendStart(_handle, &settings);
            int pages = 0;
            while (status == DARLING_SANE_GOOD) {
                SANEImage image;
                Progress progress = { &_cancelled, unit, 0 };
                status = ICScannerBackendRead(_handle, &image, progressed, &progress);
                if (status != DARLING_SANE_GOOD) {
                    break;
                }
                written = [self deliver:&image unit:unit overview:overview mode:mode directory:directory
                    name:name uti:uti bandBytes:bandBytes resolution:settings.resolution];
                free(image.pixels);
                pages++;
                if (!written || !feeder) {
                    break;
                }
                status = _cancelled ? DARLING_SANE_CANCELLED : ICScannerBackendStartNext(_handle);
            }
            // A feeder that ran out after some pages has done its work.
            if (status == DARLING_SANE_NO_DOCS && pages > 0) {
                status = DARLING_SANE_GOOD;
            }
            ICScannerBackendStop(_handle);
        }
        NSError *error = nil;
        if (_cancelled || status == DARLING_SANE_CANCELLED) {
            error = ICError(ICReturnScanOperationCanceled, @"The scan was cancelled.");
        } else if (!written) {
            error = ICError(failure, @"The image could not be saved.");
        } else if (status != DARLING_SANE_GOOD) {
            error = ICError(failure, status == DARLING_SANE_NO_DOCS ? @"The document feeder is empty."
                : status == DARLING_SANE_JAMMED ? @"The document feeder is jammed."
                : status == DARLING_SANE_COVER_OPEN ? @"The scanner's cover is open."
                : @"The scanner failed to scan.");
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            [self finished:unit overview:overview error:error];
        });
        [pool drain];
    });
}

- (void)requestOverviewScan
{
    [self scanOverview:YES];
}

- (void)requestScan
{
    [self scanOverview:NO];
}

- (void)cancelScan
{
    if (_busy) {
        OSAtomicCompareAndSwap32Barrier(0, 1, &_cancelled);
    }
}

// Members of the public class that are not implemented answer through the placeholder forwarding.
- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
