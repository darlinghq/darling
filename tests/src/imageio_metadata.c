// Clean-room unit test for CGImageMetadata dictionary-backed entry points.
// Build: clang -framework CoreFoundation -framework ImageIO tests/src/imageio_metadata.c -o /tmp/imageio_metadata
#include <CoreFoundation/CoreFoundation.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>

static int failures;

static void check(int cond, const char *msg) {
    if (!cond) {
        printf("FAIL: %s\n", msg);
        failures++;
    }
}

static void check_cfstring(CFStringRef actual, const char *expected, const char *msg) {
    if (!actual || CFGetTypeID(actual) != CFStringGetTypeID()) {
        printf("FAIL: %s (NULL or not CFString)\n", msg);
        failures++;
        return;
    }
    CFStringRef exp = CFStringCreateWithCString(kCFAllocatorDefault, expected, kCFStringEncodingUTF8);
    if (!exp || !CFEqual(actual, exp)) {
        printf("FAIL: %s (unexpected string value)\n", msg);
        failures++;
    }
    if (exp)
        CFRelease(exp);
}

int main(void) {
    CGMutableImageMetadataRef meta = CGImageMetadataCreateMutable();
    check(meta != NULL, "CGImageMetadataCreateMutable returned NULL");
    if (!meta)
        return 1;

    // Defensive checks: NULL metadata, NULL path, non-NULL parent, NULL/kCFNull value.
    CGMutableImageMetadataRef nullMeta = NULL;
    CFStringRef nullPath = NULL;
    CGImageMetadataTagRef nullTagArg = NULL;
    CFTypeRef nullValArg = NULL;
    check(!CGImageMetadataSetValueWithPath(nullMeta, NULL, CFSTR("exif:UserComment"), CFSTR("x")),
          "SetValueWithPath accepted NULL metadata");
    check(!CGImageMetadataSetValueWithPath(meta, NULL, nullPath, CFSTR("x")),
          "SetValueWithPath accepted NULL path");
    check(!CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:UserComment"), nullValArg),
          "SetValueWithPath accepted NULL value");
    check(!CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:UserComment"), kCFNull),
          "SetValueWithPath accepted kCFNull value");

    CGImageMetadataTagRef parent = CGImageMetadataTagCreate(
        kCGImageMetadataNamespaceExif, kCGImageMetadataPrefixExif, CFSTR("Parent"), 0, CFSTR("p"));
    check(parent != NULL, "TagCreate for parent returned NULL");
    check(!CGImageMetadataSetValueWithPath(meta, parent, CFSTR("exif:Child"), CFSTR("x")),
          "SetValueWithPath accepted non-NULL parent");
    check(!CGImageMetadataSetTagWithPath(meta, parent, CFSTR("exif:Child"), parent),
          "SetTagWithPath accepted non-NULL parent");
    check(CGImageMetadataCopyTagWithPath(nullMeta, NULL, CFSTR("exif:UserComment")) == NULL,
          "CopyTagWithPath accepted NULL metadata");
    check(CGImageMetadataCopyTagWithPath(meta, NULL, nullPath) == NULL,
          "CopyTagWithPath accepted NULL path");
    check(CGImageMetadataCopyTagWithPath(meta, parent, CFSTR("exif:UserComment")) == NULL,
          "CopyTagWithPath accepted non-NULL parent");
    if (parent)
        CFRelease(parent);

    // Reject immutable CFDictionary not created by CGImageMetadataCreateMutable.
    const void *dictKeys[1] = { CFSTR("exif:Fake") };
    const void *dictVals[1] = { CFSTR("bad") };
    CFDictionaryRef immDict = CFDictionaryCreate(
        kCFAllocatorDefault, dictKeys, dictVals, 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    check(immDict != NULL, "CFDictionaryCreate returned NULL");
    if (immDict) {
        check(!CGImageMetadataSetValueWithPath((CGMutableImageMetadataRef)immDict, NULL, CFSTR("exif:X"), CFSTR("y")),
              "SetValueWithPath accepted immutable CFDictionary");
        check(!CGImageMetadataSetTagWithPath((CGMutableImageMetadataRef)immDict, NULL, CFSTR("exif:X"), (CGImageMetadataTagRef)CFSTR("y")),
              "SetTagWithPath accepted immutable CFDictionary");
        check(CGImageMetadataCopyTagWithPath((CGImageMetadataRef)immDict, NULL, CFSTR("exif:Fake")) == NULL,
              "CopyTagWithPath accepted foreign CFDictionary");
        CFRelease(immDict);
    }

    // String value round-trip + overwrite + NULL leaves existing tag intact.
    check(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:UserComment"), CFSTR("hello")),
          "SetValueWithPath failed for CFString");
    check(!CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:UserComment"), nullValArg),
          "SetValueWithPath with NULL value should fail on existing path");
    CGImageMetadataTagRef tag = CGImageMetadataCopyTagWithPath(meta, NULL, CFSTR("exif:UserComment"));
    check(tag != NULL, "CopyTagWithPath returned NULL for string");
    if (tag) {
        CFTypeRef val = CGImageMetadataTagCopyValue(tag);
        check_cfstring((CFStringRef)val, "hello", "TagCopyValue string mismatch");
        if (val)
            CFRelease(val);
        CFRelease(tag);
    }
    CFStringRef s = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:UserComment"));
    check_cfstring(s, "hello", "CopyStringValueWithPath string mismatch");
    if (s)
        CFRelease(s);

    check(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:UserComment"), CFSTR("updated")),
          "SetValueWithPath failed to overwrite existing path");
    s = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:UserComment"));
    check_cfstring(s, "updated", "CopyStringValueWithPath overwrite mismatch");
    if (s)
        CFRelease(s);

    // CFMutableStringRef key and value isolation.
    CFMutableStringRef mutKey = CFStringCreateMutableCopy(kCFAllocatorDefault, 0, CFSTR("dc:title"));
    CFMutableStringRef mutVal = CFStringCreateMutableCopy(kCFAllocatorDefault, 0, CFSTR("orig"));
    if (mutKey && mutVal) {
        check(CGImageMetadataSetValueWithPath(meta, NULL, mutKey, mutVal),
              "SetValueWithPath failed for mutable key/value");
        CFStringAppend(mutKey, CFSTR("_mutated"));
        CFStringAppend(mutVal, CFSTR("_mutated"));
        CFStringRef iso = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("dc:title"));
        check_cfstring(iso, "orig", "mutable key/value corrupted stored metadata");
        if (iso)
            CFRelease(iso);
    }
    if (mutKey)
        CFRelease(mutKey);
    if (mutVal)
        CFRelease(mutVal);

    // Number value round-trip (int, negative int64, double).
    int n = 42;
    CFNumberRef num = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &n);
    if (num) {
        check(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:ISOSpeed"), num),
              "SetValueWithPath failed for int CFNumber");
        CFStringRef ns = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:ISOSpeed"));
        check_cfstring(ns, "42", "CopyStringValueWithPath int mismatch");
        if (ns)
            CFRelease(ns);
        CFRelease(num);
    }

    long long neg = -123456789012LL;
    CFNumberRef negNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberLongLongType, &neg);
    if (negNum) {
        check(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:Neg"), negNum),
              "SetValueWithPath failed for int64 CFNumber");
        CFStringRef ns = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:Neg"));
        check_cfstring(ns, "-123456789012", "CopyStringValueWithPath int64 mismatch");
        if (ns)
            CFRelease(ns);
        CFRelease(negNum);
    }

    double dbl = 37.7749295;
    CFNumberRef dblNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &dbl);
    if (dblNum) {
        check(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:FNumber"), dblNum),
              "SetValueWithPath failed for double CFNumber");
        CFStringRef ns = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:FNumber"));
        check_cfstring(ns, "37.7749295", "CopyStringValueWithPath double mismatch");
        if (ns)
            CFRelease(ns);
        CFRelease(dblNum);
    }

    // Boolean value round-trip.
    check(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:Flash"), kCFBooleanTrue),
          "SetValueWithPath failed for kCFBooleanTrue");
    CFStringRef bs = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:Flash"));
    check_cfstring(bs, "true", "CopyStringValueWithPath true mismatch");
    if (bs)
        CFRelease(bs);

    check(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:Flash"), kCFBooleanFalse),
          "SetValueWithPath failed for kCFBooleanFalse");
    bs = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:Flash"));
    check_cfstring(bs, "false", "CopyStringValueWithPath false mismatch");
    if (bs)
        CFRelease(bs);

    // Non-scalar values (CFArray): CopyTagWithPath succeeds, CopyStringValueWithPath returns NULL.
    const void *arrVals[1] = { CFSTR("item") };
    CFArrayRef arr = CFArrayCreate(kCFAllocatorDefault, arrVals, 1, &kCFTypeArrayCallBacks);
    if (arr) {
        check(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("dc:subject"), arr),
              "SetValueWithPath failed for CFArray");
        CGImageMetadataTagRef gotArr = CGImageMetadataCopyTagWithPath(meta, NULL, CFSTR("dc:subject"));
        check(gotArr != NULL, "CopyTagWithPath returned NULL for CFArray");
        if (gotArr) {
            CFTypeRef v = CGImageMetadataTagCopyValue(gotArr);
            check(v != NULL && CFGetTypeID(v) == CFArrayGetTypeID(), "TagCopyValue(CFArray) mismatch");
            if (v)
                CFRelease(v);
            CFRelease(gotArr);
        }
        check(CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("dc:subject")) == NULL,
              "CopyStringValueWithPath(CFArray) should be NULL");
        CFRelease(arr);
    }

    // Missing path and non-CFString path.
    check(CGImageMetadataCopyTagWithPath(meta, NULL, CFSTR("exif:Missing")) == NULL,
          "CopyTagWithPath returned non-NULL for missing path");
    check(CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:Missing")) == NULL,
          "CopyStringValueWithPath returned non-NULL for missing path");
    check(!CGImageMetadataSetValueWithPath(meta, NULL, (CFStringRef)kCFBooleanTrue, CFSTR("bad")),
          "SetValueWithPath accepted non-CFString path");
    check(CGImageMetadataCopyTagWithPath(meta, NULL, (CFStringRef)kCFBooleanTrue) == NULL,
          "CopyTagWithPath accepted non-CFString path");

    // TagCreate with NULL value -> CopyTagWithPath non-NULL, TagCopyValue/CopyStringValueWithPath NULL.
    CGImageMetadataTagRef nullTag = CGImageMetadataTagCreate(
        kCGImageMetadataNamespaceExif, kCGImageMetadataPrefixExif, CFSTR("Empty"), 0, NULL);
    check(nullTag != NULL, "TagCreate(NULL) returned NULL");
    if (nullTag) {
        check(CGImageMetadataTagCopyValue(nullTag) == NULL, "TagCopyValue(nullTag) should be NULL");
        check(CGImageMetadataSetTagWithPath(meta, NULL, CFSTR("exif:Empty"), nullTag),
              "SetTagWithPath failed for nullTag");
        CGImageMetadataTagRef gotEmpty = CGImageMetadataCopyTagWithPath(meta, NULL, CFSTR("exif:Empty"));
        check(gotEmpty != NULL, "CopyTagWithPath(nullTag) should be non-NULL");
        if (gotEmpty) {
            check(CGImageMetadataTagCopyValue(gotEmpty) == NULL, "TagCopyValue(gotEmpty) should be NULL");
            CFRelease(gotEmpty);
        }
        check(CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:Empty")) == NULL,
              "CopyStringValueWithPath(nullTag) should be NULL");
        CFRelease(nullTag);
    }

    // TagCreate with value -> SetTagWithPath -> CopyTagWithPath -> TagCopyValue.
    CGImageMetadataTagRef valTag = CGImageMetadataTagCreate(
        kCGImageMetadataNamespaceExif, kCGImageMetadataPrefixExif, CFSTR("Author"), 0, CFSTR("tester"));
    check(valTag != NULL, "TagCreate(value) returned NULL");
    if (valTag) {
        check(CGImageMetadataSetTagWithPath(meta, NULL, CFSTR("exif:Author"), valTag),
              "SetTagWithPath failed for valTag");
        CGImageMetadataTagRef got = CGImageMetadataCopyTagWithPath(meta, NULL, CFSTR("exif:Author"));
        check(got != NULL, "CopyTagWithPath returned NULL for valTag");
        if (got) {
            CFTypeRef v = CGImageMetadataTagCopyValue(got);
            check_cfstring((CFStringRef)v, "tester", "TagCopyValue(valTag) mismatch");
            if (v)
                CFRelease(v);
            CFRelease(got);
        }
        CFRelease(valTag);
    }

    check(CGImageMetadataTagCopyValue(nullTagArg) == NULL, "TagCopyValue(NULL) should be NULL");
    CFRelease(meta);

    if (failures == 0)
        printf("PASS: imageio_metadata\n");
    return failures != 0;
}
