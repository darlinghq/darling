// CFLAGS: -framework CoreFoundation -framework CoreMedia
// Value of kFigFormatDescriptionExtension_BitsPerComponent and NULL behavior of
// FigVideoFormatDescriptionContainsAlphaChannel observed via clean-room black-box
// probe (in6-probe7-20261226) on macOS 26. Non-NULL extension lookup is inferred.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <dlfcn.h>
#include <stdio.h>

static int check_cond(const char *label, int ok)
{
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", label);
        return 1;
    }
    return 0;
}

static CMVideoFormatDescriptionRef make_video_desc(CFTypeRef alphaVal)
{
    CFDictionaryRef ext = NULL;
    if (alphaVal != NULL) {
        const void *keys[] = { kCMFormatDescriptionExtension_ContainsAlphaChannel };
        const void *vals[] = { alphaVal };
        ext = CFDictionaryCreate(kCFAllocatorDefault, keys, vals, 1,
                                 &kCFTypeDictionaryKeyCallBacks,
                                 &kCFTypeDictionaryValueCallBacks);
    }
    CMVideoFormatDescriptionRef desc = NULL;
    OSStatus st = CMVideoFormatDescriptionCreate(kCFAllocatorDefault,
                                                 kCMVideoCodecType_H264,
                                                 64, 64, ext, &desc);
    if (ext != NULL)
        CFRelease(ext);
    return st == noErr ? desc : NULL;
}

int main(void)
{
    int fails = 0;

    const CFStringRef *bits_key = dlsym(RTLD_DEFAULT, "kFigFormatDescriptionExtension_BitsPerComponent");
    Boolean (*contains_alpha)(CMFormatDescriptionRef) =
        dlsym(RTLD_DEFAULT, "FigVideoFormatDescriptionContainsAlphaChannel");

    fails += check_cond("dlsym kFigFormatDescriptionExtension_BitsPerComponent",
                        bits_key != NULL && *bits_key != NULL);
    if (bits_key != NULL && *bits_key != NULL) {
        fails += check_cond("kFigFormatDescriptionExtension_BitsPerComponent is CFString",
                            CFGetTypeID(*bits_key) == CFStringGetTypeID());
        fails += check_cond("kFigFormatDescriptionExtension_BitsPerComponent == BitsPerComponent",
                            CFEqual(*bits_key, CFSTR("BitsPerComponent")));
    }

    fails += check_cond("dlsym FigVideoFormatDescriptionContainsAlphaChannel",
                        contains_alpha != NULL);
    if (contains_alpha == NULL)
        return 1;

    fails += check_cond("FigVideoFormatDescriptionContainsAlphaChannel(NULL) == false",
                        !contains_alpha(NULL));

    CMVideoFormatDescriptionRef v_none = make_video_desc(NULL);
    fails += check_cond("create video desc (no ext)", v_none != NULL);
    if (v_none != NULL) {
        fails += check_cond("video desc without ext -> false", !contains_alpha(v_none));
        CFRelease(v_none);
    }

    CMVideoFormatDescriptionRef v_true = make_video_desc(kCFBooleanTrue);
    fails += check_cond("create video desc (true)", v_true != NULL);
    if (v_true != NULL) {
        fails += check_cond("video desc with true -> true", contains_alpha(v_true));
        CFRelease(v_true);
    }

    CMVideoFormatDescriptionRef v_false = make_video_desc(kCFBooleanFalse);
    fails += check_cond("create video desc (false)", v_false != NULL);
    if (v_false != NULL) {
        fails += check_cond("video desc with false -> false", !contains_alpha(v_false));
        CFRelease(v_false);
    }

    CMVideoFormatDescriptionRef v_str = make_video_desc(CFSTR("yes"));
    fails += check_cond("create video desc (non-bool)", v_str != NULL);
    if (v_str != NULL) {
        fails += check_cond("video desc with non-bool -> false", !contains_alpha(v_str));
        CFRelease(v_str);
    }

    AudioStreamBasicDescription asbd = {
        44100.0, kAudioFormatLinearPCM,
        kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked,
        8, 1, 8, 2, 32, 0
    };
    const void *keys[] = { kCMFormatDescriptionExtension_ContainsAlphaChannel };
    const void *vals[] = { kCFBooleanTrue };
    CFDictionaryRef aext = CFDictionaryCreate(kCFAllocatorDefault, keys, vals, 1,
                                              &kCFTypeDictionaryKeyCallBacks,
                                              &kCFTypeDictionaryValueCallBacks);
    CMAudioFormatDescriptionRef a_true = NULL;
    OSStatus ast = CMAudioFormatDescriptionCreate(kCFAllocatorDefault, &asbd,
                                                    0, NULL, 0, NULL, aext, &a_true);
    if (aext != NULL)
        CFRelease(aext);
    fails += check_cond("create audio desc (true)", ast == noErr && a_true != NULL);
    if (a_true != NULL) {
        fails += check_cond("audio desc with true -> false", !contains_alpha(a_true));
        CFRelease(a_true);
    }

    if (fails)
        return 1;
    printf("PASS: coremedia-fig-video-alpha\n");
    return 0;
}
