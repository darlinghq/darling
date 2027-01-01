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

#import <Vision/VNSequenceRequestHandler.h>
#import "VNImageInput.h"

@implementation VNSequenceRequestHandler

- (instancetype)init
{
    if ((self = [super init]))
        _sequenceIdentity = [[NSObject alloc] init];
    return self;
}

- (void)dealloc
{
    [_sequenceIdentity release];
    [super dealloc];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests kind:(VNImageInputKind)kind
    input:(const void *)input orientation:(int64_t)orientation error:(NSError **)error
{
    VNImageInput *frame = [[VNImageInput alloc] initWithKind: kind input: input orientation: orientation
        options: nil depth: nil];
    BOOL result = VNPerformImageRequests(requests, frame, _sequenceIdentity, error);
    [frame release];
    return result;
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onCGImage:(CGImageRef)image error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputCGImage input: image orientation: VNImplicitOrientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onCGImage:(CGImageRef)image orientation:(CGImagePropertyOrientation)orientation error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputCGImage input: image orientation: orientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onCIImage:(CIImage *)image error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputCIImage input: image orientation: VNImplicitOrientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onCIImage:(CIImage *)image orientation:(CGImagePropertyOrientation)orientation error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputCIImage input: image orientation: orientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onCVPixelBuffer:(CVPixelBufferRef)pixelBuffer error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputPixelBuffer input: pixelBuffer orientation: VNImplicitOrientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onCVPixelBuffer:(CVPixelBufferRef)pixelBuffer orientation:(CGImagePropertyOrientation)orientation error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputPixelBuffer input: pixelBuffer orientation: orientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onCMSampleBuffer:(CMSampleBufferRef)sampleBuffer error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputSampleBuffer input: sampleBuffer orientation: VNImplicitOrientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onCMSampleBuffer:(CMSampleBufferRef)sampleBuffer orientation:(CGImagePropertyOrientation)orientation error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputSampleBuffer input: sampleBuffer orientation: orientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onImageData:(NSData *)imageData error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputData input: imageData orientation: VNImplicitOrientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onImageData:(NSData *)imageData orientation:(CGImagePropertyOrientation)orientation error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputData input: imageData orientation: orientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onImageURL:(NSURL *)imageURL error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputURL input: imageURL orientation: VNImplicitOrientation error: error];
}

- (BOOL)performRequests:(NSArray<VNRequest *> *)requests onImageURL:(NSURL *)imageURL orientation:(CGImagePropertyOrientation)orientation error:(NSError **)error
{
    return [self performRequests: requests kind: VNInputURL input: imageURL orientation: orientation error: error];
}

@end
