#import <opendirectory/odutils.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#warning "TODO: Figure out real values"
const int eODCustomCallConfigureGetAuthRef = 0;
const int eODCustomCallConfigureDestroyAuthRef = 1;

const int eODCustomCallSearchSetCustomNodeList = 2;
const int eODCustomCallSearchSetPolicyAutomatic = 3;
const int eODCustomCallSearchSetPolicyLocalOnly = 4;
const int eODCustomCallSearchSetPolicyCustom = 5;

const uuid_t kODNullUUID = {0};

#define K_VERSION CFSTR("version")
#define K_FUNCTION CFSTR("function")
#define K_PARAMETERS CFSTR("parameters")
#define K_RESULT CFSTR("result")
#define K_NULL CFSTR("kODSchemaNull")

static bool is_null_wire(CFTypeRef v) {
    return CFGetTypeID(v) == CFDictionaryGetTypeID() && CFDictionaryGetCount(v) == 1 &&
        CFDictionaryGetValue(v, K_NULL) == kCFBooleanTrue;
}

/* An unpaired surrogate stops the UTF-8 conversion short, which would hide bytes from the cap. */
static schema_status_t string_check(CFStringRef s) {
    CFIndex used = 0, len = CFStringGetLength(s);
    CFIndex done = CFStringGetBytes(s, CFRangeMake(0, len), kCFStringEncodingUTF8, 0, false, NULL, 0, &used);

    if (done != len)
        return SCHEMA_MALFORMED;
    return used <= SCHEMA_MAX_STRING ? SCHEMA_OK : SCHEMA_TOO_LARGE;
}

