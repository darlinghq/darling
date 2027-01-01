#ifndef _Carbon_Dialogs_H_
#define _Carbon_Dialogs_H_

#include <HIToolbox/Events.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/Controls.h>
#include <HIToolbox/TextEdit.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int16_t AlertType;
typedef struct OpaqueDialogPtr* DialogPtr;
typedef DialogPtr DialogRef;

typedef int16_t DialogItemIndex;
typedef int16_t DialogItemIndexZeroBased;
typedef int16_t DialogItemType;

typedef Boolean (*ModalFilterProcPtr)(DialogRef theDialog, EventRecord* theEvent, DialogItemIndex* itemHit);
typedef ModalFilterProcPtr ModalFilterUPP;
typedef void (*UserItemProcPtr)(DialogRef theDialog, DialogItemIndex itemNo);
typedef UserItemProcPtr UserItemUPP;

// The item types of a 'DITL' resource; itemDisable is added to an item that does not report clicks
enum {
	ctrlItem = 4,
	btnCtrl = 0,
	chkCtrl = 1,
	radCtrl = 2,
	resCtrl = 3,
	statText = 8,
	editText = 16,
	iconItem = 32,
	picItem = 64,
	userItem = 0,
	itemDisable = 128
};

enum {
	kButtonDialogItem = ctrlItem + btnCtrl,
	kCheckBoxDialogItem = ctrlItem + chkCtrl,
	kRadioButtonDialogItem = ctrlItem + radCtrl,
	kResourceControlDialogItem = ctrlItem + resCtrl,
	kStaticTextDialogItem = statText,
	kEditTextDialogItem = editText,
	kIconDialogItem = iconItem,
	kPictureDialogItem = picItem,
	kUserDialogItem = userItem,
	kHelpDialogItem = 1,
	kItemDisableBit = itemDisable
};

enum {
	ok = 1,
	cancel = 2,
	kStdOkItemIndex = 1,
	kStdCancelItemIndex = 2
};

enum {
	kStopIcon = 0,
	kNoteIcon = 1,
	kCautionIcon = 2
};

enum {
	kAlertStopAlert = 0,
	kAlertNoteAlert = 1,
	kAlertCautionAlert = 2,
	kAlertPlainAlert = 3
};

// The methods of AppendDITL()
enum {
	overlayDITL = 0,
	appendDITLRight = 1,
	appendDITLBottom = 2
};
typedef int16_t DITLMethod;

enum {
	kStdCFStringAlertVersionOne = 1
};

// The buttons of a standard alert, as item numbers and as the defaultButton and cancelButton of the parameters
enum {
	kAlertStdAlertOKButton = 1,
	kAlertStdAlertCancelButton = 2,
	kAlertStdAlertOtherButton = 3,
	kAlertStdAlertHelpButton = 4
};

enum {
	kStdAlertDoNotDisposeSheet = 1 << 0,
	kStdAlertDoNotAnimateOnDefault = 1 << 1,
	kStdAlertDoNotAnimateOnCancel = 1 << 2,
	kStdAlertDoNotAnimateOnOther = 1 << 3
};

// The button title that stands for the standard one of the button (also the (ConstStringPtr) of StandardAlert())
#define kAlertDefaultOKText ((CFStringRef) -1)
#define kAlertDefaultCancelText ((CFStringRef) -1)
#define kAlertDefaultOtherText ((CFStringRef) -1)

#pragma pack(push, 2)
// StandardAlert(): the titles are Pascal strings ((ConstStringPtr) -1, -2 and -3 for the standard ones)
typedef struct AlertStdAlertParamRec {
	Boolean movable;
	Boolean helpButton;
	ModalFilterUPP filterProc;
	ConstStringPtr defaultText;
	ConstStringPtr cancelText;
	ConstStringPtr otherText;
	SInt16 defaultButton;
	SInt16 cancelButton;
	UInt16 position;
} AlertStdAlertParamRec;
typedef AlertStdAlertParamRec* AlertStdAlertParamPtr;

typedef struct AlertStdCFStringAlertParamRec {
	UInt32 version;
	Boolean movable;
	Boolean helpButton;
	CFStringRef defaultText;
	CFStringRef cancelText;
	CFStringRef otherText;
	SInt16 defaultButton;
	SInt16 cancelButton;
	UInt16 position;
	OptionBits flags;
} AlertStdCFStringAlertParamRec;
typedef AlertStdCFStringAlertParamRec* AlertStdCFStringAlertParamPtr;
#pragma pack(pop)

