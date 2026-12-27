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

// Written so that NaN fails too. The region is already standardized.
static BOOL regionIsInUnitSquare(CGRect r)
{
    return r.origin.x >= 0 && r.origin.y >= 0 && r.origin.x + r.size.width <= 1 && r.origin.y + r.size.height <= 1;
}

VNImageOption const VNImageOptionProperties = @"VNImageOptionProperties";
VNImageOption const VNImageOptionCameraIntrinsics = @"VNImageOptionCameraIntrinsics";
VNImageOption const VNImageOptionCIContext = @"VNImageOptionCIContext";

@implementation VNImageRequestHandler

// Nothing here can analyze an image yet, so the initializers keep nothing of their input.
- (instancetype)initWithCGImage:(CGImageRef)image options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithCGImage:(CGImageRef)image orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithCIImage:(CIImage *)image options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithCIImage:(CIImage *)image orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithCVPixelBuffer:(CVPixelBufferRef)pixelBuffer options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithCVPixelBuffer:(CVPixelBufferRef)pixelBuffer orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithCVPixelBuffer:(CVPixelBufferRef)pixelBuffer depthData:(AVDepthData *)depthData orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithCMSampleBuffer:(CMSampleBufferRef)sampleBuffer options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithCMSampleBuffer:(CMSampleBufferRef)sampleBuffer orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithCMSampleBuffer:(CMSampleBufferRef)sampleBuffer depthData:(AVDepthData *)depthData orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithData:(NSData *)imageData options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithData:(NSData *)imageData orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithURL:(NSURL *)imageURL options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

- (instancetype)initWithURL:(NSURL *)imageURL orientation:(CGImagePropertyOrientation)orientation options:(NSDictionary<VNImageOption, id> *)options
{
    return [super init];
}

// Darling has no Vision models, so every request fails and its results stay nil.
- (BOOL)performRequests:(NSArray<VNRequest *> *)requests error:(NSError **)error
{
    NSError *firstError = nil;
    // A completion handler may change the caller's array.
    NSArray *batch = [requests copy];
    // QUIRK: one region outside the unit square fails the whole batch with VNErrorInvalidArgument before
    // any request runs, so no completion handler is called. Not documented. Evidence: black-box
    // observation on macOS 26.7.3 (tier 2). Test: tests/src/vision_image_request_handler.m
    for (id request in batch) {
        if ([request isKindOfClass: [VNImageBasedRequest class]]
                && !regionIsInUnitSquare([(VNImageBasedRequest *)request regionOfInterest])) {
            if (error) {
                *error = [NSError errorWithDomain: VNErrorDomain code: VNErrorInvalidArgument userInfo: nil];
            }
            [batch release];
            return NO;
        }
    }
    for (id request in batch) {
        NSInteger code = VNErrorNotImplemented;
        // QUIRK: an empty region fails that request with VNErrorOperationFailed. Evidence and test: as above.
        if ([request isKindOfClass: [VNImageBasedRequest class]]
                && CGRectIsEmpty([(VNImageBasedRequest *)request regionOfInterest])) {
            code = VNErrorOperationFailed;
        }
        NSError *requestError = [NSError errorWithDomain: VNErrorDomain code: code userInfo: nil];
        // GUESS: of several errors the first one is returned.
        firstError = firstError ?: requestError;

        // Many request classes are still stubs that do not inherit from VNRequest.
        if ([request isKindOfClass: [VNRequest class]]) {
            VNRequestCompletionHandler completionHandler = [(VNRequest *)request completionHandler];
            // The documentation says handlers run on another queue than the caller's. That is not
            // reproduced: they are called directly.
            if (completionHandler) {
                completionHandler(request, requestError);
            }
        }
    }
    [batch release];

    // GUESS: an empty array succeeds.
    if (firstError && error) {
        *error = firstError;
    }
    return firstError == nil;
}

@end
