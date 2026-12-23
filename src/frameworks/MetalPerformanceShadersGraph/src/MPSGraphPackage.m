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

// Darling's own format for serialized executables. Apple does not document the layout of its
// .mpsgraphpackage, so packages written on macOS cannot be loaded here, and macOS cannot load
// these.
//
// A package is a directory holding darling-mpsgraph.plist, a binary property list:
//   format        "org.darlinghq.mpsgraph"
//   version       1
//   options       MPSGraphOptions of the executable
//   operations    the operations the executable needs, in the order they were added to the graph:
//                   kernel, name, class, inputs ([operation, output] pairs), dependencies
//                   (operation numbers), attributes, outputs (number of outputs)
//   placeholders, feeds, targets   [operation, output] pairs
//   targetOperations               operation numbers
// Attribute values are wrapped so that references survive: a string, number or data stands for
// itself, {a: [...]} is an array, {d: {...}} a dictionary, {t: [operation, output]} a tensor and
// {o: operation} an operation. Variables are saved with their initial values.

#import "MPSGraphKernel.h"
#import "MPSGraphRun.h"
#import <MetalPerformanceShadersGraph/MPSGraphExecutable.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

static NSString *const kPackageFile = @"darling-mpsgraph.plist";
static NSString *const kPackageFormat = @"org.darlinghq.mpsgraph";

static NSValue *key(id object)
{
    return [NSValue valueWithNonretainedObject:object];
}

// ---- writing ----

static NSArray *tensorReference(MPSGraphTensor *tensor, NSDictionary *numbers)
{
    MPSGraphOperation *op = tensor.operation;
    NSNumber *number = numbers[key(op)];
    NSUInteger output = [op.outputTensors indexOfObjectIdenticalTo:tensor];
    if (number == nil || output == NSNotFound)
        return nil;
    return @[ number, @(output) ];
}

// Every operation a value refers to.
static void collectReferences(id value, NSMutableArray *found)
{
    if ([value isKindOfClass:[MPSGraphTensor class]]) {
        if (((MPSGraphTensor *)value).operation != nil)
            [found addObject:((MPSGraphTensor *)value).operation];
    } else if ([value isKindOfClass:[MPSGraphOperation class]]) {
        [found addObject:value];
    } else if ([value isKindOfClass:[NSArray class]]) {
        for (id element in value)
            collectReferences(element, found);
    } else if ([value isKindOfClass:[NSDictionary class]]) {
        for (id element in [value allValues])
            collectReferences(element, found);
    }
}

// The plist form of an attribute value, or nil for a value that cannot be saved.
static id encodeValue(id value, NSDictionary *numbers)
{
    if ([value isKindOfClass:[NSString class]] || [value isKindOfClass:[NSNumber class]] ||
        [value isKindOfClass:[NSData class]])
        return value;
    if ([value isKindOfClass:[MPSGraphTensor class]]) {
        NSArray *reference = tensorReference(value, numbers);
        return reference != nil ? @{ @"t": reference } : nil;
    }
    if ([value isKindOfClass:[MPSGraphOperation class]]) {
        NSNumber *number = numbers[key(value)];
        return number != nil ? @{ @"o": number } : nil;
    }
    if ([value isKindOfClass:[NSArray class]]) {
        NSMutableArray *array = [NSMutableArray array];
        for (id element in value) {
            id encoded = encodeValue(element, numbers);
            if (encoded == nil)
                return nil;
            [array addObject:encoded];
        }
        return @{ @"a": array };
    }
    if ([value isKindOfClass:[NSDictionary class]]) {
        NSMutableDictionary *dictionary = [NSMutableDictionary dictionary];
        for (id name in value) {
            id encoded = encodeValue(value[name], numbers);
            if (encoded == nil || ![name isKindOfClass:[NSString class]])
                return nil;
            dictionary[name] = encoded;
        }
        return @{ @"d": dictionary };
    }
    return nil;
}

@implementation MPSGraphExecutable (MPSGraphPackage)

