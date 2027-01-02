/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _ICC_TRANSFORM_H_
#define _ICC_TRANSFORM_H_

#include "ICCProfile.h"

#define ICC_CHANNELS 4

typedef struct {
	uint16_t function;
	unsigned bytes;
	uint32_t count;
	const uint8_t* samples;
	double p[7];
} ICCTransferCurve;

typedef enum {
	ICCDeviceToPCS, ICCPCSToDevice, ICCPCSToPCS, ICCDeviceToDevice, ICCGamutCheck
} ICCDirection;

typedef enum {
	ICCPerceptual, ICCRelative, ICCSaturation, ICCAbsolute, ICCUseHeader
} ICCIntent;

typedef struct {
	unsigned dimensions[ICC_CHANNELS], precision, inputs, outputs;
	size_t stride[ICC_CHANNELS];
	const uint8_t* data;
} ICCGrid;

typedef struct {
	uint32_t source, destination, pcs;
	unsigned inputs, outputs;
	unsigned model, pcsEncoding;
	bool reverse, absolute, link, gamut, preview, abstract;
	double matrix[3][3], offset[3], whiteRatio[3], bpcScale[3], bpcOffset[3];
	ICCTransferCurve a[ICC_CHANNELS], m[3], b[ICC_CHANNELS];
	ICCGrid grid;
} ICCStage;

unsigned ICCChannels(uint32_t space);
double ICCClamp(double x);
bool ICCReadCurve(const uint8_t* data, size_t length, ICCTransferCurve* curve, size_t* used);
double ICCEvaluateCurve(const ICCTransferCurve* curve, double x);
double ICCInvertCurve(const ICCTransferCurve* curve, double y);
bool ICCReadXYZTag(const uint8_t* profile, uint32_t signature, double xyz[3]);
bool ICCMakeStage(ICCStage* stage, const uint8_t* profile, size_t length, ICCDirection direction, ICCIntent intent);
bool ICCVerifyProfile(const uint8_t* profile, size_t length);
void ICCApplyStage(const ICCStage* stage, const double input[ICC_CHANNELS], double output[ICC_CHANNELS]);
void ICCEnableBPC(const ICCStage* source, const ICCStage* forward, ICCStage* destination);
void ICCDecodePCS(double values[ICC_CHANNELS], uint32_t space, bool floating);
void ICCEncodePCS(double values[ICC_CHANNELS], uint32_t space, bool floating);
bool ICCPowerMatrix(const ICCStage* first, const ICCStage* last, double input[3],
	double matrix[3][4], double output[3]);
enum { ICC_MATRIX_CODES = 32768 };
bool ICCFastMatrix(const ICCStage* first, const ICCStage* last, float in[3][256], float matrix[3][3],
	uint8_t out[3][ICC_MATRIX_CODES+1]);

typedef struct {
	size_t low, high;
	float fraction;
} ICCGridCoordinate;

typedef struct {
	float (*points)[4];
	bool foldedKey;
	ICCGridCoordinate coordinates[4][256];
	float output[3][4097];
} ICCFastLut;

bool ICCPrepareFastLut(ICCFastLut* fast, const ICCStage* first, const ICCStage* last);

#endif
