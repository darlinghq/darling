#ifndef _Carbon_Scrap_H_
#define _Carbon_Scrap_H_

#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/CoreServices.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueScrapRef* ScrapRef;
typedef uint32_t ScrapFlavorType;
typedef uint32_t ScrapFlavorFlags;

#pragma pack(push, 2)
struct ScrapFlavorInfo {
	ScrapFlavorType flavorType;
	ScrapFlavorFlags flavorFlags;
};
typedef struct ScrapFlavorInfo ScrapFlavorInfo;
#pragma pack(pop)

enum {
	kScrapFlavorTypeUnicode = 'utxt',
	kScrapFlavorTypeText = 'TEXT',
	kScrapFlavorTypeTextStyle = 'styl',
	kScrapFlavorTypeUnicodeStyle = 'ustl',
	kScrapFlavorTypePicture = 'PICT',
	kScrapFlavorTypeMovie = 'moov'
};

enum {
	kScrapFlavorMaskNone = 0x00000000,
	kScrapFlavorMaskSenderOnly = 0x00000001,
	kScrapFlavorMaskTranslated = 0x00000002
};

enum {
	kScrapFlavorSizeUnknown = -1
};

enum {
	kScrapGetNamedScrap = 0,
	kScrapClearNamedScrap = 0x00000001
};

// The result codes (noTypeErr, badScrapRefErr, ...) are in CarbonCore/MacErrors.h

#define kScrapRefNone ((ScrapRef) NULL)
#define kScrapClipboardScrap CFSTR("com.apple.scrap.clipboard")

#ifndef __LP64__
OSStatus GetCurrentScrap(ScrapRef* scrap);
OSStatus ClearCurrentScrap(void);
OSStatus ClearScrap(ScrapRef* inOutScrap);
OSStatus GetScrapByName(CFStringRef name, OptionBits options, ScrapRef* scrap);
OSStatus GetScrapFlavorFlags(ScrapRef scrap, ScrapFlavorType flavorType, ScrapFlavorFlags* flavorFlags);
OSStatus GetScrapFlavorSize(ScrapRef scrap, ScrapFlavorType flavorType, Size* byteCount);
OSStatus GetScrapFlavorData(ScrapRef scrap, ScrapFlavorType flavorType, Size* byteCount, void* destination);
OSStatus PutScrapFlavor(ScrapRef scrap, ScrapFlavorType flavorType, ScrapFlavorFlags flavorFlags, Size flavorSize, const void* flavorData);
OSStatus GetScrapFlavorCount(ScrapRef scrap, UInt32* infoCount);
OSStatus GetScrapFlavorInfoList(ScrapRef scrap, UInt32* infoCount, ScrapFlavorInfo info[]);
OSStatus CallInScrapPromises(void);
OSStatus LoadScrap(void);
OSStatus UnloadScrap(void);

typedef OSStatus (*ScrapPromiseKeeperProcPtr)(ScrapRef scrap, ScrapFlavorType flavorType, void* userData);
typedef ScrapPromiseKeeperProcPtr ScrapPromiseKeeperUPP;
ScrapPromiseKeeperUPP NewScrapPromiseKeeperUPP(ScrapPromiseKeeperProcPtr userRoutine);
void DisposeScrapPromiseKeeperUPP(ScrapPromiseKeeperUPP userUPP);
OSStatus InvokeScrapPromiseKeeperUPP(ScrapRef scrap, ScrapFlavorType flavorType, void* userData, ScrapPromiseKeeperUPP userUPP);
OSStatus SetScrapPromiseKeeper(ScrapRef scrap, ScrapPromiseKeeperUPP upp, const void* userData);

#endif

#ifdef __cplusplus
}
#endif

#endif