- (BOOL)_writePackageAtPath:(NSString *)path error:(NSError **)error
{
    MPSGraph *graph;
    NSArray<MPSGraphTensor *> *feeds, *targets;
    NSArray<MPSGraphOperation *> *targetOperations;
    MPSGraphOptions options;
    @synchronized(self) {
        graph = [[_graph retain] autorelease];
        feeds = [[_feedTensors retain] autorelease] ?: @[];
        targets = [[_targetTensors retain] autorelease] ?: @[];
        targetOperations = [[_targetOperations retain] autorelease] ?: @[];
        options = _options;
    }
    if (graph == nil) {
        *error = MPSGraphMakeError(@"the executable has no graph to save");
        return NO;
    }

    // the operations the targets and feeds reach
    NSMutableArray *pending = [NSMutableArray arrayWithArray:targetOperations];
    collectReferences(feeds, pending);
    collectReferences(targets, pending);
    NSMutableSet *needed = [NSMutableSet set];
    while (pending.count > 0) {
        MPSGraphOperation *op = [[pending.lastObject retain] autorelease];
        [pending removeLastObject];
        if ([needed containsObject:key(op)])
            continue;
        [needed addObject:key(op)];
        collectReferences(op.inputTensors, pending);
        collectReferences(op.controlDependencies, pending);
        collectReferences(MPSGraphOperationAttributes(op), pending);
    }
    NSMutableArray<MPSGraphOperation *> *operations = [NSMutableArray array];
    NSMutableDictionary *numbers = [NSMutableDictionary dictionary];
    for (MPSGraphOperation *op in [graph _allOperations]) {
        if ([needed containsObject:key(op)]) {
            numbers[key(op)] = @(operations.count);
            [operations addObject:op];
        }
    }

    NSMutableArray *records = [NSMutableArray array];
    for (MPSGraphOperation *op in operations) {
        const MPSGraphKernel *kernel = MPSGraphOperationKernel(op);
        NSDictionary *attributes = MPSGraphOperationAttributes(op);
        id encoded = encodeValue(attributes, numbers);
        NSMutableArray *inputs = [NSMutableArray array];
        for (MPSGraphTensor *input in op.inputTensors) {
            NSArray *reference = tensorReference(input, numbers);
            if (reference == nil)
                encoded = nil;
            else
                [inputs addObject:reference];
        }
        NSMutableArray *dependencies = [NSMutableArray array];
        for (MPSGraphOperation *dependency in op.controlDependencies) {
            if (numbers[key(dependency)] != nil)
                [dependencies addObject:numbers[key(dependency)]];
        }
        if (kernel == NULL || encoded == nil) {
            *error = MPSGraphMakeError(@"operation %@ (%s) cannot be saved", op.name,
                                       kernel != NULL ? kernel->name : "no kernel");
            return NO;
        }
        [records addObject:@{
            @"kernel": @(kernel->name),
            @"name": op.name,
            @"class": NSStringFromClass([op class]),
            @"inputs": inputs,
            @"dependencies": dependencies,
            @"attributes": encoded,
            @"outputs": @(op.outputTensors.count),
        }];
    }

    NSMutableArray *(^references)(NSArray *) = ^(NSArray *tensors) {
        NSMutableArray *list = [NSMutableArray array];
        for (MPSGraphTensor *tensor in tensors) {
            NSArray *reference = tensorReference(tensor, numbers);
            if (reference != nil)
                [list addObject:reference];
        }
        return list;
    };
    NSMutableArray *targetNumbers = [NSMutableArray array];
    for (MPSGraphOperation *op in targetOperations) {
        if (numbers[key(op)] != nil)
            [targetNumbers addObject:numbers[key(op)]];
    }
    NSDictionary *package = @{
        @"format": kPackageFormat,
        @"version": @1,
        @"options": @((unsigned long long)options),
        @"operations": records,
        @"placeholders": references(graph.placeholderTensors),
        @"feeds": references(feeds),
        @"targets": references(targets),
        @"targetOperations": targetNumbers,
    };
    NSData *data = [NSPropertyListSerialization dataWithPropertyList:package format:NSPropertyListBinaryFormat_v1_0
                                                             options:0 error:error];
    if (data == nil)
        return NO;
    if (![[NSFileManager defaultManager] createDirectoryAtPath:path withIntermediateDirectories:YES
                                                     attributes:nil error:error])
        return NO;
    return [data writeToFile:[path stringByAppendingPathComponent:kPackageFile] options:NSDataWritingAtomic
                       error:error];
}

// ---- reading ----

// Numbers from a package are untrusted: every lookup checks them.
static MPSGraphTensor *decodeTensor(id reference, NSArray<MPSGraphOperation *> *operations)
{
    if (![reference isKindOfClass:[NSArray class]] || [reference count] != 2 ||
        ![reference[0] isKindOfClass:[NSNumber class]] || ![reference[1] isKindOfClass:[NSNumber class]])
        return nil;
    NSUInteger op = [reference[0] unsignedIntegerValue], output = [reference[1] unsignedIntegerValue];
    if (op >= operations.count || output >= operations[op].outputTensors.count)
        return nil;
    return operations[op].outputTensors[output];
}

static id decodeValue(id value, NSArray<MPSGraphOperation *> *operations)
{
    if ([value isKindOfClass:[NSString class]] || [value isKindOfClass:[NSNumber class]] ||
        [value isKindOfClass:[NSData class]])
        return value;
    if (![value isKindOfClass:[NSDictionary class]])
        return nil;
    if (value[@"t"] != nil)
        return decodeTensor(value[@"t"], operations);
    if (value[@"o"] != nil) {
        NSUInteger number = [value[@"o"] isKindOfClass:[NSNumber class]] ? [value[@"o"] unsignedIntegerValue]
                                                                         : NSUIntegerMax;
        return number < operations.count ? operations[number] : nil;
    }
    if ([value[@"a"] isKindOfClass:[NSArray class]]) {
        NSMutableArray *array = [NSMutableArray array];
        for (id element in value[@"a"]) {
            id decoded = decodeValue(element, operations);
            if (decoded == nil)
                return nil;
            [array addObject:decoded];
        }
        return array;
    }
    if ([value[@"d"] isKindOfClass:[NSDictionary class]]) {
        NSMutableDictionary *dictionary = [NSMutableDictionary dictionary];
        for (id name in value[@"d"]) {
            id decoded = decodeValue(value[@"d"][name], operations);
            if (decoded == nil)
                return nil;
            dictionary[name] = decoded;
        }
        return dictionary;
    }
    return nil;
}

