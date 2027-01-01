#ifndef _Carbon_TextServices_H_
#define _Carbon_TextServices_H_

#include <CoreServices/MacTypes.h>
#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/Events.h>
#include <CoreServices/CoreServices.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/Menus.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueTSMDocumentID* TSMDocumentID;
typedef OSType InterfaceTypeList[1];
typedef OSType TSMDocumentPropertyTag;

// Document properties with a meaning of their own
enum {
    // a CFArrayRef of the input sources the document may be typed with
    kTSMDocumentEnabledInputSourcesPropertyTag = 'enis',
};

OSErr NewTSMDocument(short numOfInterface, InterfaceTypeList supportedInterfaces, TSMDocumentID* idocID, long refcon);
OSErr DeleteTSMDocument(TSMDocumentID idocID);
OSErr ActivateTSMDocument(TSMDocumentID idocID);
OSErr DeactivateTSMDocument(TSMDocumentID idocID);
TSMDocumentID TSMGetActiveDocument(void);

OSErr UseInputWindow(TSMDocumentID idocID, Boolean useWindow);

OSStatus TSMSetDocumentProperty(TSMDocumentID docID, TSMDocumentPropertyTag propertyTag, UInt32 propertySize, const void *propertyData);
OSStatus TSMGetDocumentProperty(TSMDocumentID docID, TSMDocumentPropertyTag propertyTag, UInt32 bufferSize, UInt32 *actualSize, void *propertyBuffer);
OSStatus TSMRemoveDocumentProperty(TSMDocumentID docID, TSMDocumentPropertyTag propertyTag);

// The Text Services Manager without text services (Inside Macintosh: Text, "Text Services Manager Reference")
typedef struct ScriptLanguageRecord {
    ScriptCode fScript;
    LangCode fLanguage;
} ScriptLanguageRecord;

typedef struct TextServiceInfo {
    Component fComponent;
    Str255 fItemName;
} TextServiceInfo;

typedef struct TextServiceList {
    short fTextServiceCount;
    TextServiceInfo fServices[1];
} TextServiceList, *TextServiceListPtr, **TextServiceListHandle;

OSErr InitTSMAwareApplication(void);
OSErr CloseTSMAwareApplication(void);
Boolean TSMEvent(EventRecord* event);
Boolean TSMMenuSelect(long menuResult);
Boolean SetTSMCursor(Point mousePos);
OSErr FixTSMDocument(TSMDocumentID idocID);
OSErr GetServiceList(short numOfInterface, const OSType* supportedInterfaceTypes, TextServiceListHandle* serviceInfo, long* seedValue);
OSErr OpenTextService(TSMDocumentID idocID, Component aComponent, ComponentInstance* aComponentInstance);
OSErr CloseTextService(TSMDocumentID idocID, ComponentInstance aComponentInstance);
OSErr SetDefaultInputMethod(Component ts, ScriptLanguageRecord* slRecordPtr);
OSErr GetDefaultInputMethod(Component* ts, ScriptLanguageRecord* slRecordPtr);
OSErr SetTextServiceLanguage(ScriptLanguageRecord* slRecordPtr);
OSErr GetTextServiceLanguage(ScriptLanguageRecord* slRecordPtr);

#if !__LP64__
typedef OSType TSMDocumentInterfaceType;
typedef OSType TextServiceClass;
typedef OSType TextServicePropertyTag;
typedef SInt32 TextServicePropertyValue;

enum {
    kTextService = 'tsvc',
    kTextServiceDocumentInterfaceType = kTextService,
    kTSMTEDocumentInterfaceType = 'tmTE',
    kUnicodeDocumentInterfaceType = 'udoc',
    kUnicodeDocument = kUnicodeDocumentInterfaceType,
    kKeyboardInputMethodClass = 'inpm',
    kInkInputMethodClass = 'ink ',
    kCharacterPaletteInputMethodClass = 'cplt',
    kSpeechInputMethodClass = 'voic',
    kOCRInputMethodClass = 'ocr ',
    kUnknownLanguage = 0xFFFF,
    kUnknownScript = 0xFFFF,
    kNeutralScript = 0xFFFF,
    bScriptMask = 0x00007F00,
    bLanguageMask = 0x000000FF,
    bScriptLanguageMask = bScriptMask | bLanguageMask,
    kTextServiceJaTypingMethodPropertyTag = 'jtyp',
    kTextServiceInputModePropertyTag = 'imim',
    kIMJaTypingMethodProperty = kTextServiceJaTypingMethodPropertyTag,
    kIMJaTypingMethodRoman = 'roma',
    kIMJaTypingMethodKana = 'kana'
};