/* Copies v into (encode) or out of (decode) the wire form. Retained result, NULL with *st set. */
static CFTypeRef xform(CFTypeRef v, bool encode, bool limits, int depth, schema_status_t *st) {
    CFTypeID t;

    if (depth > SCHEMA_MAX_DEPTH) {
        *st = SCHEMA_TOO_LARGE;
        return NULL;
    }
    if (v == NULL || v == kCFNull) {
        if (encode) {
            const void *k = K_NULL, *tv = kCFBooleanTrue;
            return CFDictionaryCreate(NULL, &k, &tv, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        }
        *st = SCHEMA_MALFORMED;
        return NULL;
    }
    t = CFGetTypeID(v);
    if (t == CFStringGetTypeID()) {
        if (limits && (*st = string_check(v)) != SCHEMA_OK)
            return NULL;
        return CFRetain(v);
    }
    if (t == CFNumberGetTypeID() || t == CFBooleanGetTypeID() || t == CFDataGetTypeID() || t == CFDateGetTypeID())
        return CFRetain(v);
    if (t == CFArrayGetTypeID()) {
        CFIndex i, n = CFArrayGetCount(v);
        CFMutableArrayRef out;

        if (limits && n > SCHEMA_MAX_VALUES) {
            *st = SCHEMA_TOO_LARGE;
            return NULL;
        }
        out = CFArrayCreateMutable(NULL, n, &kCFTypeArrayCallBacks);
        for (i = 0; i < n; i++) {
            CFTypeRef e = xform(CFArrayGetValueAtIndex(v, i), encode, limits, depth + 1, st);
            if (e == NULL) {
                CFRelease(out);
                return NULL;
            }
            CFArrayAppendValue(out, e);
            CFRelease(e);
        }
        return out;
    }
    if (t == CFDictionaryGetTypeID()) {
        CFIndex i, n = CFDictionaryGetCount(v);
        CFMutableDictionaryRef out;
        const void **keys, **vals;

        if (is_null_wire(v)) {
            if (encode) {
                *st = SCHEMA_MALFORMED;
                return NULL;
            }
            return CFRetain(kCFNull);
        }
        if (limits && n > SCHEMA_MAX_VALUES) {
            *st = SCHEMA_TOO_LARGE;
            return NULL;
        }
        keys = malloc(2 * (n + 1) * sizeof(*keys));
        if (keys == NULL) {
            *st = SCHEMA_TOO_LARGE;
            return NULL;
        }
        vals = keys + n + 1;
        CFDictionaryGetKeysAndValues(v, keys, vals);
        out = CFDictionaryCreateMutable(NULL, n, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        for (i = 0; i < n; i++) {
            CFTypeRef e;

            if (CFGetTypeID(keys[i]) != CFStringGetTypeID()) {
                *st = SCHEMA_MALFORMED;
            } else if (limits && (*st = string_check(keys[i])) != SCHEMA_OK) {
                /* st set */
            } else if ((e = xform(vals[i], encode, limits, depth + 1, st)) != NULL) {
                CFDictionarySetValue(out, keys[i], e);
                CFRelease(e);
                continue;
            }
            CFRelease(out);
            free(keys);
            return NULL;
        }
        free(keys);
        return out;
    }
    *st = SCHEMA_MALFORMED;
    return NULL;
}

/* Checks the envelope around v; on OK *function and *values are retained (values decoded). */
static schema_status_t open_envelope(CFTypeRef env, CFStringRef values_key, bool limits, CFStringRef *function, CFArrayRef *values) {
    schema_status_t st = SCHEMA_MALFORMED;
    CFTypeRef ver, fn, vals, decoded;
    SInt32 version;

    *function = NULL;
    *values = NULL;
    if (env == NULL || CFGetTypeID(env) != CFDictionaryGetTypeID())
        return SCHEMA_MALFORMED;
    ver = CFDictionaryGetValue(env, K_VERSION);
    fn = CFDictionaryGetValue(env, K_FUNCTION);
    vals = CFDictionaryGetValue(env, values_key);
    if (ver == NULL || CFGetTypeID(ver) != CFNumberGetTypeID() || !CFNumberGetValue(ver, kCFNumberSInt32Type, &version))
        return SCHEMA_MALFORMED;
    if (version != SCHEMA_VERSION)
        return SCHEMA_BAD_VERSION;
    if (fn == NULL || CFGetTypeID(fn) != CFStringGetTypeID() || vals == NULL || CFGetTypeID(vals) != CFArrayGetTypeID())
        return SCHEMA_MALFORMED;
    if (limits && (st = string_check(fn)) != SCHEMA_OK)
        return st;
    decoded = xform(vals, false, limits, 0, &st);
    if (decoded == NULL)
        return st;
    *function = CFRetain(fn);
    *values = decoded;
    return SCHEMA_OK;
}

static CFDictionaryRef construct(CFStringRef function_name, CFStringRef values_key, CFIndex total, va_list ap) {
    schema_status_t st = SCHEMA_OK;
    CFMutableArrayRef values;
    CFDictionaryRef out = NULL;
    CFIndex i;
    SInt32 version = SCHEMA_VERSION;
    CFNumberRef ver;
    const void *keys[3], *vals[3];

    if (function_name == NULL || CFGetTypeID(function_name) != CFStringGetTypeID() ||
        string_check(function_name) != SCHEMA_OK || total < 0 || total > SCHEMA_MAX_VALUES)
        return NULL;
    values = CFArrayCreateMutable(NULL, total, &kCFTypeArrayCallBacks);
    for (i = 0; i < total; i++) {
        CFTypeRef e = xform(va_arg(ap, CFTypeRef), true, true, 1, &st);
        if (e == NULL) {
            CFRelease(values);
            return NULL;
        }
        CFArrayAppendValue(values, e);
        CFRelease(e);
    }
    ver = CFNumberCreate(NULL, kCFNumberSInt32Type, &version);
    keys[0] = K_VERSION; vals[0] = ver;
    keys[1] = K_FUNCTION; vals[1] = function_name;
    keys[2] = values_key; vals[2] = values;
    out = CFDictionaryCreate(NULL, keys, vals, 3, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFRelease(ver);
    CFRelease(values);
    return out;
}

static uint64_t be(const uint8_t *p, unsigned n) {
    uint64_t v = 0;

    while (n--)
        v = v << 8 | *p++;
    return v;
}
#define be64(p) be(p, 8)

/* Nesting the parser may be asked to follow: our own depth limit plus the plist's top dictionary. */
#define PLIST_LEVELS (SCHEMA_MAX_DEPTH + 2)

/*
 * Reads the array, set or dictionary at object index idx. Returns SCHEMA_OK with *nrefs = 0 for a leaf;
 * otherwise *refs points at *nrefs object references of rsz bytes. Offsets and refs are bounds checked.
 */
static schema_status_t container_refs(const uint8_t *b, uint64_t table, unsigned osz, unsigned rsz, uint64_t objects,
    uint64_t idx, uint64_t *nrefs, const uint8_t **refs) {
    uint64_t off = be(b + table + idx * osz, osz), count, p;
    unsigned type;

    *nrefs = 0;
    if (off < 8 || off >= table)
        return SCHEMA_MALFORMED;
    type = b[off] >> 4;
    if (type != 0xA && type != 0xC && type != 0xD)
        return SCHEMA_OK;
    count = b[off] & 0xF;
    p = off + 1;
    if (count == 0xF) {
        unsigned im, nb;

        if (p >= table || (b[p] >> 4) != 1 || (b[p] & 0xF) > 3)
            return SCHEMA_MALFORMED;
        im = b[p++] & 0xF;
        nb = 1u << im;
        if (p + nb > table)
            return SCHEMA_MALFORMED;
        count = be(b + p, nb);
        p += nb;
    }
    if (count > table)
        return SCHEMA_MALFORMED;
    if (count > SCHEMA_MAX_VALUES)
        return SCHEMA_TOO_LARGE;
    if (type == 0xD)
        count *= 2;
    if (count * rsz > table - p)
        return SCHEMA_MALFORMED;
    for (off = 0; off < count; off++)
        if (be(b + p + off * rsz, rsz) >= objects)
            return SCHEMA_MALFORMED;
    *nrefs = count;
    *refs = b + p;
    return SCHEMA_OK;
}

/*
 * Iterative breadth-first walk from the top object, one level at a time with each object once per level,
 * so a shared or cyclic graph costs at most PLIST_LEVELS * objects visits. A container still present after
 * PLIST_LEVELS levels is too deep: CF's parser recurses with a large stack buffer per level.
 */
static schema_status_t check_depth(const uint8_t *b, uint64_t objects, uint64_t table, unsigned osz, unsigned rsz, uint64_t top) {
    uint16_t cur[SCHEMA_MAX_OBJECTS], nxt[SCHEMA_MAX_OBJECTS];
    uint16_t seen[SCHEMA_MAX_OBJECTS];
    uint64_t ncur = 1, nnxt, i, j, nrefs, visits = 0;
    const uint8_t *refs;
    unsigned level;

    if (top >= objects)
        return SCHEMA_MALFORMED;
    cur[0] = (uint16_t)top;
    memset(seen, 0, sizeof(seen));
    for (level = 0; ncur > 0; level++) {
        schema_status_t st;

        nnxt = 0;
        for (i = 0; i < ncur; i++) {
            if ((st = container_refs(b, table, osz, rsz, objects, cur[i], &nrefs, &refs)) != SCHEMA_OK)
                return st;
            if (nrefs > 0 && level >= PLIST_LEVELS)
                return SCHEMA_TOO_LARGE;
            if (nrefs > 65536 - visits)
                return SCHEMA_TOO_LARGE;
            visits += nrefs;
            for (j = 0; j < nrefs; j++) {
                uint64_t r = be(refs + j * rsz, rsz);
                if (seen[r] != level + 1) {
                    seen[r] = (uint16_t)(level + 1);
                    nxt[nnxt++] = (uint16_t)r;
                }
            }
        }
        memcpy(cur, nxt, nnxt * sizeof(*cur));
        ncur = nnxt;
    }
    return SCHEMA_OK;
}

/*
 * CF's binary parser recurses per nesting level, with a stack buffer of up to 256 references per level,
 * before our depth check can run. The object count bounds the walk below, which bounds the nesting.
 * Checking the magic also keeps CF's XML parser away from hostile bytes.
 */
static schema_status_t check_bplist(const uint8_t *b, CFIndex len) {
    const uint8_t *t;
    uint64_t objects, table;

    if (len < 8 + 32 || memcmp(b, "bplist00", 8) != 0)
        return SCHEMA_MALFORMED;
    t = b + len - 32;
    if (t[6] < 1 || t[6] > 8 || t[7] < 1 || t[7] > 8)
        return SCHEMA_MALFORMED;
    objects = be64(t + 8);
    if (objects > SCHEMA_MAX_OBJECTS)
        return SCHEMA_TOO_LARGE;
    table = be64(t + 24);
    if (objects == 0 || table < 8 || table > (uint64_t)len - 32 || objects * t[6] > (uint64_t)len - 32 - table)
        return SCHEMA_MALFORMED;
    return check_depth(b, objects, table, t[6], t[7], be64(t + 16));
}

void *schema_get_value_at_index(CFArrayRef value, int index) {
    CFTypeRef v;

    if (value == NULL || index < 0 || index >= CFArrayGetCount(value))
        return NULL;
    v = CFArrayGetValueAtIndex(value, index);
    return v == kCFNull ? NULL : (void *)v;
}

void schema_deconstruct_result(CFDictionaryRef dict, CFStringRef *function_name, CFArrayRef *response) {
    CFStringRef fn;
    CFArrayRef vals;

    if (open_envelope(dict, K_RESULT, false, &fn, &vals) != SCHEMA_OK) {
        if (function_name != NULL)
            *function_name = NULL;
        *response = NULL;
        return;
    }
    if (function_name != NULL)
        *function_name = fn;
    else
        CFRelease(fn);
    *response = vals;
}

schema_status_t schema_deconstruct_request(CFDataRef data, CFStringRef *function, CFArrayRef *params) {
    CFPropertyListFormat format;
    CFPropertyListRef plist;
    schema_status_t st;

    *function = NULL;
    *params = NULL;
    if (data == NULL)
        return SCHEMA_MALFORMED;
    if (CFDataGetLength(data) > SCHEMA_MAX_REQUEST_BYTES)
        return SCHEMA_TOO_LARGE;
    if ((st = check_bplist(CFDataGetBytePtr(data), CFDataGetLength(data))) != SCHEMA_OK)
        return st;
    plist = CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, &format, NULL);
    if (plist == NULL || format != kCFPropertyListBinaryFormat_v1_0) {
        if (plist != NULL)
            CFRelease(plist);
        return SCHEMA_MALFORMED;
    }
    st = open_envelope(plist, K_PARAMETERS, true, function, params);
    CFRelease(plist);
    return st;
}

CFDictionaryRef schema_construct_requestv(CFStringRef function_name, CFIndex total_params, va_list ap) {
    return construct(function_name, K_PARAMETERS, total_params, ap);
}

CFDictionaryRef schema_construct_request(CFStringRef function_name, CFIndex total_params, ...) {
    va_list ap;
    CFDictionaryRef result;

    va_start(ap, total_params);
    result = schema_construct_requestv(function_name, total_params, ap);
    va_end(ap);

    return result;
}

CFDictionaryRef schema_construct_resultv(CFStringRef function_name, CFIndex total_values, va_list ap) {
    return construct(function_name, K_RESULT, total_values, ap);
}

CFDictionaryRef schema_construct_result(CFStringRef function_name, CFIndex total_values, ...) {
    va_list ap;
    CFDictionaryRef result;

    va_start(ap, total_values);
    result = schema_construct_resultv(function_name, total_values, ap);
    va_end(ap);

    return result;
}
