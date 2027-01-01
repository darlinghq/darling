/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <CoreImage/CIFilter.h>
#import <CoreImage/CIFilterConstructor.h>
#import <CoreImage/CIColor.h>
#import <CoreImage/CIImage.h>
#import <CoreImage/CIVector.h>

#import <Foundation/NSString.h>
#import <objc/runtime.h>
#include <stdlib.h>
#include <string.h>
#import <darling-stub-forwarding.h>

NSString * const kCIInputAngleKey = @"inputAngle";
NSString * const kCIInputBackgroundImageKey = @"inputBackgroundImage";
NSString * const kCIInputBrightnessKey = @"inputBrightness";
NSString * const kCIInputColorKey = @"inputColor";
NSString * const kCIInputContrastKey = @"inputContrast";
NSString * const kCIInputEVKey = @"inputEV";
NSString * const kCIInputExtentKey = @"inputExtent";
NSString * const kCIInputImageKey = @"inputImage";
// The documentation gives no string value for this key. The value follows every other input key in
// this file ("input" plus the key name without the kCIInput prefix and Key suffix); macOS 26.7.3 and
// 10.14.4 report the same string (black-box observation). Test: tests/src/coreimage_input_intensity_key.m
NSString * const kCIInputIntensityKey = @"inputIntensity";
NSString * const kCIInputSaturationKey = @"inputSaturation";
NSString *const kCIInputRadiusKey = @"inputRadius";
// The strings are the names the public SDK headers document; they have not been compared with a Mac.
// Test: tests/src/coreimage_sdk_constants.m
NSString *const kCIInputScaleKey = @"inputScale";
NSString *const kCIInputAspectRatioKey = @"inputAspectRatio";
NSString *const kCIAttributeFilterCategories = @"CIAttributeFilterCategories";
NSString *const kCICategoryColorEffect = @"CICategoryColorEffect";
NSString *const kCICategoryInterlaced = @"CICategoryInterlaced";
NSString *const kCICategoryNonSquarePixels = @"CICategoryNonSquarePixels";
NSString *const kCICategoryStillImage = @"CICategoryStillImage";
NSString *const kCICategoryVideo = @"CICategoryVideo";
NSString * const kCIOutputImageKey = @"outputImage";
NSString * const kCIApplyOptionDefinition = @"definition";

NSString * const kCIAttributeClass = @"CIAttributeClass";
NSString * const kCIAttributeDefault = @"CIAttributeDefault";
NSString * const kCIAttributeDisplayName = @"CIAttributeDisplayName";
NSString * const kCIAttributeFilterDisplayName = @"CIAttributeFilterDisplayName";
NSString * const kCIAttributeFilterName = @"CIAttributeFilterName";
NSString * const kCIAttributeIdentity = @"CIAttributeIdentity";
NSString * const kCIAttributeMax = @"CIAttributeMax";
NSString * const kCIAttributeMin = @"CIAttributeMin";
NSString * const kCIAttributeSliderMin = @"CIAttributeSliderMin";
NSString * const kCIAttributeSliderMax = @"CIAttributeSliderMax";
NSString * const kCIAttributeType = @"CIAttributeType";

const CIFormat kCIFormatARGB8 = 265;
const CIFormat kCIFormatRGBA8 = 264;
const CIFormat kCIFormatBGRA8 = 266;
const CIFormat kCIFormatABGR8 = 267;
const CIFormat kCIFormatRGBAh = 2056;
const CIFormat kCIFormatRGBA16 = 1800;
const CIFormat kCIFormatRGBAf = 2312;

NSString * const kCIAttributeTypeAngle = @"CIAttributeTypeAngle";
NSString * const kCIAttributeTypeBoolean = @"CIAttributeTypeBoolean";
NSString * const kCIAttributeTypeDistance = @"CIAttributeTypeDistance";
NSString * const kCIAttributeTypeOffset = @"CIAttributeTypeOffset";
NSString * const kCIAttributeTypePosition = @"CIAttributeTypePosition";
NSString * const kCIAttributeTypePosition3 = @"CIAttributeTypePosition3";
NSString * const kCIAttributeTypeRectangle = @"CIAttributeTypeRectangle";
NSString * const kCIAttributeTypeScalar = @"CIAttributeTypeScalar";
NSString * const kCIAttributeTypeTime = @"CIAttributeTypeTime";

