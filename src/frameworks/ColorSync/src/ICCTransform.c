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

#include "ICCTransform.h"
#include "ICCBytes.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { ModelRGB = 1, ModelGray, ModelLut, ModelAB, ModelBA };
enum { EncodingXYZ16, EncodingXYZ8, EncodingLab, EncodingLabV2 };
static const double d50[3] = { 0.9642, 1, 0.8249 };

unsigned ICCChannels(uint32_t space)
{
	switch (space)
	{
	case ICC_GRAY: return 1;
	case ICC_RGB: case ICC_LAB: case ICC_XYZ: return 3;
	case ICC_CMYK: return 4;
	default: return 0;
	}
}

double ICCClamp(double x)
{
	return x > 0 ? (x < 1 ? x : 1) : 0;
}

static const uint8_t* tagData(const uint8_t* data, uint32_t signature, size_t* size)
{
	ICCTag tag;
	if (!ICCProfileFindTag(data, signature, &tag))
	{
		*size = 0;
		return NULL;
	}
	*size = tag.size;
	return data + tag.offset;
}

bool ICCReadXYZTag(const uint8_t* profile, uint32_t signature, double xyz[3])
{
	size_t size;
	const uint8_t* tag = tagData(profile, signature, &size);
	if (size < 20 || ICCRead32(tag) != ICC_XYZ)
		return false;
	for (unsigned i = 0; i < 3; i++)
		xyz[i] = ICCReadFixed(tag + 8 + 4*i);
	return true;
}

bool ICCReadCurve(const uint8_t* data, size_t length, ICCTransferCurve* curve, size_t* used)
{
	if (length < 12)
		return false;
	memset(curve, 0, sizeof *curve);
	const uint32_t type = ICCRead32(data);
	if (type == ICC_SIG('c','u','r','v'))
	{
		const uint32_t count = ICCRead32(data + 8);
		if (count > (length - 12) / 2)
			return false;
		*used = 12 + (size_t)count * 2;
		if (count == 1)
		{
			curve->p[0] = ICCRead16(data + 12) / 256.0;
			return curve->p[0] > 0;
		}
		curve->samples = data + 12;
		curve->bytes = 2;
		curve->count = count;
		return true;
	}
	if (type != ICC_SIG('p','a','r','a'))
		return false;
	static const unsigned counts[] = { 1, 3, 4, 5, 7 };
	unsigned function = ICCRead16(data + 8);
	if (function >= sizeof counts / sizeof counts[0] || counts[function] > (length - 12) / 4)
		return false;
	curve->function = function;
	for (unsigned i = 0; i < counts[function]; i++)
		curve->p[i] = ICCReadFixed(data + 12 + 4*i);
	*used = 12 + 4*counts[function];
	return curve->p[0] > 0 && (!function || curve->p[1] != 0);
}

static double sample(const uint8_t* p, unsigned bytes, size_t index)
{
	return bytes == 1 ? p[index] / 255.0 : ICCRead16(p + 2*index) / 65535.0;
}

double ICCEvaluateCurve(const ICCTransferCurve* curve, double x)
{
	if (curve->count)
	{
		double position = ICCClamp(x) * (curve->count - 1);
		uint32_t index = (uint32_t)position;
		double y = sample(curve->samples, curve->bytes, index);
		return index == curve->count - 1 ? y : y + (position - index) *
			(sample(curve->samples, curve->bytes, index + 1) - y);
	}
	const double* p = curve->p;
	switch (curve->function)
	{
	case 0: return !p[0] || p[0] == 1 ? x : copysign(pow(fabs(x), p[0]), x);
	case 1: return x >= -p[2]/p[1] ? pow(fmax(0, p[1]*x+p[2]), p[0]) : 0;
	case 2: return x >= -p[2]/p[1] ? pow(fmax(0, p[1]*x+p[2]), p[0])+p[3] : p[3];
	case 3: return x >= p[4] ? pow(fmax(0, p[1]*x+p[2]), p[0]) : p[3]*x;
	default: return x >= p[4] ? pow(fmax(0, p[1]*x+p[2]), p[0])+p[5] : p[3]*x+p[6];
	}
}

