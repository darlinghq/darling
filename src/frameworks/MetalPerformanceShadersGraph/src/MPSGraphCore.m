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

#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>

@implementation MPSGraphObject
@end

@implementation MPSGraphType

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] init];
}

@end

@implementation MPSGraphShapedType

- (instancetype)init
{
    return [self initWithShape:nil dataType:MPSDataTypeInvalid];
}

- (instancetype)initWithShape:(MPSShape *)shape dataType:(MPSDataType)dataType
{
    self = [super init];
    if (self != nil) {
        _shape = shape != nil ? [shape copy] : nil;
        _dataType = dataType;
    }
    return self;
}

- (void)dealloc
{
    [_shape release];
    [super dealloc];
}

- (MPSShape *)shape
{
    @synchronized(self) {
        return [[_shape copy] autorelease];
    }
}

- (void)setShape:(MPSShape *)shape
{
    @synchronized(self) {
        if (_shape != shape) {
            [_shape release];
            _shape = shape != nil ? [shape copy] : nil;
        }
    }
}

- (MPSDataType)dataType
{
    @synchronized(self) {
        return _dataType;
    }
}

- (void)setDataType:(MPSDataType)dataType
{
    @synchronized(self) {
        _dataType = dataType;
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    MPSShape *shapeCopy = self.shape;
    MPSDataType dt = self.dataType;
    return [[[self class] allocWithZone:zone] initWithShape:shapeCopy dataType:dt];
}

- (BOOL)isEqualTo:(MPSGraphShapedType *)object
{
    if (self == object) {
        return YES;
    }
    if (object == nil || ![object isKindOfClass:[MPSGraphShapedType class]]) {
        return NO;
    }
    MPSShape *lhsShape = self.shape;
    MPSShape *rhsShape = object.shape;
    MPSDataType lhsType = self.dataType;
    MPSDataType rhsType = object.dataType;
    if (lhsType != rhsType) {
        return NO;
    }
    if (lhsShape == rhsShape) {
        return YES;
    }
    if (lhsShape == nil || rhsShape == nil) {
        return NO;
    }
    return [lhsShape isEqualToArray:rhsShape];
}

- (BOOL)isEqual:(id)object
{
    if (self == object) {
        return YES;
    }
    if (![object isKindOfClass:[MPSGraphShapedType class]]) {
        return NO;
    }
    return [self isEqualTo:(MPSGraphShapedType *)object];
}

- (NSUInteger)hash
{
    MPSShape *shape = self.shape;
    MPSDataType dt = self.dataType;
    NSUInteger h = shape != nil ? [shape hash] : 0u;
    return (h * 31u) ^ (NSUInteger)dt;
}

@end

@implementation MPSGraphDevice

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _type = MPSGraphDeviceTypeMetal;
        _metalDevice = nil;
    }
    return self;
}

- (instancetype)_initWithMTLDevice:(id<MTLDevice>)metalDevice
{
    self = [super init];
    if (self != nil) {
        _type = MPSGraphDeviceTypeMetal;
        _metalDevice = [(id)metalDevice retain];
    }
    return self;
}

+ (instancetype)deviceWithMTLDevice:(id<MTLDevice>)metalDevice
{
    return [[[self alloc] _initWithMTLDevice:metalDevice] autorelease];
}

- (void)dealloc
{
    [(id)_metalDevice release];
    [super dealloc];
}

- (MPSGraphDeviceType)type
{
    return _type;
}

- (id<MTLDevice>)metalDevice
{
    return [[(id)_metalDevice retain] autorelease];
}

@end

@implementation MPSGraphTensor

- (instancetype)_initWithShape:(MPSShape *)shape
                      dataType:(MPSDataType)dataType
                     operation:(MPSGraphOperation *)operation
{
    self = [super init];
    if (self != nil) {
        _shape = shape != nil ? [shape copy] : nil;
        _dataType = dataType;
        _operation = [operation retain];
    }
    return self;
}

- (void)dealloc
{
    [_shape release];
    [_operation release];
    [super dealloc];
}

- (MPSShape *)shape
{
    return [[_shape copy] autorelease];
}

- (MPSDataType)dataType
{
    return _dataType;
}

- (MPSGraphOperation *)operation
{
    return [[_operation retain] autorelease];
}

- (id)copyWithZone:(NSZone *)zone
{
    (void)zone;
    return [self retain];
}

@end

@implementation MPSGraphOperation

- (void)dealloc
{
    [_inputTensors release];
    [_outputTensors release];
    [_controlDependencies release];
    [_graph release];
    [_name release];
    [super dealloc];
}

- (NSArray<MPSGraphTensor *> *)inputTensors
{
    return _inputTensors != nil ? [[_inputTensors retain] autorelease] : [NSArray array];
}

- (NSArray<MPSGraphTensor *> *)outputTensors
{
    return _outputTensors != nil ? [[_outputTensors retain] autorelease] : [NSArray array];
}

- (NSArray<MPSGraphOperation *> *)controlDependencies
{
    return _controlDependencies != nil ? [[_controlDependencies retain] autorelease] : [NSArray array];
}

- (MPSGraph *)graph
{
    return [[_graph retain] autorelease];
}

- (NSString *)name
{
    return _name != nil ? [[_name copy] autorelease] : @"";
}

- (id)copyWithZone:(NSZone *)zone
{
    (void)zone;
    return [self retain];
}

@end
