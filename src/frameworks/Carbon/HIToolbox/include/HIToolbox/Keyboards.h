#ifndef HITOOLBOX_KEYBOARDS_H
#define HITOOLBOX_KEYBOARDS_H

#include "CoreServices/MacTypes.h"
#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif


enum {
	kKeyboardJIS                  = 'JIS ',
	kKeyboardANSI                 = 'ANSI',
	kKeyboardISO                  = 'ISO ',
	kKeyboardUnknown              =  kUnknownType /* ???? */
};

typedef OSType PhysicalKeyboardLayoutType;

extern PhysicalKeyboardLayoutType KBGetLayoutType(SInt16 iKeyboardType);

#if !__LP64__
typedef const struct OpaqueKeyboardLayoutRef* KeyboardLayoutRef;
typedef SInt32 KeyboardLayoutIdentifier;
typedef UInt32 KeyboardLayoutPropertyTag;

enum {
	kKLKCHRData = 0,
	kKLuchrData = 1,
	kKLIdentifier = 2,
	kKLIcon = 3,
	kKLLocalizedName = 4,
	kKLName = 5,
	kKLGroupIdentifier = 6,
	kKLKind = 7,
	kKLLanguageCode = 9,
};
enum {
	kKLKCHRKind = 0,
	kKLuchrKind = 1,
	kKLKCHRuchrKind = 2,
};
enum {
	kKLInvalidParameterErr = -18500,
	kKLInvalidKeyboardLayoutRefErr = -18501,
	kKLKeyboardLayoutNotFoundErr = -18502,
	kKLUnknownPropertyErr = -18503,
	kKLPropertyNotFoundErr = -18504,
};

OSStatus KLGetKeyboardLayoutCount(CFIndex* oCount);
OSStatus KLGetKeyboardLayoutAtIndex(CFIndex iIndex, KeyboardLayoutRef* oKeyboardLayout);
OSStatus KLGetKeyboardLayoutProperty(KeyboardLayoutRef iKeyboardLayout, KeyboardLayoutPropertyTag iPropertyTag, const void** oValue);
OSStatus KLGetKeyboardLayoutWithIdentifier(KeyboardLayoutIdentifier iIdentifier, KeyboardLayoutRef* oKeyboardLayout);
OSStatus KLGetKeyboardLayoutWithName(CFStringRef iName, KeyboardLayoutRef* oKeyboardLayout);
OSStatus KLGetCurrentKeyboardLayout(KeyboardLayoutRef* oKeyboardLayout);
OSStatus KLSetCurrentKeyboardLayout(KeyboardLayoutRef iKeyboardLayout);
#endif

#ifdef __cplusplus
}
#endif

#endif