static BOOL decodeTensors(id references, NSArray<MPSGraphOperation *> *operations, NSMutableArray *tensors)
{
    if (![references isKindOfClass:[NSArray class]])
        return NO;
    for (id reference in references) {
        MPSGraphTensor *tensor = decodeTensor(reference, operations);
        if (tensor == nil)
            return NO;
        [tensors addObject:tensor];
    }
    return YES;
}

static BOOL decodeOperations(id numbers, NSArray<MPSGraphOperation *> *operations, NSMutableArray *found)
{
    if (![numbers isKindOfClass:[NSArray class]])
        return NO;
    for (id number in numbers) {
        if (![number isKindOfClass:[NSNumber class]] || [number unsignedIntegerValue] >= operations.count)
            return NO;
        [found addObject:operations[[number unsignedIntegerValue]]];
    }
    return YES;
}

- (BOOL)_readPackageAtPath:(NSString *)path error:(NSError **)error
{
    NSData *data = [NSData dataWithContentsOfFile:[path stringByAppendingPathComponent:kPackageFile]
                                          options:0 error:error];
    if (data == nil)
        return NO;
    NSDictionary *package = [NSPropertyListSerialization propertyListWithData:data options:NSPropertyListImmutable
                                                                        format:NULL error:error];
    if (package == nil)
        return NO;
    *error = MPSGraphMakeError(@"not a Darling MPSGraph package of a known version, or a damaged one");
    if (![package isKindOfClass:[NSDictionary class]] || ![package[@"format"] isEqual:kPackageFormat] ||
        ![package[@"version"] isEqual:@1] || ![package[@"operations"] isKindOfClass:[NSArray class]])
        return NO;

    MPSGraph *graph = [[[MPSGraph alloc] init] autorelease];
    NSMutableArray<MPSGraphOperation *> *operations = [NSMutableArray array];
    NSArray *records = package[@"operations"];
    for (NSDictionary *record in records) {
        if (![record isKindOfClass:[NSDictionary class]] || ![record[@"kernel"] isKindOfClass:[NSString class]] ||
            ![record[@"class"] isKindOfClass:[NSString class]])
            return NO;
        const char *kernel = [record[@"kernel"] UTF8String];
        Class cls = NSClassFromString(record[@"class"]);
        NSMutableArray<MPSGraphTensor *> *inputs = [NSMutableArray array];
        id attributes = decodeValue(record[@"attributes"], operations);
        if (MPSGraphFindKernel(kernel) == NULL || ![cls isSubclassOfClass:[MPSGraphOperation class]] ||
            ![attributes isKindOfClass:[NSDictionary class]] || !decodeTensors(record[@"inputs"], operations, inputs))
            return NO;
        id name = record[@"name"];
        MPSGraphOperation *op = [graph _addOperationOfClass:cls kernel:kernel inputs:inputs attributes:attributes
                                                       name:[name isKindOfClass:[NSString class]] ? name : nil];
        if (![record[@"outputs"] isEqual:@(op.outputTensors.count)])
            return NO;
        [operations addObject:op];
    }
    for (NSUInteger i = 0; i < operations.count; i++) {
        NSMutableArray *dependencies = [NSMutableArray array];
        if (!decodeOperations(records[i][@"dependencies"], operations, dependencies))
            return NO;
        [operations[i] _addControlDependencies:dependencies];
    }

    NSMutableArray *placeholders = [NSMutableArray array], *feeds = [NSMutableArray array];
    NSMutableArray *targets = [NSMutableArray array], *targetOperations = [NSMutableArray array];
    if (!decodeTensors(package[@"placeholders"], operations, placeholders) ||
        !decodeTensors(package[@"feeds"], operations, feeds) ||
        !decodeTensors(package[@"targets"], operations, targets) ||
        !decodeOperations(package[@"targetOperations"], operations, targetOperations))
        return NO;
    [graph _setPlaceholders:placeholders];
    @synchronized(self) {
        [_feedTensors release];
        _feedTensors = [feeds copy];
        [_targetTensors release];
        _targetTensors = [targets copy];
        _loadedFromPackage = YES;
        _options = [package[@"options"] isKindOfClass:[NSNumber class]]
                       ? (MPSGraphOptions)[package[@"options"] unsignedLongLongValue]
                       : MPSGraphOptionsDefault;
    }
    [self _setGraph:graph targetOperations:targetOperations];
    *error = nil;
    return YES;
}

@end

@implementation MPSGraph (MPSGraphPackage)

- (NSArray<MPSGraphOperation *> *)_allOperations
{
    @synchronized(self) {
        return [NSArray arrayWithArray:_operations ?: @[]];
    }
}

- (void)_setPlaceholders:(NSArray<MPSGraphTensor *> *)tensors
{
    @synchronized(self) {
        [_placeholderTensors setArray:tensors];
    }
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
