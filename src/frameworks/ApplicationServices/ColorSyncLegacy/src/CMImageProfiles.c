/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "CMLegacyPrivate.h"
#include <ColorSyncLegacy/CMScriptingPlugin.h>
#include <ImageIO/ImageIO.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

enum { kMaximumICCSize = 32 * 1024 * 1024 };

static UInt32 be32(const UInt8 *bytes)
{
	return (UInt32) bytes[0] << 24 | (UInt32) bytes[1] << 16 | (UInt32) bytes[2] << 8 | bytes[3];
}

static void append32(CFMutableDataRef data, UInt32 value)
{
	UInt8 bytes[] = {value >> 24, value >> 16, value >> 8, value};
	CFDataAppendBytes(data, bytes, sizeof(bytes));
}

static CFDataRef fileData(const FSSpec *spec)
{
	FSRef file;
	if (!spec || FSpMakeFSRef(spec, &file) != noErr)
		return NULL;
	CFURLRef url = CFURLCreateFromFSRef(NULL, &file);
	if (!url)
		return NULL;
	CFDataRef data = NULL;
	CFURLCreateDataAndPropertiesFromResource(NULL, url, &data, NULL, NULL, NULL);
	CFRelease(url);
	return data;
}

static CMError writeFile(const FSSpec *spec, Boolean replace, CFDataRef data)
{
	FSRef file;
	OSStatus status = FSpMakeFSRef(spec, &file);
	if (status == noErr && !replace)
		return dupFNErr;
	Boolean created = false;
	if (status == fnfErr) {
		status = FSpCreate(spec, 0, 0, -1);
		if (status == noErr) {
			created = true;
			status = FSpMakeFSRef(spec, &file);
		}
	}
	if (status == noErr) {
		CFURLRef url = CFURLCreateFromFSRef(NULL, &file);
		if (url) {
			status = CFURLWriteDataAndPropertiesToResource(url, data, NULL, NULL) ? noErr : ioErr;
			CFRelease(url);
		} else
			status = fnfErr;
	}
	if (created && status != noErr)
		FSpDelete(spec);
	return status;
}

static Boolean pngFile(CFDataRef file)
{
	static const UInt8 signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
	return CFDataGetLength(file) >= 8 && !memcmp(CFDataGetBytePtr(file), signature, 8);
}

static Boolean jpegFile(CFDataRef file)
{
	const UInt8 *bytes = CFDataGetBytePtr(file);
	return CFDataGetLength(file) >= 4 && bytes[0] == 0xff && bytes[1] == 0xd8;
}

static CFDataRef copyPNGProfile(CFDataRef file)
{
	const UInt8 *bytes = CFDataGetBytePtr(file);
	size_t length = CFDataGetLength(file);
	for (size_t offset = 8; length - offset >= 12;) {
		UInt32 size = be32(bytes + offset);
		if (size > length - offset - 12)
			break;
		if (!memcmp(bytes + offset + 4, "iCCP", 4)) {
			const UInt8 *start = bytes + offset + 8;
			const UInt8 *zero = memchr(start, 0, size);
			if (!zero || zero - start > 79 || zero + 2 >= start + size || zero[1])
				break;
			z_stream stream = {0};
			if (inflateInit(&stream) != Z_OK)
				return NULL;
			stream.next_in = (Bytef *) zero + 2;
			stream.avail_in = start + size - stream.next_in;
			CFMutableDataRef result = CFDataCreateMutable(NULL, 0);
			UInt8 output[4096];
			int status = Z_MEM_ERROR;
			if (result) {
				do {
					stream.next_out = output;
					stream.avail_out = sizeof(output);
					status = inflate(&stream, Z_NO_FLUSH);
					CFDataAppendBytes(result, output, sizeof(output) - stream.avail_out);
				} while (status == Z_OK && CFDataGetLength(result) < kMaximumICCSize);
				if (status != Z_STREAM_END) {
					CFRelease(result);
					result = NULL;
				}
			}
			inflateEnd(&stream);
			return result;
		}
		offset += size + 12;
	}
	return NULL;
}

