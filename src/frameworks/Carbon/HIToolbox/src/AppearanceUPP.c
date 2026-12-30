// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/Appearance.h>
#include <CarbonCore/MixedModeCallable.h>

#if !__LP64__
#define UPP(name) \
	name##UPP New##name##UPP(name##ProcPtr userRoutine) \
	{ \
		return userRoutine; \
	} \
	void Dispose##name##UPP(name##UPP userUPP) \
	{ \
	}

UPP(ThemeTabTitleDraw)
UPP(ThemeErase)
UPP(ThemeButtonDraw)
UPP(WindowTitleDrawing)
UPP(ThemeIterator)
UPP(MenuTitleDrawing)
UPP(MenuItemDrawing)

#undef UPP

void InvokeThemeTabTitleDrawUPP(const Rect* bounds, ThemeTabStyle style, ThemeTabDirection direction, SInt16 depth,
	Boolean isColorDev, UInt32 userData, ThemeTabTitleDrawUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(bounds, style, direction, depth, isColorDev, userData);
}

void InvokeThemeEraseUPP(const Rect* bounds, UInt32 eraseData, SInt16 depth, Boolean isColorDev, ThemeEraseUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(bounds, eraseData, depth, isColorDev);
}

void InvokeThemeButtonDrawUPP(const Rect* bounds, ThemeButtonKind kind, const ThemeButtonDrawInfo* info, UInt32 userData,
	SInt16 depth, Boolean isColorDev, ThemeButtonDrawUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(bounds, kind, info, userData, depth, isColorDev);
}

void InvokeWindowTitleDrawingUPP(const Rect* bounds, SInt16 depth, Boolean colorDevice, UInt32 userData,
	WindowTitleDrawingUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(bounds, depth, colorDevice, userData);
}

Boolean InvokeThemeIteratorUPP(ConstStr255Param inFileName, SInt16 resID, Collection inThemeSettings, void* inUserData,
	ThemeIteratorUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(inFileName, resID, inThemeSettings, inUserData) : 0;
}

void InvokeMenuTitleDrawingUPP(const Rect* inBounds, SInt16 inDepth, Boolean inIsColorDevice, SInt32 inUserData,
	MenuTitleDrawingUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(inBounds, inDepth, inIsColorDevice, inUserData);
}

void InvokeMenuItemDrawingUPP(const Rect* inBounds, SInt16 inDepth, Boolean inIsColorDevice, SInt32 inUserData,
	MenuItemDrawingUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(inBounds, inDepth, inIsColorDevice, inUserData);
}

#endif