NSString * const kCICategoryCompositeOperation = @"CICategoryCompositeOperation";
NSString * const kCICategoryGenerator = @"CICategoryGenerator";
NSString * const kCICategoryGradient = @"CICategoryGradient";
NSString * const kCICategoryReduction = @"CICategoryReduction";
NSString * const kCICategoryTransition = @"CICategoryTransition";

// An input parameter of a filter is an object instance variable whose name starts with "input", the
// convention the documentation gives for CIFilter subclasses.
static BOOL isInputParameter(Ivar ivar)
{
    const char *name = ivar_getName(ivar);
    const char *type = ivar_getTypeEncoding(ivar);
    return name != NULL && strncmp(name, "input", 5) == 0 && type != NULL && type[0] == '@' && type[1] != '?';
}

@interface CIFilter (Private)
- (NSDictionary *) _classAttributes;
@end

@implementation CIFilter

// Source: https://developer.apple.com/documentation/coreimage/cifilter-swift.class (the class conforms
// to NSSecureCoding and "automatically manages input parameters when archiving, copying, and
// deallocating filters"; subclasses keep them in instance variables prefixed with "input").
+ (BOOL) supportsSecureCoding {
    return YES;
}

- (NSArray<NSString *> *) inputKeys {
    NSMutableArray<Class> *chain = [NSMutableArray array];
    for (Class cls = [self class]; cls != Nil && cls != [CIFilter class]; cls = class_getSuperclass(cls)) {
        [chain insertObject: cls atIndex: 0];
    }
    NSMutableArray<NSString *> *keys = [NSMutableArray array];
    for (Class cls in chain) {
        unsigned int count = 0;
        Ivar *ivars = class_copyIvarList(cls, &count);
        for (unsigned int i = 0; i < count; i++) {
            if (isInputParameter(ivars[i])) {
                [keys addObject: [NSString stringWithUTF8String: ivar_getName(ivars[i])]];
            }
        }
        free(ivars);
    }
    return keys;
}

// QUIRK: each input parameter that has a value is archived under its name with the prefix "CI_" (for example
// "CI_inputEV"); a parameter without a value is not stored. The archive layout is not documented. Evidence:
// black-box observation of a keyed archive of a CIExposureAdjust on macOS 26.7.3 and 10.14.4 (tier 2).
// Test: coreimage_filter_coding ("archive keys").
static NSString *archiveKey(NSString *parameter) {
    return [@"CI_" stringByAppendingString: parameter];
}

// The name in _priv[0] is nil, and the flag in _priv[1] NULL, until they are changed.
//
// QUIRK: a filter without a name of its own gives that of its class, also after its name was set to nil. Not
// documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: coreimage_filter_name_copy.
- (NSString *) name {
    @synchronized (self) {
        NSString *name = (NSString *) _priv[0];
        return name != nil ? [[name retain] autorelease] : NSStringFromClass([self class]);
    }
}

- (void) setName: (NSString *) name {
    name = [name copy];
    @synchronized (self) {
        [(NSString *) _priv[0] release];
        _priv[0] = name;
    }
}

- (BOOL) isEnabled {
    return _priv[1] == NULL;
}

- (void) setEnabled: (BOOL) enabled {
    _priv[1] = enabled ? NULL : self;
}

// The copy has the same objects as input parameters.
- (id) copyWithZone: (NSZone *) zone {
    CIFilter *copy = [[[self class] allocWithZone: zone] init];
    for (NSString *key in [self inputKeys]) {
        [copy setValue: [self valueForKey: key] forKey: key];
    }
    [copy setName: (NSString *) _priv[0]];
    [copy setEnabled: [self isEnabled]];
    return copy;
}