static Boolean jpegSegment(const UInt8 *bytes, size_t length, size_t start, size_t *end, size_t *payload,
		UInt8 *marker)
{
	size_t position = start;
	if (position >= length || bytes[position++] != 0xff)
		return false;
	while (position < length && bytes[position] == 0xff)
		position++;
	if (position >= length)
		return false;
	*marker = bytes[position++];
	if (*marker == 0xda || *marker == 0xd9 || length - position < 2)
		return false;
	size_t size = (size_t) bytes[position] << 8 | bytes[position + 1];
	if (size < 2 || size > length - position)
		return false;
	*end = position + size;
	*payload = position + 2;
	return true;
}

static CFDataRef copyJPEGProfile(CFDataRef file)
{
	const UInt8 *bytes = CFDataGetBytePtr(file);
	size_t length = CFDataGetLength(file);
	const UInt8 *parts[256] = {0};
	size_t sizes[256] = {0}, offset = 2, end, payload;
	UInt8 marker, count = 0;
	while (jpegSegment(bytes, length, offset, &end, &payload, &marker)) {
		if (marker == 0xe2 && end - payload >= 14 && !memcmp(bytes + payload, "ICC_PROFILE", 12)) {
			UInt8 part = bytes[payload + 12];
			UInt8 total = bytes[payload + 13];
			if (!part || part > total || (count && total != count) || parts[part])
				return NULL;
			count = total;
			parts[part] = bytes + payload + 14;
			sizes[part] = end - payload - 14;
		}
		offset = end;
	}
	if (!count)
		return NULL;
	for (unsigned i = 1; i <= count; i++)
		if (!parts[i])
			return NULL;
	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
	if (data)
		for (unsigned i = 1; i <= count; i++)
			CFDataAppendBytes(data, parts[i], sizes[i]);
	return data;
}

static CFDataRef copyEmbeddedProfile(CFDataRef file)
{
	if (pngFile(file))
		return copyPNGProfile(file);
	if (jpegFile(file))
		return copyJPEGProfile(file);
	return NULL;
}

static Boolean writePNGChunk(CFMutableDataRef result, CFDataRef profile)
{
	const UInt8 label[] = {'i','C','C','P','I','C','C',0,0};
	uLong inputSize = CFDataGetLength(profile);
	uLongf capacity = compressBound(inputSize);
	UInt8 *compressed = malloc(capacity);
	if (!compressed)
		return false;
	int status = compress2(compressed, &capacity, CFDataGetBytePtr(profile), inputSize, Z_DEFAULT_COMPRESSION);
	if (status == Z_OK) {
		append32(result, capacity + sizeof(label) - 4);
		CFDataAppendBytes(result, label, sizeof(label));
		CFDataAppendBytes(result, compressed, capacity);
		uLong checksum = crc32(0, label, sizeof(label));
		append32(result, crc32(checksum, compressed, capacity));
	}
	free(compressed);
	return status == Z_OK;
}

