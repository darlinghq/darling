// CFLAGS: -framework CoreFoundation -framework ImageIO
// Clean-room unit test for CGImageMetadata dictionary-backed entry points.
// Build: clang -framework CoreFoundation -framework ImageIO tests/src/imageio_metadata.c -o /tmp/imageio_metadata
#include <CoreFoundation/CoreFoundation.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>

static int failures;

static void expect_cond(int cond, const char *msg) {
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

static void set_value(CGMutableImageMetadataRef meta, CFStringRef path, CFStringRef value) {
    expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, path, value), "set before remove failed");
}

static void check_value(CGImageMetadataRef meta, CFStringRef path, const char *expected) {
    CFStringRef value = CGImageMetadataCopyStringValueWithPath(meta, NULL, path);
    check_cfstring(value, expected, expected);
    if (value)
        CFRelease(value);
}

static void set_string(CGMutableImageMetadataRef meta, CFStringRef path) {
    expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, path, CFSTR("v")), "set before remove failed");
}

static int has_tag(CGImageMetadataRef meta, CFStringRef path) {
    CGImageMetadataTagRef tag = CGImageMetadataCopyTagWithPath(meta, NULL, path);
    if (!tag)
        return 0;
    CFRelease(tag);
    return 1;
}

static void check_remove(void) {
    CGMutableImageMetadataRef meta = CGImageMetadataCreateMutable();
    CFStringRef nullPath = NULL;
    set_string(meta, CFSTR("exif:Flash.RedEyeMode"));
    set_string(meta, CFSTR("exif:Flash.Fired"));
    set_string(meta, CFSTR("exif:FlashEnergy"));
    set_string(meta, CFSTR("dc:title?xml:lang"));

    expect_cond(!CGImageMetadataRemoveTagWithPath(NULL, NULL, CFSTR("exif:FlashEnergy")), "removed from NULL");
    expect_cond(!CGImageMetadataRemoveTagWithPath(meta, NULL, nullPath), "removed a NULL path");
    expect_cond(!CGImageMetadataRemoveTagWithPath(meta, (CGImageMetadataTagRef)CFSTR("p"), CFSTR("exif:FlashEnergy")),
          "removed with a parent");
    expect_cond(!CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("exif:Missing")), "removed a missing tag");

    expect_cond(CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("exif:Flash.Fired")), "nested tag not removed");
    expect_cond(!has_tag(meta, CFSTR("exif:Flash.Fired")), "nested tag still there");
    expect_cond(has_tag(meta, CFSTR("exif:Flash.RedEyeMode")), "sibling field removed");
    expect_cond(CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("exif:Flash")), "structure not removed");
    expect_cond(!has_tag(meta, CFSTR("exif:Flash.RedEyeMode")), "field of the structure still there");
    expect_cond(has_tag(meta, CFSTR("exif:FlashEnergy")), "tag with a longer name removed");
    expect_cond(CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:title?xml:lang")), "qualifier not removed");
    expect_cond(CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("exif:FlashEnergy")), "tag not removed");
    expect_cond(!CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("exif:FlashEnergy")), "removed twice");

    const void *items[2] = { CFSTR("a"), CFSTR("b") };
    CFArrayRef array = CFArrayCreate(NULL, items, 2, &kCFTypeArrayCallBacks);
    CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("dc:subject"), array);
    CFRelease(array);
    expect_cond(!CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:subject[2]")), "removed past the end");
    expect_cond(!CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:subject[x]")), "removed a non-number");
    expect_cond(CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:subject[0]")), "element not removed");
    CFStringRef left = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("dc:subject[0]"));
    check_cfstring(left, "b", "wrong element removed");
    if (left)
        CFRelease(left);
    expect_cond(CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:subject")), "array not removed");
    expect_cond(!has_tag(meta, CFSTR("dc:subject")), "array still there");

    // Elements that are keys of their own move up, with what follows their index
    set_string(meta, CFSTR("dc:creator"));
    set_value(meta, CFSTR("dc:subject[0]"), CFSTR("zero"));
    set_value(meta, CFSTR("dc:subject[1]"), CFSTR("one"));
    set_value(meta, CFSTR("dc:subject[2]"), CFSTR("two"));
    set_value(meta, CFSTR("dc:subject[2].field"), CFSTR("field of two"));
    set_value(meta, CFSTR("dc:subject[10]?xml:lang"), CFSTR("language of ten"));
    set_value(meta, CFSTR("dc:subject[01]"), CFSTR("not an index"));
    expect_cond(!CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:subject[7]")), "removed a missing element");
    expect_cond(has_tag(meta, CFSTR("dc:subject[10]?xml:lang")), "renumbered without a removal");
    expect_cond(CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:subject[0]")), "element key not removed");
    check_value(meta, CFSTR("dc:subject[0]"), "one");
    check_value(meta, CFSTR("dc:subject[1]"), "two");
    check_value(meta, CFSTR("dc:subject[1].field"), "field of two");
    check_value(meta, CFSTR("dc:subject[9]?xml:lang"), "language of ten");
    check_value(meta, CFSTR("dc:subject[01]"), "not an index");
    expect_cond(!has_tag(meta, CFSTR("dc:subject[2]")) && !has_tag(meta, CFSTR("dc:subject[2].field")) &&
          !has_tag(meta, CFSTR("dc:subject[10]?xml:lang")), "old key left");
    // "[01]" is a key like any other: removing it moves nothing
    expect_cond(CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:subject[01]")), "\"[01]\" not removed");
    check_value(meta, CFSTR("dc:subject[1]"), "two");

    // Removing from a copy leaves the original
    const void *two[2] = { CFSTR("a"), CFSTR("b") };
    CFArrayRef pair = CFArrayCreate(NULL, two, 2, &kCFTypeArrayCallBacks);
    CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("dc:type"), pair);
    CFRelease(pair);
    CGMutableImageMetadataRef copy = CGImageMetadataCreateMutableCopy(meta);
    expect_cond(CGImageMetadataRemoveTagWithPath(copy, NULL, CFSTR("dc:creator")), "not removed from the copy");
    expect_cond(CGImageMetadataRemoveTagWithPath(copy, NULL, CFSTR("dc:type[0]")), "element not removed from the copy");
    expect_cond(has_tag(meta, CFSTR("dc:creator")), "tag removed from the original");
    CFStringRef first = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("dc:type[0]"));
    check_cfstring(first, "a", "array of the original changed");
    if (first)
        CFRelease(first);
    CFRelease(copy);

    // A tag takes its qualifier with it
    set_string(meta, CFSTR("dc:title"));
    set_string(meta, CFSTR("dc:title?xml:lang"));
    expect_cond(CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:title")), "title not removed");
    expect_cond(!has_tag(meta, CFSTR("dc:title?xml:lang")), "qualifier left");

    // An emptied array stays, and the packet can still be made
    expect_cond(CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:type[1]")) &&
          CGImageMetadataRemoveTagWithPath(meta, NULL, CFSTR("dc:type[0]")), "array not emptied");
    expect_cond(has_tag(meta, CFSTR("dc:type")), "emptied array gone");
    CFDataRef xmp = CGImageMetadataCreateXMPData(meta, NULL);
    expect_cond(xmp != NULL, "no XMP data with an empty array");
    if (xmp)
        CFRelease(xmp);
    CFRelease(meta);
}

int main(void) {
    check_remove();
    CGMutableImageMetadataRef meta = CGImageMetadataCreateMutable();
    expect_cond(meta != NULL, "CGImageMetadataCreateMutable returned NULL");
    if (!meta)
        return 1;

    // Defensive checks: NULL metadata, NULL path, non-NULL parent, NULL/kCFNull value.
    CGMutableImageMetadataRef nullMeta = NULL;
    CFStringRef nullPath = NULL;
    CGImageMetadataTagRef nullTagArg = NULL;
    CFTypeRef nullValArg = NULL;
    expect_cond(!CGImageMetadataSetValueWithPath(nullMeta, NULL, CFSTR("exif:UserComment"), CFSTR("x")),
          "SetValueWithPath accepted NULL metadata");
    expect_cond(!CGImageMetadataSetValueWithPath(meta, NULL, nullPath, CFSTR("x")),
          "SetValueWithPath accepted NULL path");
    expect_cond(!CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:UserComment"), nullValArg),
          "SetValueWithPath accepted NULL value");
    expect_cond(!CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:UserComment"), kCFNull),
          "SetValueWithPath accepted kCFNull value");

    CGImageMetadataTagRef parent = CGImageMetadataTagCreate(
        kCGImageMetadataNamespaceExif, kCGImageMetadataPrefixExif, CFSTR("Parent"), 0, CFSTR("p"));
    expect_cond(parent != NULL, "TagCreate for parent returned NULL");
    expect_cond(!CGImageMetadataSetValueWithPath(meta, parent, CFSTR("exif:Child"), CFSTR("x")),
          "SetValueWithPath accepted non-NULL parent");
    expect_cond(!CGImageMetadataSetTagWithPath(meta, parent, CFSTR("exif:Child"), parent),
          "SetTagWithPath accepted non-NULL parent");
    expect_cond(CGImageMetadataCopyTagWithPath(nullMeta, NULL, CFSTR("exif:UserComment")) == NULL,
          "CopyTagWithPath accepted NULL metadata");
    expect_cond(CGImageMetadataCopyTagWithPath(meta, NULL, nullPath) == NULL,
          "CopyTagWithPath accepted NULL path");
    expect_cond(CGImageMetadataCopyTagWithPath(meta, parent, CFSTR("exif:UserComment")) == NULL,
          "CopyTagWithPath accepted non-NULL parent");
    if (parent)
        CFRelease(parent);

    // Reject immutable CFDictionary not created by CGImageMetadataCreateMutable.
    const void *dictKeys[1] = { CFSTR("exif:Fake") };
    const void *dictVals[1] = { CFSTR("bad") };
    CFDictionaryRef immDict = CFDictionaryCreate(
        kCFAllocatorDefault, dictKeys, dictVals, 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    expect_cond(immDict != NULL, "CFDictionaryCreate returned NULL");
    if (immDict) {
        expect_cond(!CGImageMetadataSetValueWithPath((CGMutableImageMetadataRef)immDict, NULL, CFSTR("exif:X"), CFSTR("y")),
              "SetValueWithPath accepted immutable CFDictionary");
        expect_cond(!CGImageMetadataSetTagWithPath((CGMutableImageMetadataRef)immDict, NULL, CFSTR("exif:X"), (CGImageMetadataTagRef)CFSTR("y")),
              "SetTagWithPath accepted immutable CFDictionary");
        expect_cond(CGImageMetadataCopyTagWithPath((CGImageMetadataRef)immDict, NULL, CFSTR("exif:Fake")) == NULL,
              "CopyTagWithPath accepted foreign CFDictionary");
        CFRelease(immDict);
    }

    // String value round-trip + overwrite + NULL leaves existing tag intact.
    expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:UserComment"), CFSTR("hello")),
          "SetValueWithPath failed for CFString");
    expect_cond(!CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:UserComment"), nullValArg),
          "SetValueWithPath with NULL value should fail on existing path");
    CGImageMetadataTagRef tag = CGImageMetadataCopyTagWithPath(meta, NULL, CFSTR("exif:UserComment"));
    expect_cond(tag != NULL, "CopyTagWithPath returned NULL for string");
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

    expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:UserComment"), CFSTR("updated")),
          "SetValueWithPath failed to overwrite existing path");
    s = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:UserComment"));
    check_cfstring(s, "updated", "CopyStringValueWithPath overwrite mismatch");
    if (s)
        CFRelease(s);

    // CFMutableStringRef key and value isolation.
    CFMutableStringRef mutKey = CFStringCreateMutableCopy(kCFAllocatorDefault, 0, CFSTR("dc:title"));
    CFMutableStringRef mutVal = CFStringCreateMutableCopy(kCFAllocatorDefault, 0, CFSTR("orig"));
    if (mutKey && mutVal) {
        expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, mutKey, mutVal),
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
        expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:ISOSpeed"), num),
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
        expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:Neg"), negNum),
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
        expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:FNumber"), dblNum),
              "SetValueWithPath failed for double CFNumber");
        CFStringRef ns = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:FNumber"));
        check_cfstring(ns, "37.7749295", "CopyStringValueWithPath double mismatch");
        if (ns)
            CFRelease(ns);
        CFRelease(dblNum);
    }

    // Boolean value round-trip.
    expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:Flash"), kCFBooleanTrue),
          "SetValueWithPath failed for kCFBooleanTrue");
    CFStringRef bs = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:Flash"));
    check_cfstring(bs, "true", "CopyStringValueWithPath true mismatch");
    if (bs)
        CFRelease(bs);

    expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("exif:Flash"), kCFBooleanFalse),
          "SetValueWithPath failed for kCFBooleanFalse");
    bs = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:Flash"));
    check_cfstring(bs, "false", "CopyStringValueWithPath false mismatch");
    if (bs)
        CFRelease(bs);

    // Non-scalar values (CFArray): CopyTagWithPath succeeds, CopyStringValueWithPath gives the first element.
    const void *arrVals[1] = { CFSTR("item") };
    CFArrayRef arr = CFArrayCreate(kCFAllocatorDefault, arrVals, 1, &kCFTypeArrayCallBacks);
    if (arr) {
        expect_cond(CGImageMetadataSetValueWithPath(meta, NULL, CFSTR("dc:subject"), arr),
              "SetValueWithPath failed for CFArray");
        CGImageMetadataTagRef gotArr = CGImageMetadataCopyTagWithPath(meta, NULL, CFSTR("dc:subject"));
        expect_cond(gotArr != NULL, "CopyTagWithPath returned NULL for CFArray");
        if (gotArr) {
            CFTypeRef v = CGImageMetadataTagCopyValue(gotArr);
            expect_cond(v != NULL && CFGetTypeID(v) == CFArrayGetTypeID(), "TagCopyValue(CFArray) mismatch");
            if (v)
                CFRelease(v);
            CFRelease(gotArr);
        }
        CFStringRef item = CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("dc:subject"));
        check_cfstring(item, "item", "CopyStringValueWithPath(CFArray) should be the first element");
        if (item)
            CFRelease(item);
        CFRelease(arr);
    }

    // Missing path and non-CFString path.
    expect_cond(CGImageMetadataCopyTagWithPath(meta, NULL, CFSTR("exif:Missing")) == NULL,
          "CopyTagWithPath returned non-NULL for missing path");
    expect_cond(CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:Missing")) == NULL,
          "CopyStringValueWithPath returned non-NULL for missing path");
    expect_cond(!CGImageMetadataSetValueWithPath(meta, NULL, (CFStringRef)kCFBooleanTrue, CFSTR("bad")),
          "SetValueWithPath accepted non-CFString path");
    expect_cond(CGImageMetadataCopyTagWithPath(meta, NULL, (CFStringRef)kCFBooleanTrue) == NULL,
          "CopyTagWithPath accepted non-CFString path");

    // TagCreate with NULL value -> CopyTagWithPath non-NULL, TagCopyValue/CopyStringValueWithPath NULL.
    CGImageMetadataTagRef nullTag = CGImageMetadataTagCreate(
        kCGImageMetadataNamespaceExif, kCGImageMetadataPrefixExif, CFSTR("Empty"), 0, NULL);
    expect_cond(nullTag != NULL, "TagCreate(NULL) returned NULL");
    if (nullTag) {
        expect_cond(CGImageMetadataTagCopyValue(nullTag) == NULL, "TagCopyValue(nullTag) should be NULL");
        expect_cond(CGImageMetadataSetTagWithPath(meta, NULL, CFSTR("exif:Empty"), nullTag),
              "SetTagWithPath failed for nullTag");
        CGImageMetadataTagRef gotEmpty = CGImageMetadataCopyTagWithPath(meta, NULL, CFSTR("exif:Empty"));
        expect_cond(gotEmpty != NULL, "CopyTagWithPath(nullTag) should be non-NULL");
        if (gotEmpty) {
            expect_cond(CGImageMetadataTagCopyValue(gotEmpty) == NULL, "TagCopyValue(gotEmpty) should be NULL");
            CFRelease(gotEmpty);
        }
        expect_cond(CGImageMetadataCopyStringValueWithPath(meta, NULL, CFSTR("exif:Empty")) == NULL,
              "CopyStringValueWithPath(nullTag) should be NULL");
        CFRelease(nullTag);
    }

    // TagCreate with value -> SetTagWithPath -> CopyTagWithPath -> TagCopyValue.
    CGImageMetadataTagRef valTag = CGImageMetadataTagCreate(
        kCGImageMetadataNamespaceExif, kCGImageMetadataPrefixExif, CFSTR("Author"), 0, CFSTR("tester"));
    expect_cond(valTag != NULL, "TagCreate(value) returned NULL");
    if (valTag) {
        expect_cond(CGImageMetadataSetTagWithPath(meta, NULL, CFSTR("exif:Author"), valTag),
              "SetTagWithPath failed for valTag");
        CGImageMetadataTagRef got = CGImageMetadataCopyTagWithPath(meta, NULL, CFSTR("exif:Author"));
        expect_cond(got != NULL, "CopyTagWithPath returned NULL for valTag");
        if (got) {
            CFTypeRef v = CGImageMetadataTagCopyValue(got);
            check_cfstring((CFStringRef)v, "tester", "TagCopyValue(valTag) mismatch");
            if (v)
                CFRelease(v);
            CFRelease(got);
        }
        CFRelease(valTag);
    }

    expect_cond(CGImageMetadataTagCopyValue(nullTagArg) == NULL, "TagCopyValue(NULL) should be NULL");
    CFRelease(meta);

    if (failures == 0)
        printf("PASS: imageio_metadata\n");
    return failures != 0;
}