enum {
    kCMGetScriptLangSupport = 1,
    kCMInitiateTextService = 2,
    kCMTerminateTextService = 3,
    kCMActivateTextService = 4,
    kCMDeactivateTextService = 5,
    kCMTextServiceEvent = 6,
    kCMTextServiceEventRef = kCMTextServiceEvent,
    kCMGetTextServiceMenu = 7,
    kCMTextServiceMenuSelect = 8,
    kCMFixTextService = 9,
    kCMSetTextServiceCursor = 10,
    kCMHidePaletteWindows = 11,
    kCMGetTextServiceProperty = 12,
    kCMSetTextServiceProperty = 13,
    kCMUCTextServiceEvent = 14,
    kCMCopyTextServiceInputModeList = 15,
    kCMInputModePaletteItemHit = 16,
    kCMGetInputModePaletteMenu = 17
};

#pragma pack(push, 2)
typedef struct ScriptLanguageSupport {
    short fScriptLanguageCount;
    ScriptLanguageRecord fScriptLanguageArray[1];
} ScriptLanguageSupport;
typedef ScriptLanguageSupport* ScriptLanguageSupportPtr;
typedef ScriptLanguageSupportPtr* ScriptLanguageSupportHandle;
#pragma pack(pop)

#define kTSInputModePaletteItemTypeKey CFSTR("tsInputModePaletteItemTypeKey")
#define kTSInputModePaletteItemIconKey CFSTR("tsInputModePaletteItemIconKey")
#define kTSInputModePaletteItemAltIconKey CFSTR("tsInputModePaletteItemAltIconKey")
#define kTSInputModePaletteItemStateKey CFSTR("tsInputModePaletteItemStateKey")
#define kTSInputModePaletteItemEnabledKey CFSTR("tsInputModePaletteItemEnabledKey")
#define kTSInputModePaletteItemIDKey CFSTR("tsInputModePaletteItemIDKey")
#define kTSInputModePaletteItemTitleKey CFSTR("tsInputModePaletteItemTitleKey")
#define kTSInputModePaletteItemKeyEquivalentKey CFSTR("tsInputModePaletteItemKeyEquivalentKey")
#define kTSInputModePaletteItemKeyEquivalentModifiersKey CFSTR("tsInputModePaletteItemKeyEquivalentModifiersKey")

OSStatus TSMSetInlineInputRegion(TSMDocumentID inTSMDocument, WindowRef inWindow, RgnHandle inRegion);
ComponentResult GetScriptLanguageSupport(ComponentInstance ts, ScriptLanguageSupportHandle* scriptHdl);
ComponentResult InitiateTextService(ComponentInstance ts);
ComponentResult TerminateTextService(ComponentInstance ts);
ComponentResult ActivateTextService(ComponentInstance ts);
ComponentResult DeactivateTextService(ComponentInstance ts);
ComponentResult GetTextServiceMenu(ComponentInstance ts, MenuRef* serviceMenu);
ComponentResult TextServiceEventRef(ComponentInstance ts, EventRef event);
ComponentResult FixTextService(ComponentInstance ts);
ComponentResult HidePaletteWindows(ComponentInstance ts);
ComponentResult GetTextServiceProperty(ComponentInstance ts, TextServicePropertyTag inPropertyTag, TextServicePropertyValue* outPropertyValue);
ComponentResult SetTextServiceProperty(ComponentInstance ts, TextServicePropertyTag inPropertyTag, TextServicePropertyValue inPropertyValue);
ComponentResult CopyTextServiceInputModeList(ComponentInstance ts, CFDictionaryRef* outInputModes);
OSStatus GetDefaultInputMethodOfClass(Component* aComp, ScriptLanguageRecord* slRecPtr, TextServiceClass tsClass);
OSStatus SetDefaultInputMethodOfClass(Component aComp, ScriptLanguageRecord* slRecPtr, TextServiceClass tsClass);
void TSMInputModePaletteLoadButtons(CFArrayRef paletteButtonsArray);
void TSMInputModePaletteUpdateButtons(CFArrayRef paletteButtonsArray);
ComponentResult InputModePaletteItemHit(ComponentInstance inInstance, UInt32 inItemID, UInt32 inItemState);
ComponentResult GetInputModePaletteMenu(ComponentInstance inInstance, UInt32 inItemID, CFArrayRef* outMenuItemsArray);

OSErr SendAEFromTSMComponent(const AppleEvent* theAppleEvent, AppleEvent* reply, AESendMode sendMode,
	AESendPriority sendPriority, long timeOutInTicks, AEIdleUPP idleProc, AEFilterUPP filterProc);
OSStatus SendTextInputEvent(EventRef inEvent);
Boolean TSMCopyInputMethodEnabledInputModes(Component inComponent, CFArrayRef* outInputModeArray);
OSStatus TSMSelectInputMode(Component inComponent, CFStringRef inInputMode);
OSStatus SelectTextService(Component aComp);
OSStatus DeselectTextService(Component aComp);
Boolean IsTextServiceSelected(Component aComp);
#endif

UInt32 TSMGetDeadKeyState(void);
void TSMSetDeadKeyState(UInt32 state);
OSStatus TSMProcessRawKeyCode(EventRef event);

#ifdef __cplusplus
}
#endif

#endif