static CFDataRef rewriteProfile(CFDataRef file, CFDataRef profile)
{
	if (profile && (CFDataGetLength(profile) <= 0 || CFDataGetLength(profile) > kMaximumICCSize))
		return NULL;
	CFMutableDataRef result = CFDataCreateMutable(NULL, 0);
	if (!result)
		return NULL;
	const UInt8 *bytes = CFDataGetBytePtr(file);
	size_t length = CFDataGetLength(file);
	if (pngFile(file)) {
		CFDataAppendBytes(result, bytes, 8);
		for (size_t offset = 8; length - offset >= 12;) {
			UInt32 size = be32(bytes + offset);
			const UInt8 *type = bytes + offset + 4;
			if (size > length - offset - 12)
				break;
			if (memcmp(type, "iCCP", 4) && (!profile || memcmp(type, "sRGB", 4)))
				CFDataAppendBytes(result, bytes + offset, size + 12);
			if (profile && !memcmp(type, "IHDR", 4) && !writePNGChunk(result, profile))
				break;
			if (!memcmp(type, "IEND", 4))
				return result;
			offset += size + 12;
		}
	} else if (jpegFile(file)) {
		CFDataAppendBytes(result, bytes, 2);
		if (profile) {
			const UInt8 *data = CFDataGetBytePtr(profile);
			size_t size = CFDataGetLength(profile);
			unsigned count = (size + 65518) / 65519;
			if (count > 255) {
				CFRelease(result);
				return NULL;
			}
			for (unsigned i = 1; i <= count; i++) {
				unsigned block = size > 65519 ? 65519 : size;
				unsigned segment = block + 16;
				UInt8 header[] = {0xff, 0xe2, segment >> 8, segment, 'I','C','C','_','P','R','O','F','I','L','E',0,i,count};
				CFDataAppendBytes(result, header, sizeof(header));
				CFDataAppendBytes(result, data, block);
				data += block;
				size -= block;
			}
		}
		size_t offset = 2, end, payload;
		UInt8 marker = 0;
		while (jpegSegment(bytes, length, offset, &end, &payload, &marker)) {
			if (marker != 0xe2 || end - payload < 14 || memcmp(bytes + payload, "ICC_PROFILE", 12))
				CFDataAppendBytes(result, bytes + offset, end - offset);
			offset = end;
		}
		if (marker == 0xda || marker == 0xd9) {
			CFDataAppendBytes(result, bytes + offset, length - offset);
			return result;
		}
	}
	CFRelease(result);
	return NULL;
}

static CGImageRef copyImage(CFDataRef data, CGImageSourceRef *source)
{
	*source = CGImageSourceCreateWithData(data, NULL);
	return *source ? CGImageSourceCreateImageAtIndex(*source, 0, NULL) : NULL;
}

static OSType imageSpace(CGImageRef image)
{
	CGColorSpaceRef space = CGImageGetColorSpace(image);
	if (!space)
		return 0;
	switch (CGColorSpaceGetModel(space)) {
		case kCGColorSpaceModelMonochrome: return cmGrayData;
		case kCGColorSpaceModelCMYK: return cmCMYKData;
		case kCGColorSpaceModelRGB:
		case kCGColorSpaceModelIndexed: return cmRGBData;
		default: return 0;
	}
}

CMError CMValidImage(const FSSpec *spec)
{
	OSType space;
	return CMGetImageSpace(spec, &space);
}

CMError CMGetImageSpace(const FSSpec *spec, OSType *space)
{
	if (!spec || !space)
		return paramErr;
	CFDataRef data = fileData(spec);
	if (!data)
		return fnfErr;
	CGImageSourceRef source;
	CGImageRef image = copyImage(data, &source);
	CFRelease(data);
	*space = image ? imageSpace(image) : 0;
	if (image)
		CGImageRelease(image);
	if (source)
		CFRelease(source);
	return *space ? noErr : cmUnsupportedDataType;
}

static CMError writeEmbedded(const FSSpec *from, const FSSpec *to, Boolean replace, CMProfileRef profile)
{
	if (!from || !to)
		return paramErr;
	if (profile && !_CMIsProfile(profile))
		return cmInvalidProfile;
	CFDataRef input = fileData(from);
	if (!input)
		return fnfErr;
	CFDataRef icc = profile ? ColorSyncProfileCopyData((ColorSyncProfileRef) profile, NULL) : NULL;
	CFDataRef result = !profile || icc ? rewriteProfile(input, icc) : NULL;
	CMError status = result ? writeFile(to, replace, result) : cmUnsupportedDataType;
	if (result)
		CFRelease(result);
	if (icc)
		CFRelease(icc);
	CFRelease(input);
	return status;
}

CMError CMEmbedImage(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl, CMProfileRef embProf)
{
	if (!_CMIsProfile(embProf))
		return cmInvalidProfile;
	OSType space;
	CMError status = CMGetImageSpace(specFrom, &space);
	if (status != noErr)
		return status;
	if (space != _CMProfileSpace(embProf))
		return cmErrIncompatibleProfile;
	return writeEmbedded(specFrom, specInto, repl, embProf);
}

