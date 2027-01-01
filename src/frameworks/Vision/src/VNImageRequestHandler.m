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

#import <Vision/VNImageRequestHandler.h>
#import <Vision/VNError.h>
#import <Vision/VNImageBasedRequest.h>
#import "VNImageInput.h"
#import "VNPersonSegmentation.h"

// Written so that NaN fails too. The region is already standardized.
BOOL VNRegionIsInUnitSquare(CGRect r)
{
    return r.origin.x >= 0 && r.origin.y >= 0 && r.origin.x + r.size.width <= 1 && r.origin.y + r.size.height <= 1;
}

VNImageOption const VNImageOptionProperties = @"VNImageOptionProperties";
VNImageOption const VNImageOptionCameraIntrinsics = @"VNImageOptionCameraIntrinsics";
VNImageOption const VNImageOptionCIContext = @"VNImageOptionCIContext";

@implementation VNImageRequestHandler

- (instancetype)initWithKind:(VNImageInputKind)kind input:(const void *)input
    orientation:(int64_t)orientation options:(NSDictionary *)options depth:(id)depth
{
    if ((self = [super init]))
        _imageInput = [[VNImageInput alloc] initWithKind: kind input: input orientation: orientation
            options: options depth: depth];
    return self;
}

- (void)dealloc
{
    [_imageInput release];
    [super dealloc];
}

- (instancetype)initWithCGImage:(CGImageRef)image options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputCGImage input: image orientation: VNImplicitOrientation
        options: options depth: nil];
}

- (instancetype)initWithCGImage:(CGImageRef)image orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputCGImage input: image orientation: orientation
        options: options depth: nil];
}

- (instancetype)initWithCIImage:(CIImage *)image options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputCIImage input: image orientation: VNImplicitOrientation
        options: options depth: nil];
}

- (instancetype)initWithCIImage:(CIImage *)image orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputCIImage input: image orientation: orientation
        options: options depth: nil];
}

- (instancetype)initWithCVPixelBuffer:(CVPixelBufferRef)pixelBuffer options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputPixelBuffer input: pixelBuffer orientation: VNImplicitOrientation
        options: options depth: nil];
}

- (instancetype)initWithCVPixelBuffer:(CVPixelBufferRef)pixelBuffer orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputPixelBuffer input: pixelBuffer orientation: orientation
        options: options depth: nil];
}

- (instancetype)initWithCVPixelBuffer:(CVPixelBufferRef)pixelBuffer depthData:(AVDepthData *)depthData orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputPixelBuffer input: pixelBuffer orientation: orientation
        options: options depth: (id)depthData];
}

- (instancetype)initWithCMSampleBuffer:(CMSampleBufferRef)sampleBuffer options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputSampleBuffer input: sampleBuffer orientation: VNImplicitOrientation
        options: options depth: nil];
}

- (instancetype)initWithCMSampleBuffer:(CMSampleBufferRef)sampleBuffer orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputSampleBuffer input: sampleBuffer orientation: orientation
        options: options depth: nil];
}

- (instancetype)initWithCMSampleBuffer:(CMSampleBufferRef)sampleBuffer depthData:(AVDepthData *)depthData orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputSampleBuffer input: sampleBuffer orientation: orientation
        options: options depth: (id)depthData];
}

- (instancetype)initWithData:(NSData *)imageData options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputData input: imageData orientation: VNImplicitOrientation
        options: options depth: nil];
}

- (instancetype)initWithData:(NSData *)imageData orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputData input: imageData orientation: orientation
        options: options depth: nil];
}

- (instancetype)initWithURL:(NSURL *)imageURL options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputURL input: imageURL orientation: VNImplicitOrientation
        options: options depth: nil];
}

- (instancetype)initWithURL:(NSURL *)imageURL orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [self initWithKind: VNInputURL input: imageURL orientation: orientation
        options: options depth: nil];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests error:(NSError **)error
{
    return VNPerformImageRequests(requests, _imageInput, nil, error);
}

@end

BOOL VNPerformImageRequests(NSArray<VNRequest *> *requests, VNImageInput *input, id stream, NSError **error)
{
    NSError *firstError = nil;
    // A completion handler may change the caller's array.
    NSArray *batch = [requests copy];
    [input retain];
    [stream retain];
    @try {
        // QUIRK: one region outside the unit square fails the whole batch with VNErrorInvalidArgument before
        // any request runs, so no completion handler is called. Not documented. Evidence: black-box
        // observation on macOS 26.7.3 (tier 2). Test: tests/src/vision_image_request_handler.m
        for (id request in batch) {
            if ([request isKindOfClass: [VNImageBasedRequest class]]
                    && !VNRegionIsInUnitSquare([(VNImageBasedRequest *)request regionOfInterest])) {
                if (error) {
                    *error = [NSError errorWithDomain: VNErrorDomain code: VNErrorInvalidArgument userInfo: nil];
                }
                return NO;
            }
        }
        for (id request in batch) {
            NSError *requestError = nil;
            if ([request respondsToSelector: @selector(darlingPerformWithInput:stream:)]) {
                requestError = [(id<VNImageRequestPerforming>)request darlingPerformWithInput: input stream: stream];
            } else {
                NSInteger code = VNErrorNotImplemented;
                // QUIRK: an empty region fails the request with VNErrorOperationFailed.
                // Evidence: black-box observation on macOS 26.7.3. Test: vision_image_request_handler.
                if ([request isKindOfClass: [VNImageBasedRequest class]]
                        && CGRectIsEmpty([(VNImageBasedRequest *)request regionOfInterest])) {
                    code = VNErrorOperationFailed;
                }
                requestError = [NSError errorWithDomain: VNErrorDomain code: code userInfo: nil];
            }
            // GUESS: of several errors the first one is returned.
            firstError = firstError ?: requestError;

            // Many request classes are still stubs that do not inherit from VNRequest.
            if ([request isKindOfClass: [VNRequest class]]) {
                VNRequestCompletionHandler completionHandler = [(VNRequest *)request completionHandler];
                // QUIRK: sequence completions run inline. Evidence: black-box observation on
                // macOS 26.7.3. Test: vision_person_segmentation_masks. Image completions keep batch order.
                if (completionHandler) {
                    completionHandler(request, requestError);
                }
            }
        }
    } @finally {
        [stream release];
        [input release];
        [batch release];
    }

    // GUESS: an empty array succeeds.
    if (firstError && error) {
        *error = firstError;
    }
    return firstError == nil;
}
