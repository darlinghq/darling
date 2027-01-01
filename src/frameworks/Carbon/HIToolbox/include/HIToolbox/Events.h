#ifndef _Carbon_Events_H_
#define _Carbon_Events_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <CoreServices/MacTypes.h>
#include <HIToolbox/CarbonEventsCore.h>

typedef OSType EventParamName;
typedef OSType EventParamType;

void GetKeys(KeyMap theKeys);

// Time since system startup in ticks of 1/60 second.
UInt32 TickCount(void);
void FlushEvents(EventMask a, EventMask b);

OSStatus SetEventMask(EventMask a);


extern UInt8 LMGetKbdType(void);
extern UInt8 LMGetKbdLast(void);
#if !__LP64__
void LMSetKbdLast(UInt8 value);
void LMSetKbdType(UInt8 value);
#endif

enum {
  kVK_ANSI_A                    = 0x00,
  kVK_ANSI_S                    = 0x01,
  kVK_ANSI_D                    = 0x02,
  kVK_ANSI_F                    = 0x03,
  kVK_ANSI_H                    = 0x04,
  kVK_ANSI_G                    = 0x05,
  kVK_ANSI_Z                    = 0x06,
  kVK_ANSI_X                    = 0x07,
  kVK_ANSI_C                    = 0x08,
  kVK_ANSI_V                    = 0x09,
  kVK_ANSI_B                    = 0x0B,
  kVK_ANSI_Q                    = 0x0C,
  kVK_ANSI_W                    = 0x0D,
  kVK_ANSI_E                    = 0x0E,
  kVK_ANSI_R                    = 0x0F,
  kVK_ANSI_Y                    = 0x10,
  kVK_ANSI_T                    = 0x11,
  kVK_ANSI_1                    = 0x12,
  kVK_ANSI_2                    = 0x13,
  kVK_ANSI_3                    = 0x14,
  kVK_ANSI_4                    = 0x15,
  kVK_ANSI_6                    = 0x16,
  kVK_ANSI_5                    = 0x17,
  kVK_ANSI_Equal                = 0x18,
  kVK_ANSI_9                    = 0x19,
  kVK_ANSI_7                    = 0x1A,
  kVK_ANSI_Minus                = 0x1B,
  kVK_ANSI_8                    = 0x1C,
  kVK_ANSI_0                    = 0x1D,
  kVK_ANSI_RightBracket         = 0x1E,
  kVK_ANSI_O                    = 0x1F,
  kVK_ANSI_U                    = 0x20,
  kVK_ANSI_LeftBracket          = 0x21,
  kVK_ANSI_I                    = 0x22,
  kVK_ANSI_P                    = 0x23,
  kVK_ANSI_L                    = 0x25,
  kVK_ANSI_J                    = 0x26,
  kVK_ANSI_Quote                = 0x27,
  kVK_ANSI_K                    = 0x28,
  kVK_ANSI_Semicolon            = 0x29,
  kVK_ANSI_Backslash            = 0x2A,
  kVK_ANSI_Comma                = 0x2B,
  kVK_ANSI_Slash                = 0x2C,
  kVK_ANSI_N                    = 0x2D,
  kVK_ANSI_M                    = 0x2E,
  kVK_ANSI_Period               = 0x2F,
  kVK_ANSI_Grave                = 0x32,
  kVK_ANSI_KeypadDecimal        = 0x41,
  kVK_ANSI_KeypadMultiply       = 0x43,
  kVK_ANSI_KeypadPlus           = 0x45,
  kVK_ANSI_KeypadClear          = 0x47,
  kVK_ANSI_KeypadDivide         = 0x4B,
  kVK_ANSI_KeypadEnter          = 0x4C,
  kVK_ANSI_KeypadMinus          = 0x4E,
  kVK_ANSI_KeypadEquals         = 0x51,
  kVK_ANSI_Keypad0              = 0x52,
  kVK_ANSI_Keypad1              = 0x53,
  kVK_ANSI_Keypad2              = 0x54,
  kVK_ANSI_Keypad3              = 0x55,
  kVK_ANSI_Keypad4              = 0x56,
  kVK_ANSI_Keypad5              = 0x57,
  kVK_ANSI_Keypad6              = 0x58,
  kVK_ANSI_Keypad7              = 0x59,
  kVK_ANSI_Keypad8              = 0x5B,
  kVK_ANSI_Keypad9              = 0x5C
};

