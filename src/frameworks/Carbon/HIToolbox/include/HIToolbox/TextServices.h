#ifndef _Carbon_TextServices_H_
#define _Carbon_TextServices_H_

#include <CoreServices/MacTypes.h>
#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/Events.h>
#include <CoreServices/CoreServices.h>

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

UInt32 TSMGetDeadKeyState(void);
void TSMSetDeadKeyState(UInt32 state);
OSStatus TSMProcessRawKeyCode(EventRef event);

#ifdef __cplusplus
}
#endif

#endif
