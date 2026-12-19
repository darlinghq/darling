#ifndef _CS_MDSCHEMA_H_
#define _CS_MDSCHEMA_H_

#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

extern const CFStringRef kMDAttributeDisplayValues;
extern const CFStringRef kMDAttributeAllValues;
extern const CFStringRef kMDAttributeReadOnlyValues;
extern const CFStringRef kMDAttributeName;
extern const CFStringRef kMDAttributeType;
extern const CFStringRef kMDAttributeMultiValued;

CFDictionaryRef MDSchemaCopyAttributesForContentType(CFStringRef contentTypeUTI);
CFDictionaryRef MDSchemaCopyMetaAttributesForAttribute(CFStringRef name);
CFArrayRef MDSchemaCopyAllAttributes(void);
CFStringRef MDSchemaCopyDisplayNameForAttribute(CFStringRef name);
CFStringRef MDSchemaCopyDisplayDescriptionForAttribute(CFStringRef name);

#ifdef __cplusplus
}
#endif

#endif
