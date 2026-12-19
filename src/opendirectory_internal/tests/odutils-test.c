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

static uint64_t trailer_u64(CFDataRef d, int off) {
    const UInt8 *t = CFDataGetBytePtr(d) + CFDataGetLength(d) - 32 + off;
    uint64_t v = 0;
    int i;
    for (i = 0; i < 8; i++) v = v << 8 | t[i];
    return v;
}

/* Request whose plist has exactly `objects` objects, by padding with distinct numbers. */
static CFDataRef request_with_objects(uint64_t objects) {
    CFDataRef data = NULL;
    SInt32 next = 0;
    int pad = 0, i, k;

    for (;;) {
        CFDictionaryRef env_d;
        CFMutableArrayRef p2 = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
        for (k = 0; k < 4; k++) {
            CFMutableArrayRef a = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
            for (i = 0; i < 200; i++) {
                CFNumberRef n = CFNumberCreate(NULL, kCFNumberSInt32Type, &next);
                next++;
                CFArrayAppendValue(a, n);
                CFRelease(n);
            }
            CFArrayAppendValue(p2, a);
            CFRelease(a);
        }
        for (i = 0; i < pad; i++) {
            CFNumberRef n = CFNumberCreate(NULL, kCFNumberSInt32Type, &next);
            next++;
            CFArrayAppendValue(p2, n);
            CFRelease(n);
        }
        env_d = schema_construct_request(CFSTR("f"), 1, p2);
        CFRelease(p2);
        CHECK(env_d != NULL);
        if (data) CFRelease(data);
        data = wire(env_d);
        CFRelease(env_d);
        if (trailer_u64(data, 8) == objects) break;
        CHECK(trailer_u64(data, 8) < objects);
        pad += (int)(objects - trailer_u64(data, 8));
        next = 0;
    }
    return data;
}

static CFDataRef patched(CFDataRef d, int off, uint8_t byte) {
    CFMutableDataRef m = CFDataCreateMutableCopy(NULL, 0, d);
    CFDataGetMutableBytePtr(m)[CFDataGetLength(m) - 32 + off] = byte;
    return m;
}

static void test_bplist_gate(void) {
    CFDataRef d, bad;
    CFMutableArrayRef deep;
    int i;

    d = request_with_objects(SCHEMA_MAX_OBJECTS);
    CHECK(decode(d) == SCHEMA_OK);
    CFRelease(d);
    d = request_with_objects(SCHEMA_MAX_OBJECTS + 1);
    CHECK(decode(d) == SCHEMA_TOO_LARGE);
    CFRelease(d);

    {
        CFDictionaryRef r = schema_construct_request(CFSTR("f"), 1, CFSTR("x"));
        d = wire(r);
        CFRelease(r);
    }
    bad = patched(d, 6, 0); CHECK(decode(bad) == SCHEMA_MALFORMED); CFRelease(bad);   /* offset size */
    bad = patched(d, 6, 9); CHECK(decode(bad) == SCHEMA_MALFORMED); CFRelease(bad);
    bad = patched(d, 7, 0); CHECK(decode(bad) == SCHEMA_MALFORMED); CFRelease(bad);   /* ref size */
    bad = patched(d, 7, 9); CHECK(decode(bad) == SCHEMA_MALFORMED); CFRelease(bad);
    bad = patched(d, 24, 0x7f); CHECK(decode(bad) == SCHEMA_MALFORMED); CFRelease(bad); /* table offset */
    bad = patched(d, 15, 0); CHECK(decode(bad) == SCHEMA_MALFORMED); CFRelease(bad);  /* count 0 */
    bad = CFDataCreate(NULL, CFDataGetBytePtr(d), 39); CHECK(decode(bad) == SCHEMA_MALFORMED); CFRelease(bad);
    {
        CFMutableDataRef m = CFDataCreateMutableCopy(NULL, 0, d);
        memcpy(CFDataGetMutableBytePtr(m), "bplist01", 8);  /* bad magic */
        CHECK(decode(m) == SCHEMA_MALFORMED);
        CFRelease(m);
    }
    CFRelease(d);

    /* 2000 levels deep is stopped by the object count before CF parses it */
    deep = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    for (i = 0; i < 2000; i++) {
        CFMutableArrayRef n = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
        CFArrayAppendValue(n, deep);
        CFRelease(deep);
        deep = n;
    }
    {
        CFMutableArrayRef p = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
        CFNumberRef one;
        SInt32 v = 1;
        CFArrayAppendValue(p, deep);
        one = CFNumberCreate(NULL, kCFNumberSInt32Type, &v);
        d = env(one, CFSTR("f"), p, &d);
        CHECK(d != NULL && decode(d) == SCHEMA_TOO_LARGE);
        if (d) CFRelease(d);
        CFRelease(one); CFRelease(p);
    }
    CFRelease(deep);
}

