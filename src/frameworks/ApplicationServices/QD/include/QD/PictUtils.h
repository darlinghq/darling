/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_PictUtils_H_
#define _QD_PictUtils_H_

#include <QD/QD.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef OSErr (*InitPickMethodProcPtr)(SInt16 colorsRequested, UInt32 *dataRef, SInt16 *colorBankType);
typedef OSErr (*RecordColorsProcPtr)(UInt32 dataRef, RGBColor *colorsArray, SInt32 colorCount, SInt32 *uniqueColors);
typedef OSErr (*CalcColorTableProcPtr)(UInt32 dataRef, SInt16 colorsRequested, void *colorBankPtr, CSpecArray resultPtr);
typedef OSErr (*DisposeColorPickMethodProcPtr)(UInt32 dataRef);
typedef InitPickMethodProcPtr InitPickMethodUPP;
typedef RecordColorsProcPtr RecordColorsUPP;
typedef CalcColorTableProcPtr CalcColorTableUPP;
typedef DisposeColorPickMethodProcPtr DisposeColorPickMethodUPP;

InitPickMethodUPP NewInitPickMethodUPP(InitPickMethodProcPtr userRoutine);
RecordColorsUPP NewRecordColorsUPP(RecordColorsProcPtr userRoutine);
CalcColorTableUPP NewCalcColorTableUPP(CalcColorTableProcPtr userRoutine);
DisposeColorPickMethodUPP NewDisposeColorPickMethodUPP(DisposeColorPickMethodProcPtr userRoutine);
void DisposeInitPickMethodUPP(InitPickMethodUPP userUPP);
void DisposeRecordColorsUPP(RecordColorsUPP userUPP);
void DisposeCalcColorTableUPP(CalcColorTableUPP userUPP);
void DisposeDisposeColorPickMethodUPP(DisposeColorPickMethodUPP userUPP);
OSErr InvokeInitPickMethodUPP(SInt16 colorsRequested, UInt32 *dataRef, SInt16 *colorBankType, InitPickMethodUPP userUPP);
OSErr InvokeRecordColorsUPP(UInt32 dataRef, RGBColor *colorsArray, SInt32 colorCount, SInt32 *uniqueColors, RecordColorsUPP userUPP);
OSErr InvokeCalcColorTableUPP(UInt32 dataRef, SInt16 colorsRequested, void *colorBankPtr, CSpecArray resultPtr, CalcColorTableUPP userUPP);
OSErr InvokeDisposeColorPickMethodUPP(UInt32 dataRef, DisposeColorPickMethodUPP userUPP);

#ifdef __cplusplus
}
#endif
#endif
#endif