double ICCInvertCurve(const ICCTransferCurve* curve, double y)
{
	if (curve->count)
	{
		uint32_t low = 0, high = curve->count - 1;
		while (high - low > 1)
		{
			uint32_t mid = low + (high - low)/2;
			if (sample(curve->samples, curve->bytes, mid) < y)
				low = mid;
			else
				high = mid;
		}
		double l = sample(curve->samples, curve->bytes, low);
		double h = sample(curve->samples, curve->bytes, high);
		return (low + (h > l ? ICCClamp((y-l)/(h-l)) : 0)) / (curve->count - 1);
	}
	const double* p = curve->p;
	unsigned fn = curve->function;
	if (!fn)
		return !p[0] || p[0] == 1 ? y : copysign(pow(fabs(y), 1/p[0]), y);
	double lower = fn == 4 ? p[6] : 0;
	double upper = fn == 4 ? p[5] : fn == 2 ? p[3] : 0;
	if (fn >= 3 && y < ICCEvaluateCurve(curve, p[4]))
		return p[3] ? (y - lower) / p[3] : p[4];
	return (pow(fmax(0, y - upper), 1/p[0]) - p[2]) / p[1];
}

static bool invertMatrix(double m[3][3])
{
	double inv[3][3];
	for (unsigned r = 0; r < 3; r++)
		for (unsigned c = 0; c < 3; c++)
			inv[r][c] = m[(c+1)%3][(r+1)%3]*m[(c+2)%3][(r+2)%3] -
				m[(c+1)%3][(r+2)%3]*m[(c+2)%3][(r+1)%3];
	double det = m[0][0]*inv[0][0] + m[0][1]*inv[1][0] + m[0][2]*inv[2][0];
	if (fabs(det) < 1e-12)
		return false;
	for (unsigned r = 0; r < 3; r++)
		for (unsigned c = 0; c < 3; c++)
			m[r][c] = inv[r][c] / det;
	return true;
}

static void applyMatrix(const double m[3][3], const double offset[3], double values[ICC_CHANNELS])
{
	const double x = values[0], y = values[1], z = values[2];
	for (unsigned i = 0; i < 3; i++)
		values[i] = m[i][0]*x + m[i][1]*y + m[i][2]*z + offset[i];
}

static bool readMatrixCurves(ICCStage* stage, const uint8_t* profile)
{
	const uint32_t space = ICCRead32(profile + 16);
	unsigned n;
	if (space == ICC_GRAY)
	{
		stage->model = ModelGray;
		n = 1;
	}
	else if (space == ICC_RGB && stage->pcs == ICC_XYZ)
	{
		stage->model = ModelRGB;
		n = 3;
	}
	else
		return false;
	const char* channels = n == 1 ? "k" : "rgb";
	for (unsigned i = 0; i < n; i++)
	{
		size_t length, used;
		const uint8_t* tag = tagData(profile, ICC_SIG(channels[i],'T','R','C'), &length);
		if (!ICCReadCurve(tag, length, &stage->a[i], &used))
			return false;
		if (stage->reverse)
		{
			const ICCTransferCurve* curve = &stage->a[i];
			if (curve->function && (curve->p[1] <= 0 || (curve->function >= 3 && curve->p[3] < 0)))
				return false;
			for (uint32_t j = 1; j < curve->count; j++)
				if (ICCRead16(curve->samples + 2*(size_t)j) < ICCRead16(curve->samples + 2*(size_t)(j-1)))
					return false;
		}
		if (n == 3)
		{
			double column[3];
			if (!ICCReadXYZTag(profile, ICC_SIG(channels[i],'X','Y','Z'), column))
				return false;
			for (unsigned j = 0; j < 3; j++)
				stage->matrix[j][i] = column[j];
		}
	}
	return n == 1 || !stage->reverse || invertMatrix(stage->matrix);
}

static bool layoutGrid(ICCGrid* grid, size_t capacity, size_t* bytes)
{
	size_t stride = grid->outputs;
	for (unsigned i = grid->inputs; i-- > 0;)
	{
		unsigned n = grid->dimensions[i];
		grid->stride[i] = stride;
		if (n < 2 || stride > capacity / grid->precision / n)
			return false;
		stride *= n;
	}
	*bytes = stride * grid->precision;
	return true;
}

static void tableCurves(ICCTransferCurve* curves, unsigned n, unsigned count, unsigned precision, const uint8_t* data)
{
	for (unsigned i = 0; i < n; i++)
	{
		curves[i].count = count;
		curves[i].bytes = precision;
		curves[i].samples = data + (size_t)i*count*precision;
	}
}