static void test_surrogates(void) {
    UniChar lone[2] = { 'a', 0xd800 };
    CFStringRef bad = CFStringCreateWithCharacters(NULL, lone, 2);
    SInt32 v = 1;
    CFNumberRef one = CFNumberCreate(NULL, kCFNumberSInt32Type, &v);
    CFArrayRef pa = CFArrayCreate(NULL, (const void **)&bad, 1, &kCFTypeArrayCallBacks);
    CFDictionaryRef byk;
    CFDataRef d;

    CHECK(schema_construct_request(CFSTR("f"), 1, bad) == NULL);
    CHECK(schema_construct_request(bad, 0) == NULL);
    byk = CFDictionaryCreate(NULL, (const void **)&bad, (const void **)&one, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CHECK(schema_construct_request(CFSTR("f"), 1, byk) == NULL);
    d = env(one, CFSTR("f"), pa, &d); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
    {
        CFArrayRef empty = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
        d = env(one, bad, empty, &d); CHECK(decode(d) == SCHEMA_MALFORMED); CFRelease(d);
        CFRelease(empty);
    }
    CFRelease(byk); CFRelease(pa); CFRelease(one); CFRelease(bad);
}

/* Hand-built bplist: obj[i] is the raw bytes of object i; 1-byte refs, 2-byte offsets. */
static CFDataRef raw_plist(const char *const *obj, const size_t *olen, int n, int top) {
    uint8_t buf[70000];
    size_t len = 8, table, i;
    uint16_t off[256];

    memcpy(buf, "bplist00", 8);
    for (i = 0; i < (size_t)n; i++) {
        off[i] = (uint16_t)len;
        memcpy(buf + len, obj[i], olen[i]);
        len += olen[i];
    }
    table = len;
    for (i = 0; i < (size_t)n; i++) {
        buf[len++] = off[i] >> 8;
        buf[len++] = off[i] & 0xff;
    }
    memset(buf + len, 0, 32);
    buf[len + 6] = 2;
    buf[len + 7] = 1;
    buf[len + 15] = (uint8_t)n;
    buf[len + 23] = (uint8_t)top;
    buf[len + 30] = (uint8_t)(table >> 8);
    buf[len + 31] = (uint8_t)(table & 0xff);
    return CFDataCreate(NULL, buf, len + 32);
}

static schema_status_t gate(const char *const *obj, const size_t *olen, int n, int top) {
    CFDataRef d = raw_plist(obj, olen, n, top);
    schema_status_t st = check_bplist(CFDataGetBytePtr(d), CFDataGetLength(d));
    CFRelease(d);
    return st;
}

static void test_depth_walk(void) {
    static char chain[16][3];
    const char *obj[260];
    size_t olen[260];
    static char wide[250][258];
    int k, i, j;

    /* chain of k+1 objects: arrays of one ref, then a leaf; levels 0..k */
    for (k = 9; k <= 12; k++) {
        for (i = 0; i < k; i++) {
            chain[i][0] = (char)0xA1;
            chain[i][1] = (char)(i + 1);
            obj[i] = chain[i];
            olen[i] = 2;
        }
        chain[k][0] = 0x08;
        obj[k] = chain[k];
        olen[k] = 1;
        CHECK(gate(obj, olen, k + 1, 0) == (k <= PLIST_LEVELS ? SCHEMA_OK : SCHEMA_TOO_LARGE));
    }

    /* 250 levels of 255-entry arrays sharing one ref each: few objects, huge CF stack use */
    for (i = 0; i < 250; i++) {
        wide[i][0] = (char)0xAF;
        wide[i][1] = 0x10;
        wide[i][2] = (char)255;
        for (j = 0; j < 255; j++) wide[i][3 + j] = (char)(i + 1);
        obj[i] = wide[i];
        olen[i] = 258;
    }
    obj[250] = "\x08";
    olen[250] = 1;
    CHECK(gate(obj, olen, 251, 0) == SCHEMA_TOO_LARGE);

    {   /* cycle */
        const char *c[2] = { "\xA1\x01", "\xA1\x00" };
        size_t cl[2] = { 2, 2 };
        CHECK(gate(c, cl, 2, 0) == SCHEMA_TOO_LARGE);
    }
    {   /* ref out of range, top out of range, offset out of range */
        const char *c[1] = { "\xA1\x05" };
        size_t cl[1] = { 2 };
        CHECK(gate(c, cl, 1, 0) == SCHEMA_MALFORMED);
        CHECK(gate(c, cl, 1, 3) == SCHEMA_MALFORMED);
        CHECK(gate(c, cl, 1, 255) == SCHEMA_MALFORMED);
    }
    {
        const char *r[1] = { "\xA1\xFF" };
        const char *sc[1] = { "\xC1\x00" };      /* set referring to itself */
        const char *dc[1] = { "\xD1\x00\x00" };  /* dictionary referring to itself */
        const char *dv[2] = { "\xD1\x01\x09", "\x08" };  /* value ref out of range */
        static const char wide_int[] = { (char)0xAF, 0x14, 0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,1, 1 };
        const char *wi[2] = { wide_int, "\x08" };
        size_t l1[1] = { 2 }, ls[1] = { 2 }, ld[1] = { 3 }, lv[2] = { 3, 1 }, lw[2] = { sizeof wide_int, 1 };
        CHECK(gate(r, l1, 1, 0) == SCHEMA_MALFORMED);
        CHECK(gate(sc, ls, 1, 0) == SCHEMA_TOO_LARGE);
        CHECK(gate(dc, ld, 1, 0) == SCHEMA_TOO_LARGE);
        CHECK(gate(dv, lv, 2, 0) == SCHEMA_MALFORMED);
        CHECK(gate(wi, lw, 2, 0) == SCHEMA_MALFORMED);  /* 16-byte count */
        {   /* a dictionary count of 2^63 must not wrap to 0 when doubled */
            static const char wrap[] = { (char)0xDF, 0x13, (char)0x80, 0,0,0,0,0,0,0 };
            const char *w[1] = { wrap };
            size_t lwr[1] = { sizeof wrap };
            CHECK(gate(w, lwr, 1, 0) == SCHEMA_MALFORMED);
        }
    }
    {   /* offset table entries pointing into the header or past the objects */
        const char *c[1] = { "\x08" };
        size_t cl[1] = { 1 };
        CFDataRef d = raw_plist(c, cl, 1, 0);
        CFMutableDataRef m = CFDataCreateMutableCopy(NULL, 0, d);
        UInt8 *e = CFDataGetMutableBytePtr(m) + CFDataGetLength(m) - 32 - 2;
        e[0] = 0; e[1] = 2;
        CHECK(check_bplist(e - (CFDataGetLength(m) - 32 - 2), CFDataGetLength(m)) == SCHEMA_MALFORMED);
        e[0] = 0xff; e[1] = 0xff;
        CHECK(check_bplist(e - (CFDataGetLength(m) - 32 - 2), CFDataGetLength(m)) == SCHEMA_MALFORMED);
        CFRelease(m); CFRelease(d);
    }
    {   /* extended count: 16 refs to a leaf, dictionary, bad count marker, count past the data */
        char ext[3 + 16] = { (char)0xAF, 0x10, 16 };
        const char *c[2];
        size_t cl[2];
        static const char dict[] = { (char)0xD1, 1, 1 };
        static const char badmark[] = { (char)0xAF, 0x20, 1, 1 };
        static const char huge[] = { (char)0xAF, 0x10, (char)200, 1 };
        for (i = 0; i < 16; i++) ext[3 + i] = 1;
        c[0] = ext; cl[0] = sizeof ext; c[1] = "\x08"; cl[1] = 1;
        CHECK(gate(c, cl, 2, 0) == SCHEMA_OK);
        c[0] = dict; cl[0] = sizeof dict;
        CHECK(gate(c, cl, 2, 0) == SCHEMA_OK);
        c[0] = badmark; cl[0] = sizeof badmark;
        CHECK(gate(c, cl, 2, 0) == SCHEMA_MALFORMED);
        c[0] = huge; cl[0] = sizeof huge;
        CHECK(gate(c, cl, 2, 0) == SCHEMA_MALFORMED);
    }
}

static void test_decode_depth(void) {
    SInt32 v = 1;
    CFNumberRef one = CFNumberCreate(NULL, kCFNumberSInt32Type, &v);
    CFArrayRef a = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
    int n;

    /* a parameter holding n nested arrays: 8 pass, 9 do not */
    for (n = 1; n <= SCHEMA_MAX_DEPTH + 1; n++) {
        CFArrayRef p = CFArrayCreate(NULL, (const void **)&a, 1, &kCFTypeArrayCallBacks);
        CFDataRef d;
        if (n > 1) {
            CFRelease(a);
            a = p;
            p = CFArrayCreate(NULL, (const void **)&a, 1, &kCFTypeArrayCallBacks);
        }
        d = env(one, CFSTR("f"), p, &d);
        CHECK(decode(d) == (n < SCHEMA_MAX_DEPTH ? SCHEMA_OK : n == SCHEMA_MAX_DEPTH ? SCHEMA_OK : SCHEMA_TOO_LARGE));
        CFRelease(d);
        CFRelease(p);
    }
    CFRelease(a);
    CFRelease(one);
}

int main(void) {
    test_decode_depth();
    test_depth_walk();
    test_bplist_gate();
    test_surrogates();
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