// As with the parameters, the keys "CIName" and "CIEnabled" are what macOS 26.7.3 writes, each only for a value
// that was changed.
- (void) encodeWithCoder: (NSCoder *) coder {
    for (NSString *key in [self inputKeys]) {
        id value = [self valueForKey: key];
        if (value != nil) {
            [coder encodeObject: value forKey: archiveKey(key)];
        }
    }
    if (_priv[0] != nil) {
        [coder encodeObject: (NSString *) _priv[0] forKey: @"CIName"];
    }
    if (![self isEnabled]) {
        [coder encodeBool: NO forKey: @"CIEnabled"];
    }
}

// Decoding applies no defaults, a parameter that is not in the archive stays without a value (as on macOS 10.14
// and 26: the default of a new filter is only applied by -setDefaults). The value classes are the ones the
// filter reference lists for parameters
// (https://developer.apple.com/library/archive/documentation/GraphicsImaging/Reference/CoreImageFilterReference/index.html);
// only a secure coder enforces them. A coder that is not keyed raises, as NSCoder does.
- (instancetype) initWithCoder: (NSCoder *) coder {
    if ((self = [super init])) {
        NSSet *valueClasses = [NSSet setWithObjects: [NSNumber class], [NSString class], [NSData class],
            [NSValue class], [NSAffineTransform class], [CIImage class], [CIVector class], [CIColor class], nil];
        for (NSString *key in [self inputKeys]) {
            id value = [coder decodeObjectOfClasses: valueClasses forKey: archiveKey(key)];
            if (value != nil) {
                [self setValue: value forKey: key];
            }
        }
        [self setName: [coder decodeObjectOfClass: [NSString class] forKey: @"CIName"]];
        if ([coder containsValueForKey: @"CIEnabled"]) {
            [self setEnabled: [coder decodeBoolForKey: @"CIEnabled"]];
        }
    }
    return self;
}

// Documented: the CIFilter implementation clears the input parameters, so subclasses must not release
// their input instance variables.
- (void) dealloc {
    for (NSString *key in [self inputKeys]) {
        [self setValue: nil forKey: key];
    }
    [(NSString *) _priv[0] release];
    [super dealloc];
}

// The constructors of the registered filters by name; used with the class locked.
static NSMutableDictionary<NSString *, id<CIFilterConstructor>> *constructors;
static NSMutableDictionary *registeredCategories;

// Source: https://developer.apple.com/documentation/coreimage/cifilter-swift.class/registername(_:constructor:classattributes:)
// and https://developer.apple.com/documentation/coreimage/cifilterconstructor
// A second registration of a name replaces the first (observed on macOS 26.7.3).
// GUESS: without a name or a constructor nothing is registered.
// Of the attributes only the categories are used, for the lists of filters; -attributes does not give them.
// Test: tests/src/coreimage_register_filter.m
+ (void) registerFilterName: (NSString *) name
                constructor: (id<CIFilterConstructor>) constructor
            classAttributes: (NSDictionary<NSString *, id> *) attributes {
    if (name == nil || constructor == nil) {
        return;
    }
    @synchronized ([CIFilter class]) {
        if (constructors == nil) {
            constructors = [NSMutableDictionary new];
        }
        [constructors setObject: constructor forKey: name];
        if (registeredCategories == nil) {
            registeredCategories = [NSMutableDictionary new];
        }
        NSArray *categories = [attributes objectForKey: kCIAttributeFilterCategories];
        [registeredCategories setObject: categories != nil ? categories : [NSArray array] forKey: name];
    }
}

+ (NSArray<NSString *> *) filterNamesInCategory: (NSString *) category {
    return [self filterNamesInCategories: category != nil ? [NSArray arrayWithObject: category] : nil];
}

