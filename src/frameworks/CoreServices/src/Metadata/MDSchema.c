#include <CoreServices/MDSchema.h>

// Darling ships no Spotlight schema, so no attribute or content type is known. Per MDSchema.h
// unknown content types and attributes yield NULL; the key values are inferred (value == name).

const CFStringRef kMDAttributeDisplayValues = CFSTR("kMDAttributeDisplayValues");
const CFStringRef kMDAttributeAllValues = CFSTR("kMDAttributeAllValues");
const CFStringRef kMDAttributeReadOnlyValues = CFSTR("kMDAttributeReadOnlyValues");
const CFStringRef kMDAttributeName = CFSTR("kMDAttributeName");
const CFStringRef kMDAttributeType = CFSTR("kMDAttributeType");
const CFStringRef kMDAttributeMultiValued = CFSTR("kMDAttributeMultiValued");

CFDictionaryRef MDSchemaCopyAttributesForContentType(CFStringRef contentTypeUTI) {
	return NULL;
}

CFDictionaryRef MDSchemaCopyMetaAttributesForAttribute(CFStringRef name) {
	return NULL;
}

CFArrayRef MDSchemaCopyAllAttributes(void) {
	return CFArrayCreate(kCFAllocatorSystemDefault, NULL, 0, &kCFTypeArrayCallBacks);
}

CFStringRef MDSchemaCopyDisplayNameForAttribute(CFStringRef name) {
	return NULL;
}

CFStringRef MDSchemaCopyDisplayDescriptionForAttribute(CFStringRef name) {
	return NULL;
}