// ICC.1:2010 lut8Type and lut16Type both put the first input channel on the slowest grid axis.
static bool readLut(ICCStage* stage, const uint8_t* tag, size_t length, bool lut8)
{
	size_t start = lut8 ? 48 : 52;
	if (length < start || tag[8] != stage->inputs || tag[9] != stage->outputs)
		return false;
	unsigned precision = lut8 ? 1 : 2;
	unsigned in = lut8 ? 256 : ICCRead16(tag + 48);
	unsigned out = lut8 ? 256 : ICCRead16(tag + 50);
	if (in < 2 || in > 4096 || out < 2 || out > 4096)
		return false;
	size_t inputBytes = stage->inputs * in * precision;
	size_t outputBytes = stage->outputs * out * precision;
	if (inputBytes + outputBytes > length - start)
		return false;
	ICCGrid* grid = &stage->grid;
	grid->precision = precision;
	grid->inputs = stage->inputs;
	grid->outputs = stage->outputs;
	for (unsigned i = 0; i < stage->inputs; i++)
		grid->dimensions[i] = tag[10];
	size_t gridBytes;
	if (!layoutGrid(grid, length - start - inputBytes - outputBytes, &gridBytes))
		return false;
	grid->data = tag + start + inputBytes;
	tableCurves(stage->a, stage->inputs, in, precision, tag + start);
	tableCurves(stage->b, stage->outputs, out, precision, grid->data + gridBytes);
	if (stage->source == ICC_XYZ)
		for (unsigned i = 0; i < 9; i++)
			stage->matrix[i/3][i%3] = ICCReadFixed(tag + 12 + 4*i);
	stage->model = ModelLut;
	if (stage->pcs == ICC_XYZ && lut8)
		stage->pcsEncoding = EncodingXYZ8;
	return true;
}

static bool readCurveSet(ICCTransferCurve* curves, unsigned n, const uint8_t* bytes, size_t length)
{
	for (unsigned i = 0; i < n; i++)
	{
		size_t used;
		if (!ICCReadCurve(bytes, length, &curves[i], &used))
			return false;
		if (i + 1 < n)
		{
			size_t padding = (4 - used%4)%4;
			if (padding > length - used)
				return false;
			bytes += used + padding;
			length -= used + padding;
		}
	}
	return true;
}

// The five mAB/mBA offsets are relative to the tag, not to the start of the profile.
static bool readAB(ICCStage* stage, const uint8_t* tag, size_t length, bool reverse)
{
	if (length < 32 || tag[8] != stage->inputs || tag[9] != stage->outputs)
		return false;
	uint32_t start[5];
	size_t size[5];
	for (unsigned i = 0; i < 5; i++)
	{
		start[i] = ICCRead32(tag + 12 + 4*i);
		if (start[i] && (start[i] < 32 || start[i]%4 || start[i] >= length))
			return false;
	}
	for (unsigned i = 0; i < 5; i++)
	{
		size_t end = length;
		for (unsigned j = 0; j < 5; j++)
		{
			if (start[i] && i != j && start[j] == start[i])
				return false;
			if (start[j] > start[i] && start[j] < end)
				end = start[j];
		}
		size[i] = end - start[i];
	}
	unsigned b = reverse ? stage->inputs : stage->outputs;
	unsigned a = reverse ? stage->outputs : stage->inputs;
	if (!start[0] || !!start[1] != !!start[2] || !!start[3] != !!start[4] ||
		(start[1] && b != 3) || (!start[3] && a != b))
		return false;
	if (!readCurveSet(stage->b, b, tag + start[0], size[0]))
		return false;
	if (start[1])
	{
		if (size[1] < 48 || !readCurveSet(stage->m, b, tag + start[2], size[2]))
			return false;
		const uint8_t* p = tag + start[1];
		for (unsigned i = 0; i < 9; i++)
			stage->matrix[i/3][i%3] = ICCReadFixed(p + 4*i);
		for (unsigned i = 0; i < 3; i++)
			stage->offset[i] = ICCReadFixed(p + 36 + 4*i);
	}
	if (start[3])
	{
		const uint8_t* p = tag + start[3];
		if (size[3] < 20 || (p[16] != 1 && p[16] != 2) ||
			!readCurveSet(stage->a, a, tag + start[4], size[4]))
			return false;
		ICCGrid* grid = &stage->grid;
		grid->precision = p[16];
		grid->inputs = stage->inputs;
		grid->outputs = stage->outputs;
		for (unsigned i = 0; i < grid->inputs; i++)
			grid->dimensions[i] = p[i];
		size_t gridBytes;
		if (!layoutGrid(grid, size[3] - 20, &gridBytes))
			return false;
		grid->data = p + 20;
	}
	stage->model = reverse ? ModelBA : ModelAB;
	return true;
}

static bool readTransformTag(ICCStage* stage, const uint8_t* tag, size_t length, bool reverse)
{
	if (length < 8)
		return false;
	switch (ICCRead32(tag))
	{
	case ICC_SIG('m','f','t','1'): return readLut(stage, tag, length, true);
	case ICC_SIG('m','f','t','2'): return readLut(stage, tag, length, false);
	case ICC_SIG('m','A','B',' '): return (!reverse || stage->preview) && readAB(stage, tag, length, false);
	case ICC_SIG('m','B','A',' '): return (reverse || stage->preview) && readAB(stage, tag, length, true);
	default: return false;
	}
}

