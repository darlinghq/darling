// CFLAGS: -framework Foundation -framework CoreImage
//
// The name and the enabled flag of a filter, and copies of filters. NSCopying and both properties are in the
// public headers; the initial values, the keys in an archive and what a copy shares were observed on macOS
// 26.7.3. tests/src/coreimage_filter_coding.m covers the coding of the input parameters.
#import <CoreImage/CoreImage.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            printf("FAIL line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

static CIFilter *archived(CIFilter *filter, NSDictionary **object)
{
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject: filter];
    NSDictionary *archive = [NSPropertyListSerialization propertyListWithData: data options: 0 format: NULL error: NULL];
    *object = [[archive objectForKey: @"$objects"] objectAtIndex: 1];
    return [NSKeyedUnarchiver unarchiveObjectWithData: data];
}

int main(void)
{
    @autoreleasepool {
        CHECK([CIFilter conformsToProtocol: @protocol(NSCopying)]);
        CIFilter *filter = [CIFilter filterWithName: @"CIExposureAdjust"];
        if (![filter respondsToSelector: @selector(copyWithZone:)] || ![filter respondsToSelector: @selector(setName:)]
                || ![filter respondsToSelector: @selector(setEnabled:)]) {
            printf("FAIL a filter has no copy, name or enabled\n");
            return 1;
        }
        CHECK([filter.name isEqual: @"CIExposureAdjust"]);
        CHECK(filter.enabled);

        NSDictionary *object;
        CIFilter *decoded = archived(filter, &object);
        CHECK([object objectForKey: @"CIName"] == nil && [object objectForKey: @"CIEnabled"] == nil);
        CHECK([decoded.name isEqual: @"CIExposureAdjust"] && decoded.enabled);

        NSMutableString *name = [NSMutableString stringWithString: @"light"];
        filter.name = name;
        [name appendString: @"er"];
        CHECK([filter.name isEqual: @"light"]);
        filter.enabled = NO;
        CHECK(!filter.enabled);
        CHECK([[filter valueForKey: @"enabled"] isEqual: @NO] && [[filter valueForKey: @"name"] isEqual: @"light"]);

        CIImage *image = [CIImage imageWithColor: [CIColor colorWithRed: 1 green: 0 blue: 0]];
        [filter setValue: image forKey: @"inputImage"];
        [filter setValue: @2 forKey: @"inputEV"];
        CIFilter *copy = [[filter copy] autorelease];
        CHECK(copy != filter && [copy class] == [filter class]);
        CHECK([copy.name isEqual: @"light"] && !copy.enabled);
        CHECK([copy valueForKey: @"inputImage"] == image);
        CHECK([[copy valueForKey: @"inputEV"] isEqual: @2]);
        [copy setValue: @3 forKey: @"inputEV"];
        copy.name = @"other";
        copy.enabled = YES;
        CHECK([[filter valueForKey: @"inputEV"] isEqual: @2] && [filter.name isEqual: @"light"] && !filter.enabled);

        [filter setValue: nil forKey: @"inputImage"];
        decoded = archived(filter, &object);
        CHECK([object objectForKey: @"CIName"] != nil && [[object objectForKey: @"CIEnabled"] isEqual: @NO]);
        CHECK([decoded.name isEqual: @"light"] && !decoded.enabled && [[decoded valueForKey: @"inputEV"] isEqual: @2]);

        // The defaults are those of the input parameters only.
        [filter setDefaults];
        CHECK([filter.name isEqual: @"light"] && !filter.enabled);

        // The quirk: without a name of its own a filter has that of its class.
        filter.name = nil;
        CHECK([filter.name isEqual: @"CIExposureAdjust"]);
        CHECK([[[[filter copy] autorelease] name] isEqual: @"CIExposureAdjust"]);
    }
    if (failures == 0) {
        printf("PASS\n");
    }
    return failures != 0;
}