// independent of keyboard layout
enum {
  kVK_Return                    = 0x24,
  kVK_Tab                       = 0x30,
  kVK_Space                     = 0x31,
  kVK_Delete                    = 0x33,
  kVK_Escape                    = 0x35,
  kVK_RightCommand              = 0x36,
  kVK_Command                   = 0x37,
  kVK_Shift                     = 0x38,
  kVK_CapsLock                  = 0x39,
  kVK_Option                    = 0x3A,
  kVK_Control                   = 0x3B,
  kVK_RightShift                = 0x3C,
  kVK_RightOption               = 0x3D,
  kVK_RightControl              = 0x3E,
  kVK_Function                  = 0x3F,
  kVK_F17                       = 0x40,
  kVK_VolumeUp                  = 0x48,
  kVK_VolumeDown                = 0x49,
  kVK_Mute                      = 0x4A,
  kVK_F18                       = 0x4F,
  kVK_F19                       = 0x50,
  kVK_F20                       = 0x5A,
  kVK_F5                        = 0x60,
  kVK_F6                        = 0x61,
  kVK_F7                        = 0x62,
  kVK_F3                        = 0x63,
  kVK_F8                        = 0x64,
  kVK_F9                        = 0x65,
  kVK_F11                       = 0x67,
  kVK_F13                       = 0x69,
  kVK_F16                       = 0x6A,
  kVK_F14                       = 0x6B,
  kVK_F10                       = 0x6D,
  kVK_F12                       = 0x6F,
  kVK_F15                       = 0x71,
  kVK_Help                      = 0x72,
  kVK_Home                      = 0x73,
  kVK_PageUp                    = 0x74,
  kVK_ForwardDelete             = 0x75,
  kVK_F4                        = 0x76,
  kVK_End                       = 0x77,
  kVK_F2                        = 0x78,
  kVK_PageDown                  = 0x79,
  kVK_F1                        = 0x7A,
  kVK_LeftArrow                 = 0x7B,
  kVK_RightArrow                = 0x7C,
  kVK_DownArrow                 = 0x7D,
  kVK_UpArrow                   = 0x7E
};

// keys found only on ISO keyboards
enum {
  kVK_ISO_Section               = 0x0A
};

// keys found only on JIS keyboards
enum {
  kVK_JIS_Yen                   = 0x5D,
  kVK_JIS_Underscore            = 0x5E,
  kVK_JIS_KeypadComma           = 0x5F,
  kVK_JIS_Eisu                  = 0x66,
  kVK_JIS_Kana                  = 0x68
};

typedef UInt16 EventModifiers;

// Apple's Events.h lays this out with 2-byte packing; apps pass EventRecords built with that layout. 32-bit: message
// at 2, when at 6, where at 10, modifiers at 14, size 16. LP64: unsigned long is 8 bytes (modifiers at 18, size 20).
#pragma pack(push, 2)
typedef struct EventRecord {
  EventKind what;
  unsigned long message;
  uint32_t when;
  Point where;
  EventModifiers modifiers;
} EventRecord;
#pragma pack(pop)

// Event masks (WaitNextEvent, EventAvail, FlushEvents)
enum {
  mDownMask = 1 << 1,
  mUpMask = 1 << 2,
  keyDownMask = 1 << 3,
  keyUpMask = 1 << 4,
  autoKeyMask = 1 << 5,
  updateMask = 1 << 6,
  diskMask = 1 << 7,
  activMask = 1 << 8,
  networkMask = 1 << 10,
  driverMask = 1 << 11,
  app1Mask = 1 << 12,
  app2Mask = 1 << 13,
  app3Mask = 1 << 14,
  app4Mask = 1 << 15,
  highLevelEventMask = 0x0400,
  osMask = 0x8000,
  everyEvent = 0xFFFF
};