CMError CMUnembedImage(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl)
{
	return writeEmbedded(specFrom, specInto, repl, NULL);
}

CMError CMCountImageProfiles(const FSSpec *spec, UInt32 *count)
{
	if (!spec || !count)
		return paramErr;
	CFDataRef data = fileData(spec);
	if (!data)
		return fnfErr;
	Boolean supported = jpegFile(data) || pngFile(data);
	CFDataRef profile = supported ? copyEmbeddedProfile(data) : NULL;
	*count = profile != NULL;
	if (profile)
		CFRelease(profile);
	CFRelease(data);
	return supported ? noErr : cmUnsupportedDataType;
}

CMError CMGetIndImageProfile(const FSSpec *spec, UInt32 index, CMProfileRef *prof)
{
	if (!spec || !prof)
		return paramErr;
	*prof = NULL;
	if (index != 1)
		return cmIndexRangeErr;
	CFDataRef data = fileData(spec);
	if (!data)
		return fnfErr;
	Boolean supported = jpegFile(data) || pngFile(data);
	CFDataRef embedded = supported ? copyEmbeddedProfile(data) : NULL;
	if (embedded) {
		*prof = (CMProfileRef) ColorSyncProfileCreate(embedded, NULL);
		CFRelease(embedded);
	}
	CFRelease(data);
	if (!supported)
		return cmUnsupportedDataType;
	return *prof ? noErr : cmProfileNotFound;
}

CMError CMSetIndImageProfile(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl, UInt32 index, CMProfileRef prof)
{
	if (index != 1)
		return cmIndexRangeErr;
	return prof ? CMEmbedImage(specFrom, specInto, repl, prof) : CMUnembedImage(specFrom, specInto, repl);
}

static CGImageRef transformImage(CGImageRef image, CGColorSpaceRef source, CGColorSpaceRef target)
{
	if (CGColorSpaceGetModel(target) != kCGColorSpaceModelRGB && CGColorSpaceGetModel(target) != kCGColorSpaceModelMonochrome)
		return NULL;
	CGImageRef tagged = source ? CGImageCreateCopyWithColorSpace(image, source) : CGImageRetain(image);
	if (!tagged)
		return NULL;
	size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
	unsigned channels = CGColorSpaceGetNumberOfComponents(target) + 1;
	CGContextRef context = width <= SIZE_MAX / channels ? CGBitmapContextCreate(NULL, width, height, 8,
		width * channels, target, (CGBitmapInfo) kCGImageAlphaPremultipliedLast) : NULL;
	CGImageRef result = NULL;
	if (context) {
		CGContextDrawImage(context, CGRectMake(0, 0, width, height), tagged);
		result = CGBitmapContextCreateImage(context);
		CGContextRelease(context);
	}
	CGImageRelease(tagged);
	return result;
}