static void initStage(ICCStage* stage, uint32_t source, uint32_t destination)
{
	memset(stage, 0, sizeof *stage);
	stage->source = source;
	stage->destination = destination;
	stage->inputs = ICCChannels(source);
	stage->outputs = ICCChannels(destination);
	for (unsigned i = 0; i < 3; i++)
	{
		stage->matrix[i][i] = 1;
		stage->whiteRatio[i] = 1;
		stage->bpcScale[i] = 1;
	}
}

static void setPCS(ICCStage* stage, const uint8_t* profile)
{
	stage->pcs = ICCRead32(profile + 20);
	stage->pcsEncoding = stage->pcs != ICC_LAB ? EncodingXYZ16 :
		profile[8] == 2 ? EncodingLabV2 : EncodingLab;
}

static bool setAbsoluteWhite(ICCStage* stage, const uint8_t* profile)
{
	double white[ICC_CHANNELS] = {0};
	if (!ICCReadXYZTag(profile, ICC_SIG('w','t','p','t'), white))
		return false;
	// ICC-absolute colorimetry rescales the already adapted PCS by its media white.
	for (unsigned i = 0; i < 3; i++)
	{
		if (white[i] <= 0)
			return false;
		stage->whiteRatio[i] = stage->reverse ? d50[i]/white[i] : white[i]/d50[i];
	}
	return true;
}

bool ICCMakeStage(ICCStage* stage, const uint8_t* profile, size_t length, ICCDirection direction, ICCIntent intent)
{
	if (!ICCProfileValidate(profile, length) || (profile[8] != 2 && profile[8] != 4))
		return false;
	const uint32_t klass = ICCRead32(profile + 12), device = ICCRead32(profile + 16), pcs = ICCRead32(profile + 20);
	bool reverse = direction == ICCPCSToDevice;
	bool link = klass == ICC_LINK;
	bool abstract = klass == ICC_ABSTRACT;
	bool gamut = direction == ICCGamutCheck;
	bool preview = direction == ICCPCSToPCS && !abstract;
	if (link ? direction != ICCDeviceToDevice : abstract ? direction != ICCPCSToPCS :
		direction == ICCDeviceToDevice)
		return false;
	if (!link && pcs != ICC_XYZ && pcs != ICC_LAB)
		return false;
	if (abstract && device != ICC_XYZ && device != ICC_LAB)
		return false;
	initStage(stage, reverse || gamut || preview ? pcs : device, gamut ? ICC_GRAY : reverse ? device : pcs);
	if (!stage->inputs || !stage->outputs)
		return false;
	setPCS(stage, profile);
	stage->link = link;
	stage->gamut = gamut;
	stage->preview = preview;
	stage->abstract = abstract;
	stage->reverse = reverse || gamut;
	if (intent == ICCUseHeader)
		intent = ICCRead32(profile + 64);
	if (intent > ICCAbsolute)
		return false;
	stage->absolute = !link && !abstract && !gamut && !preview && intent == ICCAbsolute;
	if (stage->absolute && !setAbsoluteWhite(stage, profile))
		return false;
	const unsigned index = intent == ICCAbsolute ? ICCRelative : intent;
	const uint32_t base = preview ? ICC_SIG('p','r','e','0') : reverse ? ICC_SIG('B','2','A','0') : ICC_SIG('A','2','B','0');
	size_t tagLength;
	const uint8_t* tag = tagData(profile, gamut ? ICC_SIG('g','a','m','t') : base + (link ? 0 : index), &tagLength);
	if (!tag && !gamut && !link && index)
		tag = tagData(profile, base, &tagLength);
	if (tag)
		return readTransformTag(stage, tag, tagLength, reverse);
	return !gamut && !link && !abstract && !preview && readMatrixCurves(stage, profile);
}

static void applyCurves(const ICCTransferCurve* curves, unsigned n, double values[ICC_CHANNELS])
{
	for (unsigned i = 0; i < n; i++)
		values[i] = ICCEvaluateCurve(&curves[i], values[i]);
}