enum {
  nullEvent = 0,
  mouseDown = 1,
  mouseUp = 2,
  keyDown = 3,
  keyUp = 4,
  autoKey = 5,
  updateEvt = 6,
  diskEvt = 7,
  activateEvt = 8,
  osEvt = 15,
  kHighLevelEvent = 23,
};

enum {
  activeFlag = 1 << 0,
  btnState = 1 << 7,
  cmdKey = 1 << 8,
  shiftKey = 1 << 9,
  alphaLock = 1 << 10,
  optionKey = 1 << 11,
  controlKey = 1 << 12,
  rightShiftKey = 1 << 13,
  rightOptionKey = 1 << 14,
  rightControlKey = 1 << 15,
};

enum {
  charCodeMask = 0x000000FF,
  keyCodeMask = 0x0000FF00,
};

// Deprecated. Returns true if the key code of `event` (bits 8-15 of the message) belongs to a
// key that produces the character in the low byte of `test`, as the current layout (US here)
// maps it with the event's Option/Control state. The event kind, Command, Shift and Caps Lock
// do not matter, and neither does the character in the message. Not a Carbon event-queue call.
Boolean IsCmdChar(const EventRecord* event, short test);
// Deprecated. Translates a key code (virtual key in bits 0-6, key-up flag in bit 7, the high byte of
// the event modifiers in bits 8-15) with the 'KCHR' data transData, usually the block returned by
// GetScriptManagerVariable(smKCHRCache). The result has the first character in bits 16-23 (only for
// an accent followed by a character that does not combine with it) and the character in bits 0-7;
// *state holds the dead-key state, 0 when no accent is pending.
UInt32 KeyTranslate(const void* transData, UInt16 keycode, UInt32* state);
// The character codes of the keys that do not produce a printable character
enum {
	kNullCharCode = 0,
	kHomeCharCode = 1,
	kEnterCharCode = 3,
	kEndCharCode = 4,
	kHelpCharCode = 5,
	kBellCharCode = 7,
	kBackspaceCharCode = 8,
	kTabCharCode = 9,
	kLineFeedCharCode = 10,
	kVerticalTabCharCode = 11,
	kPageUpCharCode = 11,
	kFormFeedCharCode = 12,
	kPageDownCharCode = 12,
	kReturnCharCode = 13,
	kFunctionKeyCharCode = 16,
	kCommandCharCode = 17,
	kCheckCharCode = 18,
	kDiamondCharCode = 19,
	kAppleLogoCharCode = 20,
	kEscapeCharCode = 27,
	kClearCharCode = 27,
	kLeftArrowCharCode = 28,
	kRightArrowCharCode = 29,
	kUpArrowCharCode = 30,
	kDownArrowCharCode = 31,
	kSpaceCharCode = 32,
	kDeleteCharCode = 127,
	kBulletCharCode = 165,
	kNonBreakingSpaceCharCode = 202
};

// Returns true if a Command-period or Escape is pending in the event queue.
Boolean CheckEventQueueForUserCancel(void);

#ifndef __LP64__
// The classic Event Manager (32-bit only): events one at a time as EventRecords. (The region of WaitNextEvent() is
// declared as the pointer it is: QuickDraw's header is not included here, as the window system backends that
// only want the key codes of this header also include the headers of X11, which QuickDraw's clash with.)
Boolean GetNextEvent(EventMask eventMask, EventRecord* theEvent);
Boolean WaitNextEvent(EventMask eventMask, EventRecord* theEvent, UInt32 sleep, void* mouseRgn);
Boolean EventAvail(EventMask eventMask, EventRecord* theEvent);
OSErr PostEvent(EventKind eventNum, UInt32 eventMsg);
Boolean Button(void);
Boolean StillDown(void);
Boolean WaitMouseUp(void);
void GetMouse(Point* mouseLoc);
void GetGlobalMouse(Point* globalMouse);
UInt32 GetDblTime(void);
UInt32 LMGetDoubleTime(void);
UInt32 GetCaretTime(void);

// The osEvt message: the high byte tells suspend or resume, mouse moved
enum {
  suspendResumeMessage = 1,
  mouseMovedMessage = 0xFA,
  resumeFlag = 1,
  convertClipboardFlag = 2
};
#endif

#ifdef __cplusplus
}
#endif

#endif
