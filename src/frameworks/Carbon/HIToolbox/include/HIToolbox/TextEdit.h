#ifndef _HITOOLBOX_TEXTEDIT_H_
#define _HITOOLBOX_TEXTEDIT_H_

#include <CoreServices/CoreServices.h>
#include <QD/QD.h>

#ifdef __cplusplus
extern "C" {
#endif

// The classic TextEdit (32-bit only). The records are laid out as on the 68000: two-byte alignment.
#pragma pack(push, 2)

typedef struct TERec TERec;
typedef TERec* TEPtr;
typedef TEPtr* TEHandle;

typedef SInt16 CharParameter;
typedef Handle CharsHandle;
typedef char* CharsPtr;

enum {
	teJustLeft = 0,
	teJustCenter = 1,
	teJustRight = -1,
	teForceLeft = -2,
	teFlushDefault = 0,
	teCenter = 1,
	teFlushRight = -1,
	teFlushLeft = -2
};

enum {
	fontBit = 0,
	faceBit = 1,
	sizeBit = 2,
	clrBit = 3,
	addSizeBit = 4,
	toggleBit = 5
};

enum {
	doFont = 1,
	doFace = 2,
	doSize = 4,
	doColor = 8,
	doAll = 15,
	addSize = 16,
	doToggle = 32
};

enum {
	EOLHook = 0,
	DRAWHook = 4,
	WIDTHHook = 8,
	HITTESTHook = 12,
	nWIDTHHook = 24,
	TextWidthHook = 28
};

enum {
	intEUC = 1
};

enum {
	teFAutoScroll = 0,
	teFTextBuffering = 1,
	teFOutlineHilite = 2,
	teFInlineInput = 3,
	teFUseWhiteBackground = 4,
	teFUseInlineInput = 5,
	teFInlineInputAutoScroll = 6,
	teFIdleWithEventLoopTimer = 7
};

enum {
	teBitClear = 0,
	teBitSet = 1,
	teBitTest = -1
};

enum {
	teWordSelect = 4,
	teWordDrag = 8,
	teFromFind = 12,
	teFromRecal = 16
};

enum {
	teFind = 0,
	teHighlight = 1,
	teDraw = -1,
	teCaret = -2
};

typedef void (*HighHookProcPtr)(const Rect* r, TEPtr pTE);
typedef Boolean (*EOLHookProcPtr)(char theChar, TEPtr pTE, TEHandle hTE);
typedef void (*CaretHookProcPtr)(const Rect* r, TEPtr pTE);
typedef unsigned short (*WidthHookProcPtr)(unsigned short textLen, unsigned short textOffset, void* textBufferPtr, TEPtr pTE, TEHandle hTE);
typedef unsigned short (*TextWidthHookProcPtr)(unsigned short textLen, unsigned short textOffset, void* textBufferPtr, TEPtr pTE, TEHandle hTE);
typedef unsigned short (*NWidthHookProcPtr)(unsigned short styleRunLen, unsigned short styleRunOffset, short slop, short direction, void* textBufferPtr, short* lineStart, TEPtr pTE, TEHandle hTE);
typedef void (*DrawHookProcPtr)(unsigned short textOffset, unsigned short drawLen, void* textBufferPtr, TEPtr pTE, TEHandle hTE);
typedef Boolean (*HitTestHookProcPtr)(unsigned short styleRunLen, unsigned short styleRunOffset, unsigned short slop, void* textBufferPtr, TEPtr pTE, TEHandle hTE, unsigned short* pixelWidth, unsigned short* charOffset, Boolean* pixelInChar);
typedef void (*TEFindWordProcPtr)(unsigned short currentPos, short caller, TEPtr pTE, TEHandle hTE, unsigned short* wordStart, unsigned short* wordEnd);
typedef void (*TERecalcProcPtr)(TEPtr pTE, unsigned short changeLength, unsigned short* lineStart, unsigned short* firstChar, unsigned short* lastChar);
typedef void (*TEDoTextProcPtr)(TEPtr pTE, unsigned short firstChar, unsigned short lastChar, short selector, GrafPtr* currentGrafPort, short* charPosition);
typedef Boolean (*TEClickLoopProcPtr)(TEPtr pTE);
typedef Boolean (*WordBreakProcPtr)(Ptr text, short charPos);

typedef HighHookProcPtr HighHookUPP;
typedef EOLHookProcPtr EOLHookUPP;
typedef CaretHookProcPtr CaretHookUPP;
typedef WidthHookProcPtr WidthHookUPP;
typedef TextWidthHookProcPtr TextWidthHookUPP;
typedef NWidthHookProcPtr NWidthHookUPP;
typedef DrawHookProcPtr DrawHookUPP;
typedef HitTestHookProcPtr HitTestHookUPP;
typedef TEFindWordProcPtr TEFindWordUPP;
typedef TERecalcProcPtr TERecalcUPP;
typedef TEDoTextProcPtr TEDoTextUPP;
typedef TEClickLoopProcPtr TEClickLoopUPP;
typedef WordBreakProcPtr WordBreakUPP;

#if !__LP64__
HighHookUPP NewHighHookUPP(HighHookProcPtr userRoutine);
void DisposeHighHookUPP(HighHookUPP userUPP);
void InvokeHighHookUPP(const Rect* r, TEPtr pTE, HighHookUPP userUPP);

EOLHookUPP NewEOLHookUPP(EOLHookProcPtr userRoutine);
void DisposeEOLHookUPP(EOLHookUPP userUPP);
Boolean InvokeEOLHookUPP(char theChar, TEPtr pTE, TEHandle hTE, EOLHookUPP userUPP);

CaretHookUPP NewCaretHookUPP(CaretHookProcPtr userRoutine);
void DisposeCaretHookUPP(CaretHookUPP userUPP);
void InvokeCaretHookUPP(const Rect* r, TEPtr pTE, CaretHookUPP userUPP);

WidthHookUPP NewWidthHookUPP(WidthHookProcPtr userRoutine);
void DisposeWidthHookUPP(WidthHookUPP userUPP);
unsigned InvokeWidthHookUPP(unsigned short textLen, unsigned short textOffset, void* textBufferPtr, TEPtr pTE, TEHandle hTE,
	WidthHookUPP userUPP);

TextWidthHookUPP NewTextWidthHookUPP(TextWidthHookProcPtr userRoutine);
void DisposeTextWidthHookUPP(TextWidthHookUPP userUPP);
unsigned InvokeTextWidthHookUPP(unsigned short textLen, unsigned short textOffset, void* textBufferPtr, TEPtr pTE,
	TEHandle hTE, TextWidthHookUPP userUPP);

NWidthHookUPP NewNWidthHookUPP(NWidthHookProcPtr userRoutine);
void DisposeNWidthHookUPP(NWidthHookUPP userUPP);
unsigned InvokeNWidthHookUPP(unsigned short styleRunLen, unsigned short styleRunOffset, short slop, short direction,
	void* textBufferPtr, short* lineStart, TEPtr pTE, TEHandle hTE, NWidthHookUPP userUPP);

DrawHookUPP NewDrawHookUPP(DrawHookProcPtr userRoutine);
void DisposeDrawHookUPP(DrawHookUPP userUPP);
void InvokeDrawHookUPP(unsigned short textOffset, unsigned short drawLen, void* textBufferPtr, TEPtr pTE, TEHandle hTE,
	DrawHookUPP userUPP);

HitTestHookUPP NewHitTestHookUPP(HitTestHookProcPtr userRoutine);
void DisposeHitTestHookUPP(HitTestHookUPP userUPP);
Boolean InvokeHitTestHookUPP(unsigned short styleRunLen, unsigned short styleRunOffset, unsigned short slop,
	void* textBufferPtr, TEPtr pTE, TEHandle hTE, unsigned short* pixelWidth, unsigned short* charOffset, Boolean* pixelInChar,
	HitTestHookUPP userUPP);

TEFindWordUPP NewTEFindWordUPP(TEFindWordProcPtr userRoutine);
void DisposeTEFindWordUPP(TEFindWordUPP userUPP);
void InvokeTEFindWordUPP(unsigned short currentPos, short caller, TEPtr pTE, TEHandle hTE, unsigned short* wordStart,
	unsigned short* wordEnd, TEFindWordUPP userUPP);

TERecalcUPP NewTERecalcUPP(TERecalcProcPtr userRoutine);
void DisposeTERecalcUPP(TERecalcUPP userUPP);
void InvokeTERecalcUPP(TEPtr pTE, unsigned short changeLength, unsigned short* lineStart, unsigned short* firstChar,
	unsigned short* lastChar, TERecalcUPP userUPP);

TEDoTextUPP NewTEDoTextUPP(TEDoTextProcPtr userRoutine);
void DisposeTEDoTextUPP(TEDoTextUPP userUPP);
void InvokeTEDoTextUPP(TEPtr pTE, unsigned short firstChar, unsigned short lastChar, short selector,
	GrafPtr* currentGrafPort, short* charPosition, TEDoTextUPP userUPP);

TEClickLoopUPP NewTEClickLoopUPP(TEClickLoopProcPtr userRoutine);
void DisposeTEClickLoopUPP(TEClickLoopUPP userUPP);
Boolean InvokeTEClickLoopUPP(TEPtr pTE, TEClickLoopUPP userUPP);

#endif

struct TERec {
	Rect destRect;
	Rect viewRect;
	Rect selRect;
	short lineHeight;
	short fontAscent;
	Point selPoint;
	short selStart;
	short selEnd;
	short active;
	WordBreakUPP wordBreak;
	TEClickLoopUPP clickLoop;
	long clickTime;
	short clickLoc;
	long caretTime;
	short caretState;
	short just;
	short teLength;
	Handle hText;
	long hDispatchRec;
	short clikStuff;
	short crOnly;
	short txFont;
	unsigned char txFace;
	short txMode;
	short txSize;
	GrafPtr inPort;
	HighHookUPP highHook;
	CaretHookUPP caretHook;
	short nLines;
	short lineStarts[16001];
};

typedef struct TextStyle {
	short tsFont;
	unsigned char tsFace;
	short tsSize;
	RGBColor tsColor;
} TextStyle;
typedef TextStyle* TextStylePtr;
typedef TextStylePtr* TextStyleHandle;

typedef struct StyleRun {
	short startChar;
	short styleIndex;
} StyleRun;

typedef struct STElement {
	short stCount;
	short stHeight;
	short stAscent;
	short stFont;
	unsigned char stFace;
	short stSize;
	RGBColor stColor;
} STElement;
typedef STElement TEStyleTable[1777];
typedef STElement* STPtr;
typedef STPtr* STHandle;

typedef struct NullStRec {
	long teReserved;
	struct StScrpRec** nullScrap;
} NullStRec;
typedef NullStRec* NullStPtr;

typedef struct TEStyleRec {
	short nRuns;
	short nStyles;
	STHandle styleTab;
	Handle lhTab;
	long teRefCon;
	NullStPtr nullStyle;
	StyleRun runs[8001];
} TEStyleRec;
typedef TEStyleRec* TEStylePtr;
typedef TEStylePtr* TEStyleHandle;

typedef struct ScrpSTElement {
	long scrpStartChar;
	short scrpHeight;
	short scrpAscent;
	short scrpFont;
	unsigned char scrpFace;
	short scrpSize;
	RGBColor scrpColor;
} ScrpSTElement;
typedef ScrpSTElement ScrpSTTable[1601];

typedef struct StScrpRec {
	short scrpNStyles;
	ScrpSTTable scrpStyleTab;
} StScrpRec;
typedef StScrpRec* StScrpPtr;
typedef StScrpPtr* StScrpHandle;

#pragma pack(pop)

enum {
	intEOLHook = 0,
	intDrawHook = 1,
	intWidthHook = 2,
	intHitTestHook = 3,
	intNWidthHook = 6,
	intTextWidthHook = 7,
	intInlineInputTSMTEPreUpdateHook = 8,
	intInlineInputTSMTEPostUpdateHook = 9
};

#ifndef __LP64__
void TEInit(void);
TEHandle TENew(const Rect* destRect, const Rect* viewRect);
TEHandle TEStyleNew(const Rect* destRect, const Rect* viewRect);
TEStyleHandle TEGetStyleHandle(TEHandle hTE);
void TESetStyleHandle(TEStyleHandle theHandle, TEHandle hTE);
StScrpHandle TEGetStyleScrapHandle(TEHandle hTE);
void TEStylePaste(TEHandle hTE);
void TEUseStyleScrap(SInt32 rangeStart, SInt32 rangeEnd, StScrpHandle newStyles, Boolean fRedraw, TEHandle hTE);
void TECustomHook(short which, void** addr, TEHandle hTE);
void TEStyleInsert(const void* text, SInt32 length, StScrpHandle hST, TEHandle hTE);
void TEDispose(TEHandle hTE);
void TESetText(const void* text, SInt32 length, TEHandle hTE);
CharsHandle TEGetText(TEHandle hTE);
void TEIdle(TEHandle hTE);
void TESetSelect(SInt32 selStart, SInt32 selEnd, TEHandle hTE);
void TEActivate(TEHandle hTE);
void TEDeactivate(TEHandle hTE);
void TEKey(CharParameter key, TEHandle hTE);
void TECut(TEHandle hTE);
void TECopy(TEHandle hTE);
void TEPaste(TEHandle hTE);
void TEDelete(TEHandle hTE);
void TEInsert(const void* text, SInt32 length, TEHandle hTE);
void TESetAlignment(SInt16 just, TEHandle hTE);
void TEUpdate(const Rect* rUpdate, TEHandle hTE);
void TETextBox(const void* text, SInt32 length, const Rect* box, SInt16 just);
void TEScroll(SInt16 dh, SInt16 dv, TEHandle hTE);
void TEPinScroll(SInt16 dh, SInt16 dv, TEHandle hTE);
void TESelView(TEHandle hTE);
void TEAutoView(Boolean fAuto, TEHandle hTE);
void TECalText(TEHandle hTE);
SInt16 TEGetOffset(Point pt, TEHandle hTE);
Point TEGetPoint(SInt16 offset, TEHandle hTE);
void TEClick(Point pt, Boolean fExtend, TEHandle hTE);
OSErr TEFromScrap(void);
OSErr TEToScrap(void);
Handle TEScrapHandle(void);
Handle TEGetScrapHandle(void);
void TESetScrapHandle(Handle value);
TEDoTextUPP TEGetDoTextHook(void);
void TESetDoTextHook(TEDoTextUPP value);
TERecalcUPP TEGetRecalcHook(void);
void TESetRecalcHook(TERecalcUPP value);
TEFindWordUPP TEGetFindWordHook(void);
void TESetFindWordHook(TEFindWordUPP value);
SInt32 TEGetScrapLength(void);
void TESetScrapLength(SInt32 length);
OSErr TEGetHiliteRgn(RgnHandle region, TEHandle hTE);
SInt32 TEGetHeight(SInt32 endLine, SInt32 startLine, TEHandle hTE);
void TESetWordBreak(WordBreakUPP wBrkProc, TEHandle hTE);
void TESetClickLoop(TEClickLoopUPP clikProc, TEHandle hTE);
void TESetStyle(short mode, const TextStyle* newStyle, Boolean fRedraw, TEHandle hTE);
void TEReplaceStyle(short mode, const TextStyle* oldStyle, const TextStyle* newStyle, Boolean fRedraw, TEHandle hTE);
void TEGetStyle(short offset, TextStyle* theStyle, short* lineHeight, short* fontAscent, TEHandle hTE);
Boolean TEContinuousStyle(short* mode, TextStyle* aStyle, TEHandle hTE);
SInt32 TENumStyles(SInt32 rangeStart, SInt32 rangeEnd, TEHandle hTE);
SInt16 TEFeatureFlag(SInt16 feature, SInt16 action, TEHandle hTE);
#endif

#ifdef __cplusplus
}
#endif

#endif // _HITOOLBOX_TEXTEDIT_H_