static void applyGrid(const ICCGrid* grid, double values[ICC_CHANNELS])
{
	if (!grid->data)
		return;
	size_t base = 0, step[ICC_CHANNELS];
	double fraction[ICC_CHANNELS];
	for (unsigned i = 0; i < grid->inputs; i++)
	{
		double position = ICCClamp(values[i]) * (grid->dimensions[i]-1);
		unsigned index = (unsigned)position;
		base += (size_t)index * grid->stride[i];
		step[i] = index + 1 < grid->dimensions[i] ? grid->stride[i] : 0;
		fraction[i] = position - index;
	}
	// Multilinear interpolation. A boundary sample has a zero step on its axis.
	size_t offsets[1 << ICC_CHANNELS] = { base };
	double weights[1 << ICC_CHANNELS] = { 1 };
	unsigned corners = 1;
	for (unsigned i = 0; i < grid->inputs; i++)
	{
		for (unsigned j = 0; j < corners; j++)
		{
			offsets[j + corners] = offsets[j] + step[i];
			weights[j + corners] = weights[j] * fraction[i];
			weights[j] *= 1 - fraction[i];
		}
		corners *= 2;
	}
	for (unsigned c = 0; c < grid->outputs; c++)
	{
		double y = 0;
		for (unsigned i = 0; i < corners; i++)
			y += weights[i] * sample(grid->data, grid->precision, offsets[i] + c);
		values[c] = y;
	}
}

static double labF(double x)
{
	return x > 216./24389 ? cbrt(x) : (24389./27*x + 16)/116;
}

static double labInv(double x)
{
	return x > 6./29 ? x*x*x : (116*x - 16)*27/24389;
}

static void decodePCS(double x[ICC_CHANNELS], unsigned encoding)
{
	if (encoding == EncodingXYZ16 || encoding == EncodingXYZ8)
	{
		const double scale = encoding == EncodingXYZ16 ? 65535./32768 : 255./128;
		for (unsigned i = 0; i < 3; i++)
			x[i] *= scale;
		return;
	}
	const double scale = encoding == EncodingLabV2 ? 65535./65280 : 1;
	double f = (100*scale*x[0] + 16)/116;
	x[0] = d50[0] * labInv(f + (255*scale*x[1] - 128)/500);
	x[2] = d50[2] * labInv(f - (255*scale*x[2] - 128)/200);
	x[1] = labInv(f);
}

static void encodePCS(double x[ICC_CHANNELS], unsigned encoding)
{
	if (encoding == EncodingXYZ16 || encoding == EncodingXYZ8)
	{
		const double scale = encoding == EncodingXYZ16 ? 32768./65535 : 128./255;
		for (unsigned i = 0; i < 3; i++)
			x[i] *= scale;
		return;
	}
	const double scale = encoding == EncodingLabV2 ? 65280./65535 : 1;
	double fx = labF(x[0]/d50[0]), fy = labF(x[1]);
	x[0] = scale * (116*fy - 16)/100;
	x[2] = scale * (200*(fy - labF(x[2]/d50[2])) + 128)/255;
	x[1] = scale * (500*(fx - fy) + 128)/255;
}

// Signed reflection preserves the shape of zero-origin device curves outside gamut.
static bool reflectDeviceCurve(const ICCTransferCurve* curve)
{
	return !curve->count && curve->function && ICCEvaluateCurve(curve, 0) == 0;
}

static double deviceToLinear(const ICCTransferCurve* curve, double x)
{
	return x < 0 && reflectDeviceCurve(curve) ? -ICCEvaluateCurve(curve, -x) : ICCEvaluateCurve(curve, x);
}

static double linearToDevice(const ICCTransferCurve* curve, double x)
{
	return x < 0 && reflectDeviceCurve(curve) ? -ICCInvertCurve(curve, -x) : ICCInvertCurve(curve, x);
}

void ICCApplyStage(const ICCStage* stage, const double input[ICC_CHANNELS], double output[ICC_CHANNELS])
{
	double x[ICC_CHANNELS] = {0};
	memcpy(x, input, stage->inputs * sizeof(double));
	if (stage->reverse)
		for (unsigned i = 0; i < 3; i++)
			x[i] = (x[i]*stage->bpcScale[i] + stage->bpcOffset[i])*stage->whiteRatio[i];
	if (stage->model == ModelRGB)
	{
		if (stage->reverse)
		{
			applyMatrix(stage->matrix, stage->offset, x);
			for (unsigned i = 0; i < 3; i++)
				x[i] = linearToDevice(&stage->a[i], x[i]);
		}
		else
		{
			for (unsigned i = 0; i < 3; i++)
				x[i] = deviceToLinear(&stage->a[i], x[i]);
			applyMatrix(stage->matrix, stage->offset, x);
		}
	}
	else if (stage->model == ModelGray)
	{
		if (stage->reverse)
			x[0] = linearToDevice(&stage->a[0], x[1]);
		else
		{
			double g = deviceToLinear(&stage->a[0], x[0]);
			for (unsigned i = 0; i < 3; i++)
				x[i] = g*d50[i];
		}
	}
	else
	{
		unsigned encoding = stage->pcsEncoding;
		// lut8 Lab uses the full byte range in either profile version.
		if (encoding == EncodingLabV2 && stage->model == ModelLut && stage->grid.precision == 1)
			encoding = EncodingLab;
		if (stage->reverse)
			encodePCS(x, encoding);
		else if (stage->abstract || stage->preview)
			encodePCS(x, stage->source == ICC_XYZ ? (stage->grid.precision == 1 && stage->model == ModelLut ?
				EncodingXYZ8 : EncodingXYZ16) : encoding == EncodingLabV2 ? EncodingLabV2 : EncodingLab);
		if (stage->model == ModelLut && stage->source == ICC_XYZ)
			applyMatrix(stage->matrix, stage->offset, x);
		if (stage->model == ModelBA)
		{
			applyCurves(stage->b, stage->inputs, x);
			if (stage->inputs == 3)
				applyMatrix(stage->matrix, stage->offset, x);
			applyCurves(stage->m, stage->inputs < 3 ? stage->inputs : 3, x);
			applyGrid(&stage->grid, x);
			applyCurves(stage->a, stage->outputs, x);
		}
		else
		{
			applyCurves(stage->a, stage->inputs, x);
			applyGrid(&stage->grid, x);
			if (stage->model == ModelAB)
			{
				applyCurves(stage->m, stage->outputs < 3 ? stage->outputs : 3, x);
				if (stage->outputs == 3)
					applyMatrix(stage->matrix, stage->offset, x);
			}
			applyCurves(stage->b, stage->outputs, x);
		}
		if (!stage->link && !stage->reverse)
			decodePCS(x, encoding);
	}
	if (!stage->reverse)
		for (unsigned i = 0; i < 3; i++)
			x[i] *= stage->whiteRatio[i];
	memcpy(output, x, stage->outputs * sizeof(double));
}

