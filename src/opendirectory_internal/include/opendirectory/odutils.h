#ifndef ODUTILS_H
#define ODUTILS_H

#include <stdio.h>
#include <stdarg.h>
#include <uuid/uuid.h>
#include <CoreFoundation/CoreFoundation.h>

extern const uuid_t kODNullUUID;

extern const int eODCustomCallConfigureGetAuthRef;
extern const int eODCustomCallConfigureDestroyAuthRef;

extern const int eODCustomCallSearchSetCustomNodeList;
extern const int eODCustomCallSearchSetPolicyAutomatic;
extern const int eODCustomCallSearchSetPolicyLocalOnly;
extern const int eODCustomCallSearchSetPolicyCustom;

/*
 * Darling-defined wire schema between libOpenDirectory and opendirectoryd; it makes no claim of
 * compatibility with macOS. A request is the binary plist
 *   {version: 1, function: <string>, parameters: [..]}
 * and a reply is {version: 1, function: <string>, result: [..]}. Binary plists cannot hold CFNull,
 * so NULL travels as the one-key dictionary {kODSchemaNull: true}; a caller dictionary of exactly
 * that shape is refused on construction so the mapping stays one to one.
 */
#define SCHEMA_VERSION 1
#define SCHEMA_MAX_REQUEST_BYTES (64 * 1024)
#define SCHEMA_MAX_VALUES 256   /* per array or dictionary, parameters included */
#define SCHEMA_MAX_STRING 1024  /* UTF-8 bytes, dictionary keys included */
#define SCHEMA_MAX_DEPTH 8
#define SCHEMA_MAX_OBJECTS 1024  /* objects in a request plist, bounds the parser's recursion */

typedef enum {
    SCHEMA_OK = 0,
    SCHEMA_MALFORMED,    /* not the envelope above, or a value type a plist cannot carry */
    SCHEMA_BAD_VERSION,  /* well formed, other version */
    SCHEMA_TOO_LARGE,    /* a cap above exceeded */
} schema_status_t;

/*
 * Daemon side. Parses and validates a request (binary plist only). On SCHEMA_OK, *function and
 * *params are retained and owned by the caller and NULL values are kCFNull; otherwise both are NULL.
 * The daemon maps any status other than SCHEMA_OK, and an unknown function, to
 * kODErrorPluginOperationNotSupported with an info string.
 */
schema_status_t schema_deconstruct_request(CFDataRef data, CFStringRef *function, CFArrayRef *params);
/* Reply dictionary for schema_deconstruct_result; NULL (never a partial reply) when the values do not fit. */
CFDictionaryRef schema_construct_resultv(CFStringRef function_name, CFIndex total_values, va_list ap);
CFDictionaryRef schema_construct_result(CFStringRef function_name, CFIndex total_values, ...);

/* Borrowed value of a deconstructed array; NULL for NULL, kCFNull or an index out of range. */
void *schema_get_value_at_index(CFArrayRef value, int index);
/* Client side. On any failure *function_name (may be NULL) and *response are NULL; otherwise retained. */
void schema_deconstruct_result(CFDictionaryRef dict, CFStringRef *function_name, CFArrayRef *response);
/* Request dictionary, or NULL when a value is not a plist type, or exceeds a cap above. NULL arguments become CFNull. */
CFDictionaryRef schema_construct_requestv(CFStringRef function_name, CFIndex total_params, va_list ap);
CFDictionaryRef schema_construct_request(CFStringRef function_name, CFIndex total_params, ...);

#endif
