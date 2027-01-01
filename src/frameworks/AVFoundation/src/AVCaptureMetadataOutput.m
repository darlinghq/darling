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

#import <AVFoundation/AVCaptureMetadataOutput.h>

// Darling recognizes no metadata in captured video, so no metadata object type is available and the delegate is
// never called.
@implementation AVCaptureMetadataOutput

- (instancetype)init
{
    if (!(self = [super init]))
        return nil;
    _types = [@[] retain];
    _rectOfInterest = CGRectMake(0, 0, 1, 1);
    return self;
}

+ (instancetype)new
{
    return [[self alloc] init];
}

- (void)dealloc
{
    if (_queue)
        dispatch_release(_queue);
    [_types release];
    [super dealloc];
}

// As documented: a delegate needs a serial queue to be called on, and clearing the delegate clears the queue.
- (void)setMetadataObjectsDelegate:(id<AVCaptureMetadataOutputObjectsDelegate>)objectsDelegate queue:(dispatch_queue_t)objectsCallbackQueue
{
    if (objectsDelegate && !objectsCallbackQueue)
        [NSException raise: NSInvalidArgumentException format: @"a metadata objects delegate needs a callback queue"];
    if (objectsCallbackQueue)
        dispatch_retain(objectsCallbackQueue);
    if (_queue)
        dispatch_release(_queue);
    _delegate = objectsDelegate;
    _queue = objectsDelegate ? objectsCallbackQueue : NULL;
    if (!objectsDelegate && objectsCallbackQueue)
        dispatch_release(objectsCallbackQueue);
}

- (id<AVCaptureMetadataOutputObjectsDelegate>)metadataObjectsDelegate
{
    return _delegate;
}

- (dispatch_queue_t)metadataObjectsCallbackQueue
{
    return _queue;
}

- (NSArray<AVMetadataObjectType> *)availableMetadataObjectTypes
{
    return @[];
}

- (NSArray<AVMetadataObjectType> *)metadataObjectTypes
{
    return _types;
}

// The documentation raises an exception for a type that is not available.
- (void)setMetadataObjectTypes:(NSArray<AVMetadataObjectType> *)types
{
    NSArray *available = [self availableMetadataObjectTypes];
    for (AVMetadataObjectType type in types) {
        if (![available containsObject: type])
            [NSException raise: NSInvalidArgumentException format: @"unsupported metadata object type %@", type];
    }
    types = [(types ?: @[]) copy];
    [_types release];
    _types = types;
}

- (CGRect)rectOfInterest
{
    return _rectOfInterest;
}

- (void)setRectOfInterest:(CGRect)rect
{
    _rectOfInterest = rect;
}

@end

@implementation AVMetadataMachineReadableCodeObject

- (NSArray<NSDictionary *> *)corners
{
    return @[];
}

- (NSString *)stringValue
{
    return nil;
}

- (id)descriptor
{
    return nil;
}

@end
