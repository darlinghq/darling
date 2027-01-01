#ifndef _HITOOLBOX_LISTS_H_
#define _HITOOLBOX_LISTS_H_

#include <CoreServices/CoreServices.h>
#include <QD/QD.h>

#include <HIToolbox/HIObject.h>
#include <HIToolbox/Controls.h>
#include <HIToolbox/Events.h>
#include <HIToolbox/MacWindows.h>

#pragma pack(push, 2)

#ifdef __cplusplus
extern "C" {
#endif

typedef Point Cell;
typedef Rect ListBounds;
typedef char DataArray[32001];
typedef char* DataPtr;
typedef DataPtr* DataHandle;
typedef CALLBACK_API(short, ListSearchProcPtr)(Ptr aPtr, Ptr bPtr, short aLen, short bLen);
typedef CALLBACK_API( Boolean , ListClickLoopProcPtr )(void);
typedef STACK_UPP_TYPE(ListSearchProcPtr) ListSearchUPP;
typedef STACK_UPP_TYPE(ListClickLoopProcPtr) ListClickLoopUPP;

struct ListRec {
	Rect rView;
	GrafPtr port;
	Point indent;
	Point cellSize;
	ListBounds visible;
	ControlRef vScroll;
	ControlRef hScroll;
	SInt8 selFlags;
	Boolean lActive;
	SInt8 lReserved;
	SInt8 listFlags;
	long clikTime;
	Point clikLoc;
	Point mouseLoc;
	ListClickLoopUPP lClickLoop;
	Cell lastClick;
	long refCon;
	Handle listDefProc;
	Handle userHandle;
	ListBounds dataBounds;
	DataHandle cells;
	short maxIndex;
	short cellArray[1];
};
typedef struct ListRec ListRec;
typedef ListRec* ListPtr;
typedef ListPtr* ListHandle;

typedef CALLBACK_API(void, ListDefProcPtr)(short message, Boolean selected, Rect* cellRect, Cell theCell, short dataOffset, short dataLen, ListHandle theList);
typedef ListDefProcPtr ListDefUPP;

// What a list definition is told
enum {
	lInitMsg = 0,
	lDrawMsg = 1,
	lHiliteMsg = 2,
	lCloseMsg = 3
};

// The flags of a list (listFlags) and of how cells are selected (selFlags)
enum {
	lDoHAutoscrollBit = 0,
	lDoVAutoscrollBit = 1,
	lDrawingModeOffBit = 3,
	lDoHAutoscroll = 1,
	lDoVAutoscroll = 2,
	lDrawingModeOff = 8
};

enum {
	lOnlyOneBit = 7,
	lExtendDragBit = 6,
	lNoDisjointBit = 5,
	lNoExtendBit = 4,
	lNoRectBit = 3,
	lUseSenseBit = 2,
	lNoNilHiliteBit = 1,
	lOnlyOne = -128,
	lExtendDrag = 64,
	lNoDisjoint = 32,
	lNoExtend = 16,
	lNoRect = 8,
	lUseSense = 4,
	lNoNilHilite = 2
};

enum {
	kListDefProcPtr = 0,
	kListDefUserProcType = kListDefProcPtr,
	kListDefStandardTextType = 1,
	kListDefStandardIconType = 2
};

typedef UInt32 ListDefType;

typedef struct ListDefSpec {
	ListDefType defType;
	union {
		ListDefUPP userProc;
	} u;
} ListDefSpec;
typedef ListDefSpec* ListDefSpecPtr;

ListHandle LNew(const Rect* rView, const ListBounds* dataBounds, Point cSize, short theProc, WindowRef theWindow, Boolean drawIt, Boolean hasGrow, Boolean scrollHoriz, Boolean scrollVert);
OSStatus CreateCustomList(const Rect* rView, const ListBounds* dataBounds, Point cellSize, const ListDefSpec* theSpec, WindowRef theWindow, Boolean drawIt, Boolean hasGrow, Boolean scrollHoriz, Boolean scrollVert, ListHandle* outList);
OSStatus RegisterListDefinition(SInt16 inResID, ListDefSpecPtr inDefSpec);
void LDispose(ListHandle lHandle);

short LAddColumn(short count, short colNum, ListHandle lHandle);
short LAddRow(short count, short rowNum, ListHandle lHandle);
void LDelColumn(short count, short colNum, ListHandle lHandle);
void LDelRow(short count, short rowNum, ListHandle lHandle);

void LAddToCell(const void* dataPtr, short dataLen, Cell theCell, ListHandle lHandle);
void LClrCell(Cell theCell, ListHandle lHandle);
void LGetCell(void* dataPtr, short* dataLen, Cell theCell, ListHandle lHandle);
void LSetCell(const void* dataPtr, short dataLen, Cell theCell, ListHandle lHandle);
void LGetCellDataLocation(short* offset, short* len, Cell theCell, ListHandle lHandle);

Boolean LGetSelect(Boolean next, Cell* theCell, ListHandle lHandle);
void LSetSelect(Boolean setIt, Cell theCell, ListHandle lHandle);
Boolean LNextCell(Boolean hNext, Boolean vNext, Cell* theCell, ListHandle lHandle);
Cell LLastClick(ListHandle lHandle);
Boolean LSearch(const void* dataPtr, short dataLen, ListSearchUPP searchProc, Cell* theCell, ListHandle lHandle);

void LActivate(Boolean act, ListHandle lHandle);
void LAutoScroll(ListHandle lHandle);
Boolean LClick(Point pt, EventModifiers modifiers, ListHandle lHandle);
void LDraw(Cell theCell, ListHandle lHandle);
void LRect(Rect* cellRect, Cell theCell, ListHandle lHandle);
void LScroll(short dCols, short dRows, ListHandle lHandle);
void LSetDrawingMode(Boolean drawIt, ListHandle lHandle);
void LSize(short listWidth, short listHeight, ListHandle lHandle);
void LCellSize(Point cSize, ListHandle lHandle);
void LUpdate(RgnHandle theRgn, ListHandle lHandle);

ListClickLoopUPP NewListClickLoopUPP(ListClickLoopProcPtr userRoutine);
void DisposeListClickLoopUPP(ListClickLoopUPP userUPP);
Boolean InvokeListClickLoopUPP(ListClickLoopUPP userUPP);
ListDefUPP NewListDefUPP(ListDefProcPtr userRoutine);
void DisposeListDefUPP(ListDefUPP userUPP);
void InvokeListDefUPP(short message, Boolean selected, Rect* cellRect, Cell theCell, short dataOffset, short dataLen, ListHandle theList, ListDefUPP userUPP);
ListSearchUPP NewListSearchUPP(ListSearchProcPtr userRoutine);
void DisposeListSearchUPP(ListSearchUPP userUPP);
short InvokeListSearchUPP(Ptr cellDataPtr, Ptr searchDataPtr, short cellDataLen, short searchDataLen, ListSearchUPP userUPP);

Boolean GetListActive(ListHandle listHandle);
Point* GetListCellIndent(ListHandle listHandle, Point* indent);
Point* GetListCellSize(ListHandle listHandle, Point* size);
Point* GetListClickLocation(ListHandle listHandle, Point* pt);
ListClickLoopUPP GetListClickLoop(ListHandle listHandle);
SInt32 GetListClickTime(ListHandle listHandle);
Rect* GetListDataBounds(ListHandle listHandle, Rect* bounds);
DataHandle GetListDataHandle(ListHandle listHandle);
Handle GetListDefinition(ListHandle listHandle);
OptionBits GetListFlags(ListHandle listHandle);
ControlRef GetListHorizontalScrollBar(ListHandle listHandle);
Point* GetListMouseLocation(ListHandle listHandle, Point* loc);
CGrafPtr GetListPort(ListHandle listHandle);
SInt32 GetListRefCon(ListHandle listHandle);
OptionBits GetListSelectionFlags(ListHandle listHandle);
Handle GetListUserHandle(ListHandle listHandle);
ControlRef GetListVerticalScrollBar(ListHandle listHandle);
Rect* GetListViewBounds(ListHandle listHandle, Rect* view);
ListBounds* GetListVisibleCells(ListHandle listHandle, ListBounds* visible);
void SetListCellIndent(ListHandle listHandle, Point* indent);
void SetListClickLoop(ListHandle listHandle, ListClickLoopUPP newClickLoop);
void SetListClickTime(ListHandle listHandle, SInt32 time);
void SetListFlags(ListHandle listHandle, OptionBits listFlags);
void SetListLastClick(ListHandle listHandle, Cell* lastClick);
void SetListPort(ListHandle listHandle, CGrafPtr port);
void SetListRefCon(ListHandle listHandle, SInt32 refCon);
void SetListSelectionFlags(ListHandle listHandle, OptionBits selectionFlags);
void SetListUserHandle(ListHandle listHandle, Handle userHandle);
void SetListViewBounds(ListHandle listHandle, const Rect* view);

// The state the standard list definition hilites with (low-memory globals)
UInt8 LMGetHiliteMode(void);
void LMSetHiliteMode(UInt8 value);
void LMGetHiliteRGB(RGBColor* hiliteRGBValue);
void LMSetHiliteRGB(const RGBColor* hiliteRGBValue);

#ifdef __cplusplus
}
#endif

#pragma pack(pop)

#endif
