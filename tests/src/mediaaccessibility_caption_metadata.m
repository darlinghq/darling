// MAImageCaptioningSetCaptionIntoMetadata is private: the expectations were observed by
// calling it on macOS 26.
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <MediaAccessibility/MediaAccessibility.h>
#include <dlfcn.h>
#include <stdio.h>

typedef bool (*SetCaption)(CGMutableImageMetadataRef, CFStringRef, CFErrorRef *);
static int failures;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

static NSString *captionOf(CGImageMetadataRef metadata) {
    CFStringRef path = MAImageCaptioningCopyMetadataTagPath();
    NSString *caption = (NSString *)CGImageMetadataCopyStringValueWithPath(metadata, NULL, path);
    CFRelease(path);
    return [caption autorelease];
}

int main(void) {
    SetCaption set = (SetCaption)dlsym(RTLD_DEFAULT, "MAImageCaptioningSetCaptionIntoMetadata");
    if (set == NULL) {
        fprintf(stderr, "missing\n");
        return 1;
    }
    @autoreleasepool {
        CGMutableImageMetadataRef metadata = CGImageMetadataCreateMutable();
        CFErrorRef error = NULL;
        CHECK(set(metadata, CFSTR("a caption"), &error));
        CHECK(error == NULL);
        CHECK([captionOf(metadata) isEqualToString:@"a caption"]);
        // The caption is written out with the metadata and read back.
        CFDataRef data = CGImageMetadataCreateXMPData(metadata, NULL);
        CHECK(data != NULL);
        CGImageMetadataRef read = data != NULL ? CGImageMetadataCreateFromXMPData(data) : NULL;
        CHECK(read != NULL && [captionOf(read) isEqualToString:@"a caption"]);
        if (read != NULL)
            CFRelease(read);
        if (data != NULL)
            CFRelease(data);
        CHECK(set(metadata, CFSTR("another"), NULL));
        CHECK([captionOf(metadata) isEqualToString:@"another"]);
        CHECK(set(metadata, NULL, &error));
        CHECK(error == NULL);
        CHECK([captionOf(metadata) isEqualToString:@""]);
        CHECK(!set(NULL, CFSTR("a caption"), &error));
        CHECK(error != NULL);
        if (error != NULL)
            CFRelease(error);
        CHECK(!set(NULL, CFSTR("a caption"), NULL));
        CFRelease(metadata);
    }
    printf("mediaaccessibility_caption_metadata: %d failures\n", failures);
    return failures != 0;
}