void ICCDecodePCS(double values[ICC_CHANNELS], uint32_t space, bool floating)
{
	if (space == ICC_LAB)
	{
		if (floating)
		{
			values[0] /= 100;
			values[1] = (values[1] + 128)/255;
			values[2] = (values[2] + 128)/255;
		}
		decodePCS(values, EncodingLab);
	}
	else if (!floating)
		decodePCS(values, EncodingXYZ16);
}

void ICCEncodePCS(double values[ICC_CHANNELS], uint32_t space, bool floating)
{
	if (space == ICC_LAB)
	{
		encodePCS(values, EncodingLab);
		if (floating)
		{
			values[0] *= 100;
			values[1] = values[1]*255 - 128;
			values[2] = values[2]*255 - 128;
		}
	}
	else if (!floating)
		encodePCS(values, EncodingXYZ16);
}

static void measureBlack(const ICCStage* stage, double point[ICC_CHANNELS])
{
	double black[ICC_CHANNELS] = {0};
	if (stage->source == ICC_CMYK)
		black[3] = 1;
	ICCApplyStage(stage, black, point);
}

void ICCEnableBPC(const ICCStage* source, const ICCStage* forward, ICCStage* destination)
{
	if (source->absolute || destination->absolute || !destination->reverse)
		return;
	double src[ICC_CHANNELS] = {0}, dst[ICC_CHANNELS] = {0};
	measureBlack(source, src);
	measureBlack(forward, dst);
	// Map the measured black endpoints while leaving the D50 white fixed.
	for (unsigned i = 0; i < 3; i++)
		if (src[i] >= 0 && src[i] < d50[i] && dst[i] >= 0 && dst[i] < d50[i])
		{
			destination->bpcScale[i] = (d50[i] - dst[i])/(d50[i] - src[i]);
			destination->bpcOffset[i] = d50[i]*(1 - destination->bpcScale[i]);
		}
}

static int orderOffset(const void* a, const void* b)
{
	const ICCTag* x = a;
	const ICCTag* y = b;
	return x->offset < y->offset ? -1 : x->offset > y->offset ? 1 :
		x->size < y->size ? -1 : x->size > y->size;
}