ModalFilterUPP NewModalFilterUPP(ModalFilterProcPtr userRoutine);
void DisposeModalFilterUPP(ModalFilterUPP userUPP);
Boolean InvokeModalFilterUPP(DialogRef theDialog, EventRecord* theEvent, DialogItemIndex* itemHit, ModalFilterUPP userUPP);
UserItemUPP NewUserItemUPP(UserItemProcPtr userRoutine);
void DisposeUserItemUPP(UserItemUPP userUPP);
void InvokeUserItemUPP(DialogRef theDialog, DialogItemIndex itemNo, UserItemUPP userUPP);

OSStatus GetStandardAlertDefaultParams(AlertStdCFStringAlertParamPtr param, UInt32 version);
OSStatus CreateStandardAlert(AlertType alertType, CFStringRef error, CFStringRef explanation, const AlertStdCFStringAlertParamRec* param, DialogRef* outAlert);
OSStatus RunStandardAlert(DialogRef inAlert, ModalFilterUPP filterProc, DialogItemIndex* outItemHit);
#ifndef __LP64__
typedef Boolean (*ModalFilterYDProcPtr)(DialogRef theDialog, EventRecord* theEvent, short* itemHit, void* yourDataPtr);
typedef ModalFilterYDProcPtr ModalFilterYDUPP;
ModalFilterYDUPP NewModalFilterYDUPP(ModalFilterYDProcPtr userRoutine);
void DisposeModalFilterYDUPP(ModalFilterYDUPP userUPP);
Boolean InvokeModalFilterYDUPP(DialogRef theDialog, EventRecord* theEvent, short* itemHit, void* yourDataPtr, ModalFilterYDUPP userUPP);

OSStatus CreateStandardSheet(AlertType alertType, CFStringRef error, CFStringRef explanation, const AlertStdCFStringAlertParamRec* param,
	EventTargetRef notifyTarget, DialogRef* outSheet);
OSStatus CloseStandardSheet(DialogRef inSheet, UInt32 inResultCommand);
#endif

#ifndef __LP64__
// The Dialog Manager (Macintosh Toolbox Essentials, chapter 6): dialogs and alerts made from 'DLOG', 'ALRT' and
// 'DITL' resources, or from a list of items in memory
OSErr StandardAlert(AlertType inAlertType, ConstStr255Param inError, ConstStr255Param inExplanation, const AlertStdAlertParamRec* inAlertParam, SInt16* outItemHit);
DialogRef NewDialog(void* dStorage, const Rect* boundsRect, ConstStr255Param title, Boolean visible, SInt16 procID, WindowRef behind, Boolean goAwayFlag, SInt32 refCon, Handle items);
// The feature flags of NewFeaturesDialog(), and of a 'dlgx' resource
enum {
	kDialogFlagsUseThemeBackground = 1 << 0,
	kDialogFlagsUseControlHierarchy = 1 << 1,
	kDialogFlagsHandleMovableModal = 1 << 2,
	kDialogFlagsUseThemeControls = 1 << 3
};
DialogRef NewFeaturesDialog(void* inStorage, const Rect* inBoundsRect, ConstStr255Param inTitle, Boolean inIsVisible, SInt16 inProcID, WindowRef inBehind, Boolean inGoAwayFlag, SInt32 inRefCon, Handle inItemListHandle, UInt32 inFlags);
DialogRef NewColorDialog(void* dStorage, const Rect* boundsRect, ConstStr255Param title, Boolean visible, SInt16 procID, WindowRef behind, Boolean goAwayFlag, SInt32 refCon, Handle items);
void AppendDITL(DialogRef theDialog, Handle theHandle, DITLMethod method);
OSErr AppendDialogItemList(DialogRef dialog, SInt16 ditlID, DITLMethod method);
void ShortenDITL(DialogRef theDialog, DialogItemIndex numberItems);
void SelectDialogItemText(DialogRef theDialog, DialogItemIndex strtItem, SInt16 selStart, SInt16 selEnd);
TEHandle GetDialogTextEditHandle(DialogRef dialog);
OSErr GetStdFilterProc(ModalFilterUPP* theProc);
Boolean StdFilterProc(DialogRef theDialog, EventRecord* event, DialogItemIndex* itemHit);
void SetPortDialogPort(DialogRef dialog);
OSStatus SetDialogTracksCursor(DialogRef dialog, Boolean tracks);
SInt16 GetAlertStage(void);
void ResetAlertStage(void);
OSStatus GetDialogItemAsControl(DialogRef inDialog, SInt16 inItemNo, ControlRef* outControl);
OSStatus MoveDialogItem(DialogRef inDialog, SInt16 inItemNo, SInt16 inHoriz, SInt16 inVert);
OSStatus SizeDialogItem(DialogRef inDialog, SInt16 inItemNo, SInt16 inWidth, SInt16 inHeight);
OSStatus AutoSizeDialog(DialogRef inDialog);
OSStatus SetDialogTimeout(DialogRef inDialog, SInt16 inButtonToPress, UInt32 inSecondsToWait);
OSStatus GetDialogTimeout(DialogRef inDialog, SInt16* outButtonToPress, UInt32* outSecondsToWait, UInt32* outSecondsRemaining);
OSStatus SetModalDialogEventMask(DialogRef inDialog, EventMask inMask);
OSStatus GetModalDialogEventMask(DialogRef inDialog, EventMask* outMask);
void DialogCut(DialogRef theDialog);
void DialogCopy(DialogRef theDialog);
void DialogPaste(DialogRef theDialog);
void DialogDelete(DialogRef theDialog);