static CMError matchFile(const FSSpec *from, const FSSpec *to, Boolean replace, UInt32 quality,
		CMProfileRef sourceProfile, CMProfileRef destinationProfile, CMProfileRef proofProfile)
{
	if (!from || !to)
		return paramErr;
	if (!_CMIsProfile(destinationProfile) || (sourceProfile && !_CMIsProfile(sourceProfile)) ||
		(proofProfile && !_CMIsProfile(proofProfile)))
		return cmInvalidProfile;
	CFDataRef data = fileData(from);
	if (!data)
		return fnfErr;
	CGImageSourceRef source;
	CGImageRef image = copyImage(data, &source);
	CMError status = cmUnsupportedDataType;
	if (image && (jpegFile(data) || pngFile(data))) {
		CFDataRef embedded = sourceProfile ? NULL : copyEmbeddedProfile(data);
		CGColorSpaceRef fromSpace = sourceProfile ? _CMCreateColorSpace(sourceProfile) :
			embedded ? CGColorSpaceCreateWithICCData(embedded) : NULL;
		CGColorSpaceRef toSpace = _CMCreateColorSpace(destinationProfile);
		CGColorSpaceRef proofSpace = proofProfile ? _CMCreateColorSpace(proofProfile) : NULL;
		CGImageRef proof = proofSpace ? transformImage(image, fromSpace, proofSpace) : NULL;
		CGImageRef transformed = toSpace && (!sourceProfile || fromSpace) && (!proofProfile || proof) ?
			transformImage(proof ? proof : image, proof ? NULL : fromSpace, toSpace) : NULL;
		if (transformed) {
			CFMutableDataRef storage = CFDataCreateMutable(NULL, 0);
			CGImageDestinationRef destination = storage ? CGImageDestinationCreateWithData(storage,
				CGImageSourceGetType(source), 1, NULL) : NULL;
			if (destination) {
				CGImageDestinationAddImage(destination, transformed, NULL);
				if (CGImageDestinationFinalize(destination)) {
					CFDataRef icc = ColorSyncProfileCopyData((ColorSyncProfileRef) destinationProfile, NULL);
					CFDataRef result = icc ? rewriteProfile(storage, icc) : NULL;
					if (result) {
						status = writeFile(to, replace, result);
						CFRelease(result);
					}
					if (icc)
						CFRelease(icc);
				}
				CFRelease(destination);
			}
			if (storage)
				CFRelease(storage);
			CGImageRelease(transformed);
		}
		if (proof)
			CGImageRelease(proof);
		if (proofSpace)
			CGColorSpaceRelease(proofSpace);
		if (toSpace)
			CGColorSpaceRelease(toSpace);
		if (fromSpace)
			CGColorSpaceRelease(fromSpace);
		if (embedded)
			CFRelease(embedded);
	}
	if (image)
		CGImageRelease(image);
	if (source)
		CFRelease(source);
	CFRelease(data);
	return status;
}

CMError CMMatchImage(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl, UInt32 qual,
		CMProfileRef srcProf, UInt32 srcIntent, CMProfileRef dstProf)
{
	return matchFile(specFrom, specInto, repl, qual, srcProf, dstProf, NULL);
}

CMError CMProofImage(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl, UInt32 qual,
		CMProfileRef srcProf, UInt32 srcIntent, CMProfileRef dstProf, CMProfileRef prfProf)
{
	if (!prfProf)
		return cmInvalidProfile;
	return matchFile(specFrom, specInto, repl, qual, srcProf, dstProf, prfProf);
}

static UInt16 be16(const UInt8 *bytes)
{
	return (UInt16) bytes[0] << 8 | bytes[1];
}

static double interpolate(const UInt8 *words, unsigned count, double value)
{
	double position = fmax(0, fmin(1, value)) * (count - 1);
	unsigned index = (unsigned) position;
	double from = be16(words + 2 * index);
	double to = index + 1 < count ? be16(words + 2 * (index + 1)) : from;
	return (from + (position - index) * (to - from)) / 65535;
}

struct LinkTable {
	const UInt8 *input, *lattice, *output;
	unsigned grid, inputSize, outputSize;
};

static Boolean parseRGBLink(CFDataRef tag, struct LinkTable *table)
{
	if (!tag || CFDataGetLength(tag) < 52)
		return false;
	const UInt8 *bytes = CFDataGetBytePtr(tag);
	if (be32(bytes) != 'mft2' || bytes[8] != 3 || bytes[9] != 3 || bytes[10] < 2)
		return false;
	for (unsigned i = 0; i < 9; i++)
		if (be32(bytes + 12 + 4 * i) != (i % 4 == 0 ? 65536 : 0))
			return false;
	table->grid = bytes[10];
	table->inputSize = be16(bytes + 48);
	table->outputSize = be16(bytes + 50);
	if (table->inputSize < 2 || table->outputSize < 2)
		return false;
	unsigned lattice = table->grid * table->grid * table->grid;
	if ((size_t) CFDataGetLength(tag) < 52 + 6 * (table->inputSize + lattice + table->outputSize))
		return false;
	table->input = bytes + 52;
	table->lattice = table->input + 6 * table->inputSize;
	table->output = table->lattice + 6 * lattice;
	return true;
}

