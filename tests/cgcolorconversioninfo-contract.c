// CFLAGS: -framework CoreGraphics -framework CoreFoundation
#include <CoreGraphics/CoreGraphics.h>
#include <assert.h>

int main(void) {
    CGColorSpaceRef source = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGColorSpaceRef destination = CGColorSpaceCreateWithName(kCGColorSpaceGenericGray);
    assert(source != NULL);
    assert(destination != NULL);
    CGColorConversionInfoRef namedConversion =
            CGColorConversionInfoCreate(source, destination);
    assert(namedConversion != NULL);
    CGColorConversionInfoRelease(namedConversion);

    CGColorSpaceRef deviceRGB = CGColorSpaceCreateDeviceRGB();
    CGColorSpaceRef deviceGray = CGColorSpaceCreateDeviceGray();
    assert(deviceRGB != NULL);
    assert(deviceGray != NULL);
    assert(CGColorConversionInfoCreate(deviceRGB, destination) == NULL);
    assert(CGColorConversionInfoCreate(source, deviceGray) == NULL);
    CGColorSpaceRelease(deviceRGB);
    CGColorSpaceRelease(deviceGray);

    CGColorConversionInfoRef conversion =
            CGColorConversionInfoCreateWithOptions(source, destination, NULL);
    assert(conversion != NULL);
    assert(CFGetTypeID((CFTypeRef)conversion) == CGColorConversionInfoGetTypeID());
    CGColorConversionInfoRelease(conversion);

    const void *keys[] = { kCGColorConversionBlackPointCompensation };
    const void *validValues[] = { kCFBooleanTrue };
    CFDictionaryRef options = CFDictionaryCreate(kCFAllocatorDefault, keys,
            validValues, 1, &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);
    conversion = CGColorConversionInfoCreateWithOptions(source, destination, options);
    assert(conversion != NULL);
    CGColorConversionInfoRelease(conversion);
    CFRelease(options);

    const void *invalidValues[] = { CFSTR("true") };
    options = CFDictionaryCreate(kCFAllocatorDefault, keys, invalidValues, 1,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    assert(CGColorConversionInfoCreateWithOptions(source, destination, options) == NULL);
    CFRelease(options);

    assert(CGColorConversionInfoCreateWithOptions(NULL, destination, NULL) == NULL);
    assert(CGColorConversionInfoCreateWithOptions(source, NULL, NULL) == NULL);

    CGColorSpaceRef pattern = CGColorSpaceCreatePattern(source);
    assert(pattern != NULL);
    assert(CGColorConversionInfoCreate(pattern, destination) == NULL);
    CGColorSpaceRelease(pattern);

    CGColorSpaceRelease(source);
    CGColorSpaceRelease(destination);
    return 0;
}