DialogRef GetNewDialog(SInt16 dialogID, void* dStorage, WindowRef behind);
void DisposeDialog(DialogRef theDialog);
void CloseDialog(DialogRef theDialog);
WindowRef GetDialogWindow(DialogRef dialog);
CGrafPtr GetDialogPort(DialogRef dialog);
DialogRef GetDialogFromWindow(WindowRef window);

void DrawDialog(DialogRef theDialog);
void UpdateDialog(DialogRef theDialog, RgnHandle updateRgn);
void ModalDialog(ModalFilterUPP modalFilter, DialogItemIndex* itemHit);
Boolean IsDialogEvent(const EventRecord* theEvent);
Boolean DialogSelect(const EventRecord* theEvent, DialogRef* theDialog, DialogItemIndex* itemHit);

void GetDialogItem(DialogRef theDialog, DialogItemIndex itemNo, DialogItemType* itemType, Handle* item, Rect* box);
void SetDialogItem(DialogRef theDialog, DialogItemIndex itemNo, DialogItemType itemType, Handle item, const Rect* box);
OSStatus InsertDialogItem(DialogRef theDialog, DialogItemIndex afterItem, DialogItemType itemType, Handle itemHandle, const Rect* box);
OSStatus RemoveDialogItems(DialogRef theDialog, DialogItemIndex itemNo, DialogItemIndex amountToRemove, Boolean disposeItemData);
void GetDialogItemText(Handle item, Str255 text);
void SetDialogItemText(Handle item, ConstStr255Param text);
void HideDialogItem(DialogRef theDialog, DialogItemIndex itemNo);
void ShowDialogItem(DialogRef theDialog, DialogItemIndex itemNo);
DialogItemIndexZeroBased FindDialogItem(DialogRef theDialog, Point thePt);
DialogItemIndex CountDITL(DialogRef theDialog);

OSStatus SetDialogDefaultItem(DialogRef theDialog, DialogItemIndex newItem);
OSStatus SetDialogCancelItem(DialogRef theDialog, DialogItemIndex newItem);
DialogItemIndex GetDialogDefaultItem(DialogRef dialog);
DialogItemIndex GetDialogCancelItem(DialogRef dialog);
DialogItemIndex GetDialogKeyboardFocusItem(DialogRef dialog);
void SetDialogFont(SInt16 fontNum);

void ParamText(ConstStr255Param param0, ConstStr255Param param1, ConstStr255Param param2, ConstStr255Param param3);
void GetParamText(StringPtr param0, StringPtr param1, StringPtr param2, StringPtr param3);
typedef void (*SoundProcPtr)(SInt16 soundNumber);
typedef SoundProcPtr SoundUPP;
void ErrorSound(SoundUPP soundProc);
DialogItemIndex Alert(SInt16 alertID, ModalFilterUPP modalFilter);
DialogItemIndex StopAlert(SInt16 alertID, ModalFilterUPP modalFilter);
DialogItemIndex NoteAlert(SInt16 alertID, ModalFilterUPP modalFilter);
DialogItemIndex CautionAlert(SInt16 alertID, ModalFilterUPP modalFilter);
#endif

#ifdef __cplusplus
}
#endif

#endif