bool ICCVerifyProfile(const uint8_t* data, size_t length)
{
	if (!ICCProfileValidate(data, length) || ICCRead32(data) != length || length%4 ||
		(data[8] != 2 && data[8] != 4) || ICCRead32(data + 64) > ICCAbsolute)
		return false;
	const uint32_t klass = ICCRead32(data + 12);
	switch (klass)
	{
	case ICC_SIG('s','c','n','r'): case ICC_SIG('m','n','t','r'):
	case ICC_SIG('p','r','t','r'): case ICC_SIG('s','p','a','c'):
	case ICC_SIG('n','m','c','l'): case ICC_ABSTRACT:
		if (ICCRead32(data + 20) != ICC_XYZ && ICCRead32(data + 20) != ICC_LAB)
			return false;
		break;
	case ICC_LINK:
		break;
	default:
		return false;
	}
	if (data[8] == 4)
	{
		static const uint8_t zeroID[16];
		uint8_t computed[16];
		if (memcmp(data + 84, zeroID, sizeof zeroID) &&
			(!ICCProfileComputeID(data, length, computed) || memcmp(data + 84, computed, sizeof computed)))
			return false;
	}
	uint32_t n = ICCProfileTagCount(data);
	if (!n)
		return false;
	ICCTag* tags = malloc(n * sizeof *tags);
	if (!tags)
		return false;
	bool valid = true;
	uint32_t* indices = malloc(n * sizeof *indices);
	uint32_t unique = 0;
	valid = indices && ICCProfileFirstTagIndices(data, indices, &unique) && unique == n;
	free(indices);
	for (uint32_t i = 0; valid && i < n; i++)
	{
		ICCTag tag = ICCProfileTagAt(data, i);
		tags[i] = tag;
		valid = tag.offset%4 == 0 && tag.size >= 8 && ICCRead32(data + tag.offset + 4) == 0;
		if (!valid)
			break;
		const uint8_t* p = data + tag.offset;
		const uint32_t type = ICCRead32(p);
		if (type == ICC_SIG('c','u','r','v') || type == ICC_SIG('p','a','r','a'))
		{
			ICCTransferCurve curve;
			size_t used;
			valid = ICCReadCurve(p, tag.size, &curve, &used);
		}
		else if (type == ICC_XYZ)
			valid = tag.size >= 20 && (tag.size - 8)%12 == 0;
		else if (tag.signature == ICC_SIG('d','e','s','c'))
		{
			ICCText description;
			valid = ICCProfileFindDescription(data, NULL, NULL, &description) && description.length;
		}
		else if ((tag.signature >= ICC_SIG('A','2','B','0') && tag.signature <= ICC_SIG('A','2','B','2')) ||
			(tag.signature >= ICC_SIG('B','2','A','0') && tag.signature <= ICC_SIG('B','2','A','2')))
		{
			uint32_t device = ICCRead32(data + 16), pcs = ICCRead32(data + 20);
			bool reverse = (tag.signature >> 24) == 'B';
			ICCStage stage;
			initStage(&stage, reverse ? pcs : device, reverse ? device : pcs);
			setPCS(&stage, data);
			valid = stage.inputs && stage.outputs && readTransformTag(&stage, p, tag.size, reverse);
		}
	}
	if (valid)
	{
		qsort(tags, n, sizeof *tags, orderOffset);
		for (uint32_t i = 1; valid && i < n; i++)
			valid = (tags[i-1].offset == tags[i].offset && tags[i-1].size == tags[i].size) ||
				tags[i-1].size <= tags[i].offset - tags[i-1].offset;
	}
	free(tags);
	return valid;
}

bool ICCPowerMatrix(const ICCStage* first, const ICCStage* last, double input[3],
	double matrix[3][4], double output[3])
{
	if (first->model != ModelRGB || first->reverse || last->model != ModelRGB || !last->reverse)
		return false;
	for (unsigned r = 0; r < 3; r++)
	{
		const ICCTransferCurve* a = &first->a[r];
		const ICCTransferCurve* b = &last->a[r];
		if (a->count || a->function || b->count || b->function)
			return false;
		input[r] = a->p[0] ? a->p[0] : 1;
		output[r] = b->p[0] ? 1/b->p[0] : 1;
		for (unsigned c = 0; c < 4; c++)
		{
			matrix[r][c] = 0;
			for (unsigned k = 0; k < 3; k++)
			{
				double value = c == 3 ? last->bpcOffset[k] :
					first->matrix[k][c]*first->whiteRatio[k]*last->bpcScale[k];
				matrix[r][c] += last->matrix[r][k]*last->whiteRatio[k]*value;
			}
		}
	}
	return true;
}

static bool canSampleInverse(const ICCTransferCurve* curve)
{
	const double* p = curve->p;
	if (curve->function < 3 || p[0] < 1 || p[1] <= 0 || p[3] < 1./64 || p[4] <= 0)
		return false;
	double high = ICCEvaluateCurve(curve, p[4]);
	double low = p[3]*p[4] + (curve->function == 4 ? p[6] : 0);
	double slope = p[0]*p[1]*pow(fmax(0, p[1]*p[4] + p[2]), p[0] - 1);
	// A shallow or discontinuous knee can turn small table errors into visible code differences.
	return slope >= 1./64 && fabs(high - low) <= 1./65536;
}