// The filters are the classes of Core Image that give an output and describe themselves, and the registered ones.
// The order is that of macOS 26.7.3. Test: coreimage_filter_methods
+ (NSArray<NSString *> *) filterNamesInCategories: (NSArray<NSString *> *) categories {
    NSMutableDictionary<NSString *, NSArray *> *all = [NSMutableDictionary dictionary];
    IMP noOutput = class_getMethodImplementation([CIFilter class], @selector(outputImage));
    unsigned int count = 0;
    const char **names = objc_copyClassNamesForImage(class_getImageName([CIFilter class]), &count);
    for (unsigned int i = 0; i < count; i++) {
        Class filterClass = objc_getClass(names[i]);
        Class ancestor = filterClass;
        while (ancestor != Nil && ancestor != [CIFilter class]) {
            ancestor = class_getSuperclass(ancestor);
        }
        if (ancestor == Nil || filterClass == [CIFilter class]
            || class_getMethodImplementation(filterClass, @selector(outputImage)) == noOutput) {
            continue;
        }
        CIFilter *filter = [[filterClass alloc] init];
        NSArray *its = [[filter _classAttributes] objectForKey: kCIAttributeFilterCategories];
        if (its != nil) {
            [all setObject: its forKey: [NSString stringWithUTF8String: names[i]]];
        }
        [filter release];
    }
    free(names);
    @synchronized ([CIFilter class]) {
        [all addEntriesFromDictionary: registeredCategories];
    }
    NSMutableArray<NSString *> *result = [NSMutableArray array];
    for (NSString *name in [[all allKeys] sortedArrayUsingSelector: @selector(compare:)]) {
        BOOL inAll = YES;
        for (NSString *category in categories) {
            inAll = inAll && [[all objectForKey: name] containsObject: category];
        }
        if (inAll) {
            [result addObject: name];
        }
    }
    return result;
}

+ (CIFilter *) filterWithName: (NSString *) name {
    return [self filterWithName: name setDefaults: YES];
}

// Source: black-box observation on a real Mac, recorded in darlinghq/darling#3467 (CISepiaTone):
// setDefaults YES gives inputIntensity 1; NO gives a non-nil filter whose inputIntensity is nil;
// +filterWithName: behaves like YES; an unknown name gives nil.
// Test: tests/src/coreimage_filter_with_name_set_defaults.m
//
// QUIRK: a registered constructor comes before a class of the name, one of Core Image too, and its nil is the answer. Its
// filter gets the defaults. Not documented; black-box observation on macOS 26.7.3 through the public API (tier 2).
// Test: tests/src/coreimage_register_filter.m
+ (CIFilter *) filterWithName: (NSString *) name setDefaults: (BOOL) setDefaults {
    id<CIFilterConstructor> constructor;
    @synchronized ([CIFilter class]) {
        constructor = name != nil ? [[[constructors objectForKey: name] retain] autorelease] : nil;
    }
    CIFilter *filter;
    if (constructor != nil) {
        // Not called with the class locked: a constructor may ask for other filters.
        filter = [constructor filterWithName: name];
    } else {
        Class filterClass = NSClassFromString(name);
        if (filterClass == [CIFilter class] || ![filterClass isSubclassOfClass: [CIFilter class]]) {
            return nil;
        }
        filter = [[[filterClass alloc] init] autorelease];
    }
    if (setDefaults) {
        [filter setDefaults];
    }
    return filter;
}

// The defaults first, then the given values.
+ (CIFilter *) filterWithName: (NSString *) name withInputParameters: (NSDictionary *) parameters {
    CIFilter *filter = [self filterWithName: name];
    for (NSString *key in parameters) {
        [filter setValue: [parameters objectForKey: key] forKey: key];
    }
    return filter;
}

- (CIImage *) outputImage {
    return nil;
}

- (NSArray<NSString *> *) outputKeys {
    return [NSArray arrayWithObject: kCIOutputImageKey];
}

// What a filter class says about itself and its parameters; the name is filled in here.
- (NSDictionary<NSString *, id> *) attributes {
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithDictionary: [self _classAttributes]];
    [attributes setObject: NSStringFromClass([self class]) forKey: kCIAttributeFilterName];
    return attributes;
}

- (NSDictionary *) _classAttributes {
    return nil;
}

/* No attributes and no input parameters, so there are no defaults to restore. Apple
   documents this as setting the default value of every input parameter, which with no
   parameters already holds. */
- (void) setDefaults {
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
