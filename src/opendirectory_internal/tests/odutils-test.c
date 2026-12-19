/*
 * Host test for the schema codec in odutils.c. Builds against any CoreFoundation, e.g.
 *   clang -fblocks -I include -I <cf headers> tests/odutils-test.c -o odutils-test <cf libs>
 * The guest round trip through opendirectoryd is covered with the daemon service.
 */
#include "../src/odutils.c"  /* statics are under test too */
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static CFDataRef wire(CFTypeRef plist) {
    return CFPropertyListCreateData(NULL, plist, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
}

static CFStringRef str_of_bytes(size_t n) {
    char *b = malloc(n + 1);
    CFStringRef s;
    memset(b, 'a', n);
    b[n] = 0;
    s = CFStringCreateWithCString(NULL, b, kCFStringEncodingUTF8);
    free(b);
    return s;
}

/* Request dictionary with chosen fields; NULL leaves a field out. */
static CFDataRef env(CFTypeRef version, CFTypeRef function, CFTypeRef params, CFDataRef *keep) {
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDataRef data;
    if (version) CFDictionarySetValue(d, CFSTR("version"), version);
    if (function) CFDictionarySetValue(d, CFSTR("function"), function);
    if (params) CFDictionarySetValue(d, CFSTR("parameters"), params);
    data = wire(d);
    CFRelease(d);
    return *keep = data;
}

static schema_status_t decode(CFDataRef data) {
    CFStringRef fn;
    CFArrayRef p;
    schema_status_t st = schema_deconstruct_request(data, &fn, &p);
    CHECK((st == SCHEMA_OK) == (fn != NULL && p != NULL));
    CHECK((st == SCHEMA_OK) || (fn == NULL && p == NULL));
    if (fn) CFRelease(fn);
    if (p) CFRelease(p);
    return st;
}

static void test_request_round_trip(void) {
    CFStringRef keys[1] = { CFSTR("k") };
    CFTypeRef vals[2] = { CFSTR("v"), NULL };
    CFArrayRef inner = CFArrayCreate(NULL, vals, 1, &kCFTypeArrayCallBacks);
    CFDictionaryRef nested = CFDictionaryCreate(NULL, (const void **)keys, (const void **)&inner, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    UInt8 raw[3] = { 0, 1, 2 };
    CFDataRef blob = CFDataCreate(NULL, raw, 3);
    SInt32 n = -7;
    CFNumberRef num = CFNumberCreate(NULL, kCFNumberSInt32Type, &n);
    CFDictionaryRef req = schema_construct_request(CFSTR("RecordCreate"), 6, CFSTR("alice"), NULL, nested, blob, num, kCFBooleanTrue);
    CFDataRef data;
    CFStringRef fn;
    CFArrayRef p;

    CHECK(req != NULL);
    data = wire(req);
    CHECK(schema_deconstruct_request(data, &fn, &p) == SCHEMA_OK);
    CHECK(CFEqual(fn, CFSTR("RecordCreate")));
    CHECK(CFArrayGetCount(p) == 6);
    CHECK(CFEqual(schema_get_value_at_index(p, 0), CFSTR("alice")));
    CHECK(schema_get_value_at_index(p, 1) == NULL);
    CHECK(CFArrayGetValueAtIndex(p, 1) == kCFNull);
    CHECK(CFEqual(CFArrayGetValueAtIndex(p, 2), nested));
    CHECK(CFEqual(schema_get_value_at_index(p, 3), blob));
    CHECK(CFEqual(schema_get_value_at_index(p, 4), num));
    CHECK(schema_get_value_at_index(p, 5) == kCFBooleanTrue);
    CHECK(schema_get_value_at_index(p, 6) == NULL);
    CHECK(schema_get_value_at_index(p, -1) == NULL);
    CHECK(schema_get_value_at_index(NULL, 0) == NULL);
    CFRelease(fn); CFRelease(p); CFRelease(data); CFRelease(req);
    CFRelease(num); CFRelease(blob); CFRelease(nested); CFRelease(inner);
}

static void test_null_nested(void) {
    CFTypeRef elems[2] = { kCFNull, kCFNull };
    CFArrayRef arr = CFArrayCreate(NULL, elems, 2, &kCFTypeArrayCallBacks);
    CFDictionaryRef req = schema_construct_request(CFSTR("f"), 1, arr);
    CFDataRef data = wire(req);
    CFStringRef fn;
    CFArrayRef p;

    CHECK(schema_deconstruct_request(data, &fn, &p) == SCHEMA_OK);
    CHECK(CFArrayGetCount(CFArrayGetValueAtIndex(p, 0)) == 2);
    CHECK(CFArrayGetValueAtIndex(CFArrayGetValueAtIndex(p, 0), 0) == kCFNull);
    CHECK(CFArrayGetValueAtIndex(CFArrayGetValueAtIndex(p, 0), 1) == kCFNull);
    CFRelease(fn); CFRelease(p); CFRelease(data); CFRelease(req); CFRelease(arr);
}

static void test_result_round_trip(void) {
    CFDictionaryRef res = schema_construct_result(CFSTR("RecordCreate"), 3, CFSTR("alice"), NULL, CFSTR("info"));
    CFDataRef data = wire(res);
    CFPropertyListRef back = CFPropertyListCreateWithData(NULL, data, 0, NULL, NULL);
    CFStringRef fn = NULL;
    CFArrayRef r = NULL;

    schema_deconstruct_result(back, &fn, &r);
    CHECK(fn != NULL && CFEqual(fn, CFSTR("RecordCreate")));
    CHECK(r != NULL && CFArrayGetCount(r) == 3);
    CHECK(CFEqual(schema_get_value_at_index(r, 0), CFSTR("alice")));
    CHECK(schema_get_value_at_index(r, 1) == NULL);
    CHECK(CFEqual(schema_get_value_at_index(r, 2), CFSTR("info")));
    CFRelease(fn); CFRelease(r);

    schema_deconstruct_result(back, NULL, &r);  /* function out is optional */
    CHECK(r != NULL);
    CFRelease(r);
    CFRelease(back); CFRelease(data); CFRelease(res);

    /* a request is not a reply */
    res = schema_construct_request(CFSTR("f"), 0);
    schema_deconstruct_result(res, &fn, &r);
    CHECK(fn == NULL && r == NULL);
    CFRelease(res);
    schema_deconstruct_result(NULL, &fn, &r);
    CHECK(fn == NULL && r == NULL);
    CFRelease(CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
}

static void test_result_bad_version(void) {
    SInt32 v = 2;
    CFNumberRef two = CFNumberCreate(NULL, kCFNumberSInt32Type, &v);
    CFArrayRef empty = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFStringRef fn = CFSTR("keep");
    CFArrayRef r = (CFArrayRef)kCFNull;

    CFDictionarySetValue(d, CFSTR("version"), two);
    CFDictionarySetValue(d, CFSTR("function"), CFSTR("f"));
    CFDictionarySetValue(d, CFSTR("result"), empty);
    schema_deconstruct_result(d, &fn, &r);
    CHECK(fn == NULL && r == NULL);
    CFRelease(d); CFRelease(two); CFRelease(empty);
}

#define R4(x) x, x, x, x
#define R16(x) R4(x), R4(x), R4(x), R4(x)
#define R64(x) R16(x), R16(x), R16(x), R16(x)
#define R256(x) R64(x), R64(x), R64(x), R64(x)

static void test_param_count_cap(void) {
    CFDictionaryRef d = schema_construct_request(CFSTR("f"), SCHEMA_MAX_VALUES, R256(CFSTR("x")));
    CHECK(d != NULL);
    if (d) CFRelease(d);
    CHECK(schema_construct_request(CFSTR("f"), SCHEMA_MAX_VALUES + 1, R256(CFSTR("x")), CFSTR("x")) == NULL);
    /* the count, not the arguments, decides: 257 declared with 257 supplied */
    d = schema_construct_result(CFSTR("f"), SCHEMA_MAX_VALUES, R256(NULL));
    CHECK(d != NULL);
    if (d) CFRelease(d);
}

static void test_construct_refusals(void) {
    CFSetRef set = CFSetCreate(NULL, NULL, 0, &kCFTypeSetCallBacks);
    CFStringRef big = str_of_bytes(SCHEMA_MAX_STRING + 1);
    CFStringRef ok = str_of_bytes(SCHEMA_MAX_STRING);
    UniChar two[513];
    CFStringRef wide, wideok;
    CFTypeRef many[SCHEMA_MAX_VALUES + 1];
    CFArrayRef arr257, arr256;
    CFDictionaryRef d, null_shaped, deep = NULL, r;
    CFStringRef nk = CFSTR("kODSchemaNull");
    CFTypeRef nv = kCFBooleanTrue;
    int i;

    for (i = 0; i < 513; i++) two[i] = 0x00e9;  /* 2 bytes each in UTF-8 */
    wide = CFStringCreateWithCharacters(NULL, two, 513);
    wideok = CFStringCreateWithCharacters(NULL, two, 512);
    for (i = 0; i <= SCHEMA_MAX_VALUES; i++) many[i] = CFSTR("x");
    arr257 = CFArrayCreate(NULL, many, SCHEMA_MAX_VALUES + 1, &kCFTypeArrayCallBacks);
    arr256 = CFArrayCreate(NULL, many, SCHEMA_MAX_VALUES, &kCFTypeArrayCallBacks);
    null_shaped = CFDictionaryCreate(NULL, (const void **)&nk, &nv, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

    CHECK(schema_construct_request(CFSTR("f"), 1, set) == NULL);
    CHECK(schema_construct_request(CFSTR("f"), 1, big) == NULL);
    CHECK(schema_construct_request(CFSTR("f"), 1, wide) == NULL);
    CHECK(schema_construct_request(CFSTR("f"), 1, arr257) == NULL);
    CHECK(schema_construct_request(CFSTR("f"), 1, null_shaped) == NULL);
    CHECK(schema_construct_request(CFSTR("f"), SCHEMA_MAX_VALUES + 1) == NULL);
    CHECK(schema_construct_request(CFSTR("f"), -1) == NULL);
    CHECK(schema_construct_request(NULL, 0) == NULL);
    CHECK(schema_construct_request(big, 0) == NULL);
    CHECK(schema_construct_result(CFSTR("f"), 1, set) == NULL);

    d = schema_construct_request(CFSTR("f"), 1, ok); CHECK(d != NULL); if (d) CFRelease(d);
    d = schema_construct_request(CFSTR("f"), 1, wideok); CHECK(d != NULL); if (d) CFRelease(d);
    d = schema_construct_request(CFSTR("f"), 1, arr256); CHECK(d != NULL); if (d) CFRelease(d);

    /* depth: SCHEMA_MAX_DEPTH nested arrays pass, one more fails */
    for (i = 0; i <= SCHEMA_MAX_DEPTH + 1; i++) {
        CFArrayRef next = CFArrayCreate(NULL, deep ? (const void **)&deep : NULL, deep ? 1 : 0, &kCFTypeArrayCallBacks);
        if (deep) CFRelease(deep);
        deep = (CFDictionaryRef)next;
        if (i == SCHEMA_MAX_DEPTH - 1) {
            r = schema_construct_request(CFSTR("f"), 1, deep);
            CHECK(r != NULL);
            if (r) CFRelease(r);
        }
    }
    CHECK(schema_construct_request(CFSTR("f"), 1, deep) == NULL);
    {
        /* one level past the allowed nesting, as a single argument */
        CFArrayRef a = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
        for (i = 0; i < SCHEMA_MAX_DEPTH; i++) {
            CFArrayRef n = CFArrayCreate(NULL, (const void **)&a, 1, &kCFTypeArrayCallBacks);
            CFRelease(a);
            a = n;
        }
        CHECK(schema_construct_request(CFSTR("f"), 1, a) == NULL);
        CFRelease(a);
    }

    CFRelease(deep); CFRelease(null_shaped); CFRelease(arr257); CFRelease(arr256);
    CFRelease(wide); CFRelease(wideok); CFRelease(big); CFRelease(ok); CFRelease(set);
}

static void test_malformed_requests(void) {
    SInt32 v1 = 1, v2 = 2;
    CFNumberRef one = CFNumberCreate(NULL, kCFNumberSInt32Type, &v1);
    CFNumberRef two = CFNumberCreate(NULL, kCFNumberSInt32Type, &v2);
    CFArrayRef empty = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
    CFStringRef big = str_of_bytes(SCHEMA_MAX_STRING + 1);
    CFTypeRef many[SCHEMA_MAX_VALUES + 1];
    CFArrayRef arr257, bigparam, toplevel;
    CFDataRef d, xml, oversize;
    CFMutableDictionaryRef xd;
    UInt8 junk[] = { 'b', 'p', 'l', 'i', 's', 't', '0', '0', 0xff };
    UInt8 *zeros;
    int i;

    for (i = 0; i <= SCHEMA_MAX_VALUES; i++) many[i] = CFSTR("x");
    arr257 = CFArrayCreate(NULL, many, SCHEMA_MAX_VALUES + 1, &kCFTypeArrayCallBacks);
    {
        CFTypeRef b[1] = { big };
        bigparam = CFArrayCreate(NULL, b, 1, &kCFTypeArrayCallBacks);
    }

    d = env(one, CFSTR("f"), empty, &d); CHECK(decode(d) == SCHEMA_OK); CFRelease(d);
    d = env(two, CFSTR("f"), empty, &d); CHECK(decode(d) == SCHEMA_BAD_VERSION); CFRelease(d);
    d = env(CFSTR("1"), CFSTR("f"), empty, &d); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
    d = env(NULL, CFSTR("f"), empty, &d); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
    d = env(one, NULL, empty, &d); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
    d = env(one, one, empty, &d); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
    d = env(one, CFSTR("f"), NULL, &d); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
    d = env(one, CFSTR("f"), CFSTR("x"), &d); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
    d = env(one, big, empty, &d); CHECK(decode(d) == SCHEMA_TOO_LARGE); CFRelease(d);
    d = env(one, CFSTR("f"), arr257, &d); CHECK(decode(d) == SCHEMA_TOO_LARGE); CFRelease(d);
    d = env(one, CFSTR("f"), bigparam, &d); CHECK(decode(d) == SCHEMA_TOO_LARGE); CFRelease(d);

    {
        /* a dictionary parameter: too many keys, or one key too long */
        CFMutableDictionaryRef md = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFArrayRef pa;
        CFTypeRef pv[1];
        for (i = 0; i <= SCHEMA_MAX_VALUES; i++) {
            CFStringRef k = CFStringCreateWithFormat(NULL, NULL, CFSTR("k%d"), i);
            CFDictionarySetValue(md, k, one);
            CFRelease(k);
        }
        pv[0] = md;
        pa = CFArrayCreate(NULL, pv, 1, &kCFTypeArrayCallBacks);
        d = env(one, CFSTR("f"), pa, &d); CHECK(decode(d) == SCHEMA_TOO_LARGE); CFRelease(d);
        CFRelease(pa);
        CFDictionaryRemoveAllValues(md);
        CFDictionarySetValue(md, big, one);
        pa = CFArrayCreate(NULL, pv, 1, &kCFTypeArrayCallBacks);
        d = env(one, CFSTR("f"), pa, &d); CHECK(decode(d) == SCHEMA_TOO_LARGE); CFRelease(d);
        CFRelease(pa);
        CFRelease(md);
    }

    toplevel = empty;
    d = wire(toplevel); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
    d = CFDataCreate(NULL, junk, sizeof junk); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
    d = CFDataCreate(NULL, NULL, 0); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
    CHECK(decode(NULL) == SCHEMA_MALFORMED);

    xd = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(xd, CFSTR("version"), one);
    CFDictionarySetValue(xd, CFSTR("function"), CFSTR("f"));
    CFDictionarySetValue(xd, CFSTR("parameters"), empty);
    xml = CFPropertyListCreateData(NULL, xd, kCFPropertyListXMLFormat_v1_0, 0, NULL);
    CHECK(decode(xml) == SCHEMA_MALFORMED);  /* only the binary format is accepted */
    CFRelease(xml); CFRelease(xd);

    zeros = calloc(SCHEMA_MAX_REQUEST_BYTES + 1, 1);
    oversize = CFDataCreate(NULL, zeros, SCHEMA_MAX_REQUEST_BYTES + 1);
    CHECK(decode(oversize) == SCHEMA_TOO_LARGE);
    CFRelease(oversize); free(zeros);

    CFRelease(bigparam); CFRelease(arr257); CFRelease(big); CFRelease(empty); CFRelease(two); CFRelease(one);
}

int main(void) {
    test_request_round_trip();
    test_null_nested();
    test_result_round_trip();
    test_result_bad_version();
    test_param_count_cap();
    test_construct_refusals();
    test_malformed_requests();
    if (failures)
        printf("%d failure(s)\n", failures);
    else
        printf("ok\n");
    return failures != 0;
}