static void linkPixel(const struct LinkTable *table, UInt8 *pixel)
{
	unsigned alpha = pixel[3];
	if (!alpha)
		return;
	unsigned cell[3];
	double fraction[3];
	for (unsigned i = 0; i < 3; i++) {
		double position = interpolate(table->input + 2 * i * table->inputSize, table->inputSize,
			(double) pixel[i] / alpha) * (table->grid - 1);
		cell[i] = (unsigned) position;
		if (cell[i] == table->grid - 1)
			cell[i]--;
		fraction[i] = position - cell[i];
	}
	double values[3] = {0, 0, 0};
	for (unsigned corner = 0; corner < 8; corner++) {
		unsigned index = 0;
		double weight = 1;
		for (unsigned i = 0; i < 3; i++) {
			Boolean upper = (corner >> i) & 1;
			index = index * table->grid + cell[i] + upper;
			weight *= upper ? fraction[i] : 1 - fraction[i];
		}
		for (unsigned i = 0; i < 3; i++)
			values[i] += weight * be16(table->lattice + 6 * index + 2 * i) / 65535;
	}
	for (unsigned i = 0; i < 3; i++)
		pixel[i] = round(alpha * interpolate(table->output + 2 * i * table->outputSize, table->outputSize, values[i]));
}

CMError CMLinkImage(const FSSpec *specFrom, const FSSpec *specInto, Boolean repl, UInt32 qual,
		CMProfileRef lnkProf, UInt32 lnkIntent)
{
	if (!specFrom || !specInto)
		return paramErr;
	if (!_CMIsProfile(lnkProf))
		return cmInvalidProfile;
	CFDataRef tag = ColorSyncProfileCopyTag((ColorSyncProfileRef) lnkProf, CFSTR("A2B0"));
	struct LinkTable table;
	if (!parseRGBLink(tag, &table)) {
		if (tag)
			CFRelease(tag);
		return cmCantConcatenateError;
	}
	CFDataRef input = fileData(specFrom);
	if (!input) {
		CFRelease(tag);
		return fnfErr;
	}
	CGImageSourceRef source;
	CGImageRef image = copyImage(input, &source);
	CMError status = cmUnsupportedDataType;
	if (image && imageSpace(image) == cmRGBData && (jpegFile(input) || pngFile(input))) {
		size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = space && width <= SIZE_MAX / 4 ? CGBitmapContextCreate(NULL, width, height, 8,
			width * 4, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast) : NULL;
		if (context) {
			CGImageRef untagged = CGImageCreateCopyWithColorSpace(image, space);
			if (untagged) {
				CGContextDrawImage(context, CGRectMake(0, 0, width, height), untagged);
				CGImageRelease(untagged);
				UInt8 *bytes = CGBitmapContextGetData(context);
				size_t stride = CGBitmapContextGetBytesPerRow(context);
				for (size_t y = 0; y < height; y++)
					for (size_t x = 0; x < width; x++)
						linkPixel(&table, bytes + y * stride + 4 * x);
				CGImageRef image = CGBitmapContextCreateImage(context);
				CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
				CGImageDestinationRef destination = data ? CGImageDestinationCreateWithData(data,
					CGImageSourceGetType(source), 1, NULL) : NULL;
				if (image && destination) {
					CGImageDestinationAddImage(destination, image, NULL);
					if (CGImageDestinationFinalize(destination))
						status = writeFile(specInto, repl, data);
				}
				if (destination)
					CFRelease(destination);
				if (data)
					CFRelease(data);
				if (image)
					CGImageRelease(image);
			}
			CGContextRelease(context);
		}
		if (space)
			CGColorSpaceRelease(space);
	}
	if (image)
		CGImageRelease(image);
	if (source)
		CFRelease(source);
	CFRelease(input);
	CFRelease(tag);
	return status;
}
#endif