bool ICCFastMatrix(const ICCStage* first, const ICCStage* last, float in[3][256], float matrix[3][3], uint8_t out[3][ICC_MATRIX_CODES+1])
{
	if (first->model != ModelRGB || first->reverse || last->model != ModelRGB || !last->reverse)
		return false;
	for (unsigned c = 0; c < 3; c++)
	{
		if (last->bpcOffset[c] != 0 || !canSampleInverse(&last->a[c]))
			return false;
		for (unsigned i = 0; i < 256; i++)
			in[c][i] = ICCEvaluateCurve(&first->a[c], i/255.);
		for (unsigned i = 0; i <= ICC_MATRIX_CODES; i++)
			out[c][i] = (uint8_t)(255*ICCClamp(ICCInvertCurve(&last->a[c], i/(double)ICC_MATRIX_CODES)) + .5);
		for (unsigned j = 0; j < 3; j++)
		{
			double value = 0;
			for (unsigned k = 0; k < 3; k++)
				value += last->matrix[c][k]*last->whiteRatio[k]*last->bpcScale[k]*
					first->whiteRatio[k]*first->matrix[k][j];
			matrix[c][j] = value;
		}
	}
	return true;
}

bool ICCPrepareFastLut(ICCFastLut* fast, const ICCStage* first, const ICCStage* last)
{
	if (first->model != ModelLut || first->source != ICC_CMYK || first->grid.precision != 2 ||
		first->pcs != ICC_XYZ || first->reverse || first->link ||
		last->model != ModelRGB || !last->reverse)
		return false;
	for (unsigned c = 0; c < 3; c++)
	{
		// Moving a nonlinear output table through interpolation would alter the colors.
		const ICCTransferCurve* curve = &first->b[c];
		if (curve->count != 2 || ICCRead16(curve->samples) != 0 || ICCRead16(curve->samples + 2) != 65535 ||
			!canSampleInverse(&last->a[c]))
			return false;
	}
	const ICCGrid* grid = &first->grid;
	const size_t cells = grid->stride[0]/3 * grid->dimensions[0];
	if (cells > 4*1024*1024 / sizeof *fast->points)
		return false;
	fast->points = malloc(cells * sizeof *fast->points);
	if (!fast->points)
		return false;

	// Interpolation commutes with the PCS scaling and the destination's affine map.
	for (size_t i = 0; i < cells; i++)
	{
		double xyz[3];
		for (unsigned c = 0; c < 3; c++)
		{
			double relative = ICCRead16(grid->data + 2*(3*i+c))/32768. * first->whiteRatio[c];
			xyz[c] = (relative * last->bpcScale[c] + last->bpcOffset[c])*last->whiteRatio[c];
		}
		for (unsigned c = 0; c < 3; c++)
			fast->points[i][c] = last->matrix[c][0]*xyz[0] + last->matrix[c][1]*xyz[1] + last->matrix[c][2]*xyz[2];
		fast->points[i][3] = 0;
	}
	for (unsigned c = 0; c < 4; c++)
		for (unsigned i = 0; i < 256; i++)
		{
			const unsigned lastIndex = grid->dimensions[c] - 1;
			const double pos = ICCClamp(ICCEvaluateCurve(&first->a[c], i/255.)) * lastIndex;
			const unsigned low = (unsigned)pos;
			const size_t stride = grid->stride[c]/3;
			fast->coordinates[c][i] = (ICCGridCoordinate){low*stride,
				(low < lastIndex ? low+1 : low)*stride, (float)(pos - low)};
		}
	// Cache the innermost axis at byte precision when the other axes fit in a small table.
	// An expanded axis avoids half of the grid loads without changing the interpolation.
	const size_t columns = cells / grid->dimensions[3];
	fast->foldedKey = false;
	if (columns <= 2*1024*1024 / (256 * sizeof *fast->points))
	{
		float (*expanded)[4] = malloc(columns * 256 * sizeof *expanded);
		if (expanded)
		{
			for (size_t j = 0; j < columns; j++)
				for (unsigned i = 0; i < 256; i++)
				{
					ICCGridCoordinate k = fast->coordinates[3][i];
					const float* a = fast->points[j*grid->dimensions[3]+k.low];
					const float* b = fast->points[j*grid->dimensions[3]+k.high];
					for (unsigned c = 0; c < 4; c++)
						expanded[j*256+i][c] = a[c] + (b[c]-a[c])*k.fraction;
				}
			for (unsigned c = 0; c < 3; c++)
				for (unsigned i = 0; i < 256; i++)
				{
					ICCGridCoordinate* pos = &fast->coordinates[c][i];
					pos->low = pos->low / grid->dimensions[3] * 256;
					pos->high = pos->high / grid->dimensions[3] * 256;
				}
			free(fast->points);
			fast->points = expanded;
			fast->foldedKey = true;
		}
	}
	for (unsigned c = 0; c < 3; c++)
		for (unsigned i = 0; i <= 4096; i++)
			fast->output[c][i] = 255*ICCClamp(ICCInvertCurve(&last->a[c], i/4096.));
	return true;
}
