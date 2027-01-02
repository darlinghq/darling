/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

/*
 * Format descriptions, block buffers, sample buffers and the host time clock as CF objects.
 */

#include <CoreMedia/CoreMedia.h>
#include "CMAttachmentStore.h"
#include "CMClass.h"
#include <CoreFoundation/CFRuntime.h>
#include <CoreVideo/CoreVideo.h>
#include <Block.h>
#include <dispatch/dispatch.h>
#include <mach/mach_time.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#pragma mark - Format descriptions

struct opaqueCMFormatDescription {
	CFRuntimeBase base;
	CMMediaType mediaType;
	FourCharCode subType;
	CFDictionaryRef extensions;
	CMVideoDimensions dimensions;
	AudioStreamBasicDescription asbd;
	void *layout;
	size_t layoutSize;
	void *cookie;
	size_t cookieSize;
	CFArrayRef tagCollections; // of a tagged buffer group
};

static void formatDescriptionFinalize(CFTypeRef cf)
{
	struct opaqueCMFormatDescription *desc = (struct opaqueCMFormatDescription *)cf;
	if (desc->extensions != NULL)
		CFRelease(desc->extensions);
	if (desc->tagCollections != NULL)
		CFRelease(desc->tagCollections);
	free(desc->layout);
	free(desc->cookie);
}

static Boolean sameBytes(const void *a, size_t aSize, const void *b, size_t bSize)
{
	return aSize == bSize && (aSize == 0 || memcmp(a, b, aSize) == 0);
}

/* Descriptions of the same media type and subtype whose parameters and extensions are equal are
   equal. */
static Boolean formatDescriptionEqual(CFTypeRef cf1, CFTypeRef cf2)
{
	const struct opaqueCMFormatDescription *a = cf1, *b = cf2;
	if (a->mediaType != b->mediaType || a->subType != b->subType)
		return false;
	if (a->extensions != b->extensions && (a->extensions == NULL || b->extensions == NULL
		|| !CFEqual(a->extensions, b->extensions)))
		return false;
	if (a->tagCollections != b->tagCollections && (a->tagCollections == NULL || b->tagCollections == NULL
		|| !CFEqual(a->tagCollections, b->tagCollections)))
		return false;
	if (a->mediaType == kCMMediaType_Video)
		return a->dimensions.width == b->dimensions.width && a->dimensions.height == b->dimensions.height;
	if (a->mediaType == kCMMediaType_Audio)
		return memcmp(&a->asbd, &b->asbd, sizeof(a->asbd)) == 0
			&& sameBytes(a->layout, a->layoutSize, b->layout, b->layoutSize)
			&& sameBytes(a->cookie, a->cookieSize, b->cookie, b->cookieSize);
	return true;
}

static CFHashCode formatDescriptionHash(CFTypeRef cf)
{
	const struct opaqueCMFormatDescription *desc = cf;
	return (CFHashCode)desc->mediaType ^ ((CFHashCode)desc->subType << 1);
}

/* The text of macOS for a tagged buffer group's format; NULL leaves the others to CoreFoundation's own. */
static CFStringRef formatDescriptionText(CFTypeRef cf)
{
	const struct opaqueCMFormatDescription *desc = cf;
	if (desc->mediaType != kCMMediaType_TaggedBufferGroup)
		return NULL;
	return CFStringCreateWithFormat(CFGetAllocator(cf), NULL, CFSTR("<CMTaggedBufferGroupFormatDescription %p [%p]> {\n"
		"\tmediaType:'tbgr' \n\tmediaSubType:'tbgr' \n\tmediaSpecific: {\n\t\tsubType: 'tbgr' \n\t} \n"
		"\textensions: {(null)}\n}"), cf, CFGetAllocator(cf));
}

CM_CLASS(CMFormatDescription_, "CMFormatDescription", .finalize = formatDescriptionFinalize,
	.equal = formatDescriptionEqual, .hash = formatDescriptionHash, .copyDebugDesc = formatDescriptionText)

static struct opaqueCMFormatDescription *newFormatDescription(CFAllocatorRef allocator, CMMediaType mediaType,
	FourCharCode subType, CFDictionaryRef extensions)
{
	struct opaqueCMFormatDescription *desc = CM_NEW(struct opaqueCMFormatDescription *, CMFormatDescription_, allocator);
	if (desc == NULL)
		return NULL;
	desc->mediaType = mediaType;
	desc->subType = subType;
	desc->extensions = extensions != NULL ? CFDictionaryCreateCopy(allocator, extensions) : NULL;
	return desc;
}

CFTypeID CMFormatDescriptionGetTypeID(void) { return CMFormatDescription_GetTypeID(); }

CMFormatDescriptionRef _CMTaggedBufferGroupFormatDescriptionNew(CFAllocatorRef allocator, CFArrayRef tagCollections)
{
	struct opaqueCMFormatDescription *desc = newFormatDescription(allocator, kCMMediaType_TaggedBufferGroup, 'tbgr', NULL);
	if (desc != NULL)
		desc->tagCollections = CFRetain(tagCollections);
	return desc;
}

Boolean CMFormatDescriptionEqual(CMFormatDescriptionRef desc1, CMFormatDescriptionRef desc2)
{
	if (desc1 == NULL || desc2 == NULL)
		return desc1 == desc2;
	return CFEqual(desc1, desc2);
}

CMMediaType CMFormatDescriptionGetMediaType(CMFormatDescriptionRef desc) { return desc ? desc->mediaType : 0; }
FourCharCode CMFormatDescriptionGetMediaSubType(CMFormatDescriptionRef desc) { return desc ? desc->subType : 0; }
CFDictionaryRef CMFormatDescriptionGetExtensions(CMFormatDescriptionRef desc) { return desc ? desc->extensions : NULL; }

CFPropertyListRef CMFormatDescriptionGetExtension(CMFormatDescriptionRef desc, CFStringRef extensionKey)
{
	if (desc == NULL || desc->extensions == NULL || extensionKey == NULL)
		return NULL;
	return CFDictionaryGetValue(desc->extensions, extensionKey);
}

OSStatus CMVideoFormatDescriptionCreate(CFAllocatorRef allocator, CMVideoCodecType codecType, int32_t width,
	int32_t height, CFDictionaryRef extensions, CMVideoFormatDescriptionRef *formatDescriptionOut)
{
	if (formatDescriptionOut == NULL)
		return kCMFormatDescriptionError_InvalidParameter;
	*formatDescriptionOut = NULL;
	struct opaqueCMFormatDescription *desc = newFormatDescription(allocator, kCMMediaType_Video, codecType, extensions);
	if (desc == NULL)
		return kCMFormatDescriptionError_AllocationFailed;
	desc->dimensions = (CMVideoDimensions){ width, height };
	*formatDescriptionOut = desc;
	return noErr;
}

/* The extensions are the buffer's propagated attachments (its color, aspect and chroma keys), as
   Apple's are. */
OSStatus CMVideoFormatDescriptionCreateForImageBuffer(CFAllocatorRef allocator, CVImageBufferRef imageBuffer,
	CMVideoFormatDescriptionRef *formatDescriptionOut)
{
	if (formatDescriptionOut != NULL)
		*formatDescriptionOut = NULL;
	if (imageBuffer == NULL || formatDescriptionOut == NULL || CFGetTypeID(imageBuffer) != CVPixelBufferGetTypeID())
		return kCMFormatDescriptionError_InvalidParameter;
	CFDictionaryRef extensions = CVBufferCopyAttachments(imageBuffer, kCVAttachmentMode_ShouldPropagate);
	OSStatus status = CMVideoFormatDescriptionCreate(allocator, CVPixelBufferGetPixelFormatType(imageBuffer),
		(int32_t)CVPixelBufferGetWidth(imageBuffer), (int32_t)CVPixelBufferGetHeight(imageBuffer), extensions,
		formatDescriptionOut);
	if (extensions != NULL)
		CFRelease(extensions);
	return status;
}

Boolean CMVideoFormatDescriptionMatchesImageBuffer(CMVideoFormatDescriptionRef desc, CVImageBufferRef imageBuffer)
{
	if (desc == NULL || imageBuffer == NULL || desc->mediaType != kCMMediaType_Video
		|| CFGetTypeID(imageBuffer) != CVPixelBufferGetTypeID())
		return false;
	return desc->subType == CVPixelBufferGetPixelFormatType(imageBuffer)
		&& desc->dimensions.width == (int32_t)CVPixelBufferGetWidth(imageBuffer)
		&& desc->dimensions.height == (int32_t)CVPixelBufferGetHeight(imageBuffer);
}

CMVideoDimensions CMVideoFormatDescriptionGetDimensions(CMVideoFormatDescriptionRef videoDesc)
{
	if (videoDesc == NULL || videoDesc->mediaType != kCMMediaType_Video)
		return (CMVideoDimensions){ 0, 0 };
	return videoDesc->dimensions;
}

CMVideoCodecType CMVideoFormatDescriptionGetCodecType(CMVideoFormatDescriptionRef videoDesc)
{
	if (videoDesc == NULL)
		return 0;
	/* The codec type is the format description's media subtype; macOS does not check the media type. */
	return videoDesc->subType;
}

/* Only NULL -> false was observed via clean-room probe (in6-probe7-20261226) on macOS 26;
   the kCMFormatDescriptionExtension_ContainsAlphaChannel boolean lookup is inferred. */
Boolean FigVideoFormatDescriptionContainsAlphaChannel(CMFormatDescriptionRef videoDesc)
{
	if (videoDesc == NULL || videoDesc->mediaType != kCMMediaType_Video)
		return false;
	CFPropertyListRef value = CMFormatDescriptionGetExtension(videoDesc,
		kCMFormatDescriptionExtension_ContainsAlphaChannel);
	if (value == NULL || CFGetTypeID(value) != CFBooleanGetTypeID())
		return false;
	return CFBooleanGetValue((CFBooleanRef)value);
}

/* The decoder configuration record with the parameter sets of a video, or NULL if there is none of that length. */
static CFDataRef parameterSetRecord(CMFormatDescriptionRef videoDesc, CFStringRef atomName, CFIndex minimumLength)
{
	CFDictionaryRef atoms = videoDesc ? (CFDictionaryRef)CMFormatDescriptionGetExtension(videoDesc,
		kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms) : NULL;
	if (atoms == NULL || CFGetTypeID(atoms) != CFDictionaryGetTypeID())
		return NULL;
	CFDataRef record = CFDictionaryGetValue(atoms, atomName);
	if (record == NULL || CFGetTypeID(record) != CFDataGetTypeID() || CFDataGetLength(record) < minimumLength)
		return NULL;
	return record;
}

/* Reads count sets, each after its length of two bytes, and keeps the one that brings *index to 0. False if the record
   ends before them. */
static Boolean readParameterSets(const uint8_t **p, const uint8_t *end, unsigned count, size_t wanted, size_t *index,
	const uint8_t **found, size_t *foundSize)
{
	while (count-- > 0) {
		if (end - *p < 2)
			return false;
		size_t size = ((size_t)(*p)[0] << 8) | (*p)[1];
		*p += 2;
		if ((size_t)(end - *p) < size)
			return false;
		if ((*index)++ == wanted) {
			*found = *p;
			*foundSize = size;
		}
		*p += size;
	}
	return true;
}

static OSStatus returnParameterSet(const uint8_t *found, size_t foundSize, size_t index, size_t count, int nalLength,
	const uint8_t **parameterSetPointerOut, size_t *parameterSetSizeOut, size_t *parameterSetCountOut,
	int *NALUnitHeaderLengthOut)
{
	if (parameterSetCountOut != NULL)
		*parameterSetCountOut = count;
	if (NALUnitHeaderLengthOut != NULL)
		*NALUnitHeaderLengthOut = nalLength;
	if (parameterSetPointerOut != NULL)
		*parameterSetPointerOut = found;
	if (parameterSetSizeOut != NULL)
		*parameterSetSizeOut = foundSize;
	if (index >= count && (parameterSetPointerOut != NULL || parameterSetSizeOut != NULL))
		return kCMFormatDescriptionBridgeError_InvalidParameter;
	return noErr;
}

/* The parameter sets of an avcC atom among the extensions' sample description atoms. */
OSStatus CMVideoFormatDescriptionGetH264ParameterSetAtIndex(CMFormatDescriptionRef videoDesc, size_t parameterSetIndex,
	const uint8_t **parameterSetPointerOut, size_t *parameterSetSizeOut, size_t *parameterSetCountOut,
	int *NALUnitHeaderLengthOut)
{
	CFDataRef avcC = parameterSetRecord(videoDesc, CFSTR("avcC"), 7);
	if (avcC == NULL)
		return kCMFormatDescriptionError_InvalidParameter;
	const uint8_t *p = CFDataGetBytePtr(avcC), *end = p + CFDataGetLength(avcC);
	int nalLength = (p[4] & 3) + 1;
	const uint8_t *found = NULL;
	size_t foundSize = 0, count = 0;
	/* sequence sets, picture sets, and in the records of these profiles, after the chroma format and the bit depths,
	   sequence set extensions */
	int kinds = p[1] == 100 || p[1] == 110 || p[1] == 122 || p[1] == 144 ? 3 : 2;
	p += 5;
	for (int kind = 0; kind < kinds && p < end; kind++) {
		if (kind == 2) {
			if (end - p < 4)
				return kCMFormatDescriptionError_InvalidParameter;
			p += 3;
		}
		unsigned n = kind == 0 ? (*p++ & 0x1f) : *p++;
		if (!readParameterSets(&p, end, n, parameterSetIndex, &count, &found, &foundSize))
			return kCMFormatDescriptionError_InvalidParameter;
	}
	return returnParameterSet(found, foundSize, parameterSetIndex, count, nalLength, parameterSetPointerOut,
		parameterSetSizeOut, parameterSetCountOut, NALUnitHeaderLengthOut);
}

/* The parameter sets of an hvcC atom, in arrays by their types */
OSStatus CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(CMFormatDescriptionRef videoDesc, size_t parameterSetIndex,
	const uint8_t **parameterSetPointerOut, size_t *parameterSetSizeOut, size_t *parameterSetCountOut,
	int *NALUnitHeaderLengthOut)
{
	CFDataRef hvcC = parameterSetRecord(videoDesc, CFSTR("hvcC"), 0);
	if (hvcC == NULL)
		return kCMFormatDescriptionError_InvalidParameter;
	const uint8_t *p = CFDataGetBytePtr(hvcC), *end = p + CFDataGetLength(hvcC);
	if (end - p < 23 || p[0] != 1)
		return kCMFormatDescriptionBridgeError_InvalidParameter;
	int nalLength = (p[21] & 3) + 1;
	unsigned arrays = p[22];
	const uint8_t *found = NULL;
	size_t foundSize = 0, count = 0;
	p += 23;
	while (arrays-- > 0) {
		if (end - p < 3)
			return kCMFormatDescriptionBridgeError_InvalidParameter;
		unsigned n = (unsigned)p[1] << 8 | p[2];
		p += 3;
		if (!readParameterSets(&p, end, n, parameterSetIndex, &count, &found, &foundSize))
			return kCMFormatDescriptionBridgeError_InvalidParameter;
	}
	return returnParameterSet(found, foundSize, parameterSetIndex, count, nalLength, parameterSetPointerOut,
		parameterSetSizeOut, parameterSetCountOut, NALUnitHeaderLengthOut);
}

static void *copyBytes(const void *bytes, size_t size)
{
	if (bytes == NULL || size == 0)
		return NULL;
	void *copy = malloc(size);
	if (copy != NULL)
		memcpy(copy, bytes, size);
	return copy;
}

OSStatus CMAudioFormatDescriptionCreate(CFAllocatorRef allocator, const AudioStreamBasicDescription *asbd,
	size_t layoutSize, const AudioChannelLayout *layout, size_t magicCookieSize, const void *magicCookie,
	CFDictionaryRef extensions, CMAudioFormatDescriptionRef *formatDescriptionOut)
{
	if (formatDescriptionOut != NULL)
		*formatDescriptionOut = NULL;
	/* QUIRK: a non-zero layout or cookie size with a NULL pointer is not an error; the description is made
	   without that layout or cookie. Observed on macOS 10.14.4 and 26.7.3 (black-box, tier 2).
	   Test: test_quirk_audio_description_null_layout_with_size in coremedia_objects.c */
	if (asbd == NULL || formatDescriptionOut == NULL)
		return kCMFormatDescriptionError_InvalidParameter;
	struct opaqueCMFormatDescription *desc = newFormatDescription(allocator, kCMMediaType_Audio, asbd->mFormatID, extensions);
	if (desc == NULL)
		return kCMFormatDescriptionError_AllocationFailed;
	desc->asbd = *asbd;
	desc->layout = copyBytes(layout, layoutSize);
	desc->layoutSize = desc->layout ? layoutSize : 0;
	desc->cookie = copyBytes(magicCookie, magicCookieSize);
	desc->cookieSize = desc->cookie ? magicCookieSize : 0;
	*formatDescriptionOut = desc;
	return noErr;
}

const AudioStreamBasicDescription *CMAudioFormatDescriptionGetStreamBasicDescription(CMAudioFormatDescriptionRef desc)
{
	return desc != NULL && desc->mediaType == kCMMediaType_Audio ? &desc->asbd : NULL;
}

const AudioChannelLayout *CMAudioFormatDescriptionGetChannelLayout(CMAudioFormatDescriptionRef desc, size_t *sizeOut)
{
	if (sizeOut != NULL)
		*sizeOut = desc ? desc->layoutSize : 0;
	return desc ? desc->layout : NULL;
}

const void *CMAudioFormatDescriptionGetMagicCookie(CMAudioFormatDescriptionRef desc, size_t *sizeOut)
{
	if (sizeOut != NULL)
		*sizeOut = desc ? desc->cookieSize : 0;
	return desc ? desc->cookie : NULL;
}

#pragma mark - Block buffers

/* A buffer is a list of segments: a memory block it owns, or a range of a retained buffer (target).
   Segments are only ever appended, so the offset of a byte in a buffer never changes.

   "Measured" below means: a small public-API program run on macOS 26.7.3 (25G342), a GitHub-hosted
   Mac: https://github.com/cristim/darling/actions/runs/51292612550 */
struct blockSegment {
	size_t start;	// offset of the segment in the data of the buffer
	size_t offset;	// of the data in the memory block or in the target
	size_t length;
	CMBlockBufferRef target;
	void *memory;
	size_t blockLength;
	CFAllocatorRef blockAllocator;
	CMBlockBufferCustomBlockSource source;
	Boolean hasSource;
};

struct OpaqueCMBlockBuffer {
	CFRuntimeBase base;
	struct blockSegment *segments;
	size_t count;
	size_t capacity;
	size_t dataLength;
	CMAttachmentStore bearerAttachments;
};

static void blockBufferFinalize(CFTypeRef cf)
{
	struct OpaqueCMBlockBuffer *buffer = (struct OpaqueCMBlockBuffer *)cf;
	for (size_t i = 0; i < buffer->count; i++) {
		struct blockSegment *segment = &buffer->segments[i];
		if (segment->target != NULL)
			CFRelease(segment->target);
		if (segment->memory != NULL) {
			if (segment->hasSource) {
				if (segment->source.FreeBlock != NULL)
					segment->source.FreeBlock(segment->source.refCon, segment->memory, segment->blockLength);
			} else if (segment->blockAllocator != kCFAllocatorNull) {
				CFAllocatorDeallocate(segment->blockAllocator, segment->memory);
			}
		}
		if (segment->blockAllocator != NULL)
			CFRelease(segment->blockAllocator);
	}
	free(buffer->segments);
	CMAttachmentStoreRelease(&buffer->bearerAttachments);
}

CM_CLASS(CMBlockBuffer_, "CMBlockBuffer", .finalize = blockBufferFinalize)

CFTypeID CMBlockBufferGetTypeID(void) { return CMBlockBuffer_GetTypeID(); }

static Boolean reserveSegments(struct OpaqueCMBlockBuffer *buffer, size_t more)
{
	if (more <= buffer->capacity - buffer->count)
		return true;
	size_t limit = SIZE_MAX / sizeof(*buffer->segments);
	if (more > limit - buffer->count)
		return false;
	size_t needed = buffer->count + more;
	size_t capacity = buffer->capacity > needed / 2 && buffer->capacity <= limit / 2 ? buffer->capacity * 2 : needed;
	struct blockSegment *segments = realloc(buffer->segments, capacity * sizeof(*segments));
	if (segments == NULL)
		return false;
	buffer->segments = segments;
	buffer->capacity = capacity;
	return true;
}

/* The caller has reserved the room and checked that the total length does not overflow. */
static void addSegment(struct OpaqueCMBlockBuffer *buffer, struct blockSegment segment)
{
	segment.start = buffer->dataLength;
	buffer->segments[buffer->count++] = segment;
	buffer->dataLength += segment.length;
	if (segment.target != NULL)
		CFRetain(segment.target);
}

/* The longest run from an offset that stays in one memory block, found by following references. */
struct blockPiece {
	CMBlockBufferRef buffer;	// the last buffer reached, and the offset in its data
	size_t offset;
	size_t length;
	struct blockSegment *block;	// NULL where a reference reaches past the data of its target
	char *bytes;			// NULL there, and in a block that is not allocated yet
};

static struct blockPiece pieceAt(CMBlockBufferRef buffer, size_t offset, size_t limit)
{
	struct blockSegment *block = NULL;
	size_t within = 0;
	while (offset < buffer->dataLength) {
		/* the last segment that starts at or before the offset */
		size_t low = 0, high = buffer->count;
		while (high - low > 1) {
			size_t middle = low + (high - low) / 2;
			if (buffer->segments[middle].start <= offset)
				low = middle;
			else
				high = middle;
		}
		struct blockSegment *segment = &buffer->segments[low];
		within = offset - segment->start;
		if (segment->length - within < limit)
			limit = segment->length - within;
		if (segment->target == NULL) {
			block = segment;
			break;
		}
		offset = segment->offset + within;
		buffer = segment->target;
	}
	char *bytes = block != NULL && block->memory != NULL ? (char *)block->memory + block->offset + within : NULL;
	return (struct blockPiece){ buffer, offset, limit, block, bytes };
}

/* Memory is taken from the custom source, or the block allocator, and freed the same way;
   kCFAllocatorNull frees nothing. A block given without memory is only allocated when asked for. */
static OSStatus assureSegment(struct blockSegment *segment)
{
	if (segment->memory != NULL)
		return kCMBlockBufferNoErr;
	if (segment->hasSource)
		segment->memory = segment->source.AllocateBlock(segment->source.refCon, segment->blockLength);
	else
		segment->memory = CFAllocatorAllocate(segment->blockAllocator, segment->blockLength, 0);
	return segment->memory != NULL ? kCMBlockBufferNoErr : kCMBlockBufferBlockAllocationFailedErr;
}

/* Why the bytes of a piece cannot be reached. Measured: a reference past the data of an empty
   target gives the bad offset error. GUESS: one past the data of another target does too. */
static OSStatus pieceError(struct blockPiece piece)
{
	return piece.block == NULL ? kCMBlockBufferBadOffsetParameterErr : kCMBlockBufferUnallocatedBlockErr;
}

/* Allocates every block that can be reached. The empty buffer error reports a reference to a buffer
   that is still empty (measured). GUESS: the other blocks are allocated before it is reported. */
static OSStatus assureMemory(struct OpaqueCMBlockBuffer *buffer)
{
	Boolean emptyTarget = false;
	OSStatus status = kCMBlockBufferNoErr;
	for (size_t i = 0; i < buffer->count && status == kCMBlockBufferNoErr; i++) {
		struct blockSegment *segment = &buffer->segments[i];
		if (segment->target == NULL) {
			status = assureSegment(segment);
			continue;
		}
		for (size_t done = 0; done < segment->length && status == kCMBlockBufferNoErr;) {
			struct blockPiece piece = pieceAt(segment->target, segment->offset + done, segment->length - done);
			if (piece.block != NULL)
				status = assureSegment(piece.block);
			else if (piece.buffer->count == 0)
				emptyTarget = true;
			done += piece.length;
		}
	}
	return status == kCMBlockBufferNoErr && emptyTarget ? kCMBlockBufferEmptyBBufErr : status;
}

/* A new buffer without segments; capacity is the number to make room for. */
static OSStatus newBlockBuffer(CFAllocatorRef structureAllocator, size_t capacity, CMBlockBufferRef *blockBufferOut)
{
	if (blockBufferOut == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	*blockBufferOut = NULL;
	struct OpaqueCMBlockBuffer *buffer = CM_NEW(struct OpaqueCMBlockBuffer *, CMBlockBuffer_, structureAllocator);
	if (buffer == NULL)
		return kCMBlockBufferStructureAllocationFailedErr;
	if (!reserveSegments(buffer, capacity)) {
		CFRelease(buffer);
		return kCMBlockBufferStructureAllocationFailedErr;
	}
	*blockBufferOut = buffer;
	return kCMBlockBufferNoErr;
}

OSStatus CMBlockBufferCreateEmpty(CFAllocatorRef structureAllocator, uint32_t subBlockCapacity,
	CMBlockBufferFlags flags, CMBlockBufferRef *blockBufferOut)
{
	return newBlockBuffer(structureAllocator, subBlockCapacity, blockBufferOut);
}

/* Whether a range starts in, and does not reach past, the bytes there are. The errors are the ones of macOS
   26.7.3 (black-box). Test: tests/src/coremedia_block_buffer_ranges.c */
static OSStatus checkRange(size_t available, size_t offset, size_t length)
{
	if (offset >= available)
		return kCMBlockBufferBadOffsetParameterErr;
	return length > available - offset ? kCMBlockBufferBadLengthParameterErr : kCMBlockBufferNoErr;
}

/* On failure the buffer is unchanged and the memory block still belongs to the caller. A data length of 0
   is refused. */
OSStatus CMBlockBufferAppendMemoryBlock(CMBlockBufferRef theBuffer, void *memoryBlock, size_t blockLength,
	CFAllocatorRef blockAllocator, const CMBlockBufferCustomBlockSource *customBlockSource, size_t offsetToData,
	size_t dataLength, CMBlockBufferFlags flags)
{
	if (theBuffer == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	if (blockLength == 0 || dataLength == 0)
		return kCMBlockBufferBadLengthParameterErr;
	OSStatus status = checkRange(blockLength, offsetToData, dataLength);
	if (status != kCMBlockBufferNoErr)
		return status;
	if (dataLength > SIZE_MAX - theBuffer->dataLength)
		return kCMBlockBufferBadLengthParameterErr;
	/* measured: a source that would have to allocate and cannot is refused at once */
	if (customBlockSource != NULL && (customBlockSource->version != kCMBlockBufferCustomBlockSourceVersion
		|| (memoryBlock == NULL && customBlockSource->AllocateBlock == NULL)))
		return kCMBlockBufferBadCustomBlockSourceErr;
	if (!reserveSegments(theBuffer, 1))
		return kCMBlockBufferStructureAllocationFailedErr;
	struct blockSegment segment = { .offset = offsetToData, .length = dataLength, .memory = memoryBlock,
		.blockLength = blockLength };
	if (customBlockSource != NULL) {
		segment.source = *customBlockSource;
		segment.hasSource = true;
	} else {
		segment.blockAllocator = CFRetain(blockAllocator != NULL ? blockAllocator : CFAllocatorGetDefault());
	}
	if ((flags & kCMBlockBufferAssureMemoryNowFlag) != 0) {
		status = assureSegment(&segment);
		if (status != kCMBlockBufferNoErr) {
			if (segment.blockAllocator != NULL)
				CFRelease(segment.blockAllocator);
			return status;
		}
	}
	addSegment(theBuffer, segment);
	return kCMBlockBufferNoErr;
}

OSStatus CMBlockBufferCreateWithMemoryBlock(CFAllocatorRef structureAllocator, void *memoryBlock, size_t blockLength,
	CFAllocatorRef blockAllocator, const CMBlockBufferCustomBlockSource *customBlockSource, size_t offsetToData,
	size_t dataLength, CMBlockBufferFlags flags, CMBlockBufferRef *blockBufferOut)
{
	OSStatus status = newBlockBuffer(structureAllocator, 1, blockBufferOut);
	if (status != kCMBlockBufferNoErr)
		return status;
	status = CMBlockBufferAppendMemoryBlock(*blockBufferOut, memoryBlock, blockLength, blockAllocator,
		customBlockSource, offsetToData, dataLength, flags);
	if (status != kCMBlockBufferNoErr) {
		CFRelease(*blockBufferOut);
		*blockBufferOut = NULL;
	}
	return status;
}

/* Whether from is to, or reaches it through references. Appends keep the references free of cycles. */
static Boolean refersTo(CMBlockBufferRef from, CMBlockBufferRef to)
{
	if (from == to)
		return true;
	CFMutableSetRef seen = CFSetCreateMutable(NULL, 0, NULL);
	CFMutableArrayRef pending = CFArrayCreateMutable(NULL, 0, NULL);
	CFArrayAppendValue(pending, from);
	Boolean found = false;
	while (!found && CFArrayGetCount(pending) > 0) {
		CFIndex last = CFArrayGetCount(pending) - 1;
		CMBlockBufferRef buffer = (CMBlockBufferRef)CFArrayGetValueAtIndex(pending, last);
		CFArrayRemoveValueAtIndex(pending, last);
		for (size_t i = 0; i < buffer->count && !found; i++) {
			CMBlockBufferRef target = buffer->segments[i].target;
			if (target == to) {
				found = true;
			} else if (target != NULL && !CFSetContainsValue(seen, target)) {
				CFSetAddValue(seen, target);
				CFArrayAppendValue(pending, target);
			}
		}
	}
	CFRelease(pending);
	CFRelease(seen);
	return found;
}

/* A dataLength of 0 takes what the target holds from offsetToData on, at the time of the call. Unless
   told not to, the new segments target the buffers that own the memory, so that references to references
   do not nest. On failure nothing is appended. */
OSStatus CMBlockBufferAppendBufferReference(CMBlockBufferRef theBuffer, CMBlockBufferRef targetBBuf,
	size_t offsetToData, size_t dataLength, CMBlockBufferFlags flags)
{
	if (theBuffer == NULL || targetBBuf == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	size_t targetLength = targetBBuf->dataLength;
	if ((flags & kCMBlockBufferPermitEmptyReferenceFlag) == 0) {
		/* the errors are the measured ones */
		if (targetLength == 0)
			return kCMBlockBufferEmptyBBufErr;
		if (offsetToData >= targetLength)
			return kCMBlockBufferBadOffsetParameterErr;
		if (dataLength > targetLength - offsetToData)
			return kCMBlockBufferBadLengthParameterErr;
	}
	size_t length = dataLength != 0 ? dataLength : offsetToData < targetLength ? targetLength - offsetToData : 0;
	/* measured through CreateWithBufferReference of an empty target: an empty reference is refused, also
	   when permitted. GUESS: at the end of a target with data too. */
	if (length == 0 || length > SIZE_MAX - offsetToData || length > SIZE_MAX - theBuffer->dataLength)
		return kCMBlockBufferBadLengthParameterErr;
	/* Differs from macOS: it accepts a buffer appended to itself, or to one that refers back to it (measured).
	   Here a reference that would make a cycle, which would never be freed, is refused. Only the
	   buffers that the new segments will target can close one. */
	Boolean direct = (flags & kCMBlockBufferDontOptimizeDepthFlag) != 0;
	if (direct && refersTo(targetBBuf, theBuffer))
		return kCMBlockBufferBadPointerParameterErr;
	size_t pieces = direct ? 1 : 0;
	for (size_t done = 0; !direct && done < length; pieces++) {
		struct blockPiece piece = pieceAt(targetBBuf, offsetToData + done, length - done);
		if (refersTo(piece.buffer, theBuffer))
			return kCMBlockBufferBadPointerParameterErr;
		done += piece.length;
	}
	if (!reserveSegments(theBuffer, pieces))
		return kCMBlockBufferStructureAllocationFailedErr;
	if (direct) {
		addSegment(theBuffer, (struct blockSegment){ .offset = offsetToData, .length = length, .target = targetBBuf });
		return kCMBlockBufferNoErr;
	}
	for (size_t done = 0; done < length;) {
		struct blockPiece piece = pieceAt(targetBBuf, offsetToData + done, length - done);
		addSegment(theBuffer, (struct blockSegment){ .offset = piece.offset, .length = piece.length,
			.target = piece.buffer });
		done += piece.length;
	}
	return kCMBlockBufferNoErr;
}

OSStatus CMBlockBufferCreateWithBufferReference(CFAllocatorRef structureAllocator, CMBlockBufferRef bufferReference,
	size_t offsetToData, size_t dataLength, CMBlockBufferFlags flags, CMBlockBufferRef *blockBufferOut)
{
	OSStatus status = newBlockBuffer(structureAllocator, 1, blockBufferOut);
	if (status != kCMBlockBufferNoErr)
		return status;
	/* measured: a dataLength of 0 means the rest of the data, as when appending a reference */
	status = CMBlockBufferAppendBufferReference(*blockBufferOut, bufferReference, offsetToData, dataLength, flags);
	if (status != kCMBlockBufferNoErr) {
		CFRelease(*blockBufferOut);
		*blockBufferOut = NULL;
	}
	return status;
}

OSStatus CMBlockBufferAssureBlockMemory(CMBlockBufferRef theBuffer)
{
	if (theBuffer == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	/* documented to fail on an empty buffer; the error is the measured one */
	return theBuffer->count == 0 ? kCMBlockBufferEmptyBBufErr : assureMemory(theBuffer);
}

size_t CMBlockBufferGetDataLength(CMBlockBufferRef theBuffer) { return theBuffer ? theBuffer->dataLength : 0; }

/* Empty means without any memory block or reference.
   QUIRK: NULL is empty too, although the documentation says otherwise. Evidence: measured. Test:
   tests/src/coremedia_block_buffer_segments.c. */
Boolean CMBlockBufferIsEmpty(CMBlockBufferRef theBuffer) { return theBuffer == NULL || theBuffer->count == 0; }

/* A length of 0 means the rest of the data. Blocks that happen to be adjacent in memory are not
   treated as one (measured). */
Boolean CMBlockBufferIsRangeContiguous(CMBlockBufferRef theBuffer, size_t offset, size_t length)
{
	if (theBuffer == NULL || offset >= theBuffer->dataLength || length > theBuffer->dataLength - offset)
		return false;
	if (length == 0)
		length = theBuffer->dataLength - offset;
	struct blockPiece piece = pieceAt(theBuffer, offset, length);
	return piece.bytes != NULL && piece.length == length;
}

OSStatus CMBlockBufferGetDataPointer(CMBlockBufferRef theBuffer, size_t offset, size_t *lengthAtOffsetOut,
	size_t *totalLengthOut, char **dataPointerOut)
{
	if (theBuffer == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	if (lengthAtOffsetOut != NULL)
		*lengthAtOffsetOut = 0;
	if (totalLengthOut != NULL)
		*totalLengthOut = theBuffer->dataLength;
	if (dataPointerOut != NULL)
		*dataPointerOut = NULL;
	if (offset >= theBuffer->dataLength)
		return kCMBlockBufferBadOffsetParameterErr;	// measured also for an empty buffer
	struct blockPiece piece = pieceAt(theBuffer, offset, theBuffer->dataLength - offset);
	if (piece.bytes == NULL)
		return pieceError(piece);
	if (lengthAtOffsetOut != NULL)
		*lengthAtOffsetOut = piece.length;
	if (dataPointerOut != NULL)
		*dataPointerOut = piece.bytes;
	return kCMBlockBufferNoErr;
}

OSStatus CMBlockBufferCopyDataBytes(CMBlockBufferRef theSourceBuffer, size_t offsetToData, size_t dataLength,
	void *destination)
{
	if (theSourceBuffer == NULL || destination == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	/* measured: copying nothing is a bad length, also from an empty buffer */
	if (dataLength == 0)
		return kCMBlockBufferBadLengthParameterErr;
	if (theSourceBuffer->dataLength == 0)
		return kCMBlockBufferEmptyBBufErr;
	OSStatus status = checkRange(theSourceBuffer->dataLength, offsetToData, dataLength);
	if (status != kCMBlockBufferNoErr)
		return status;
	for (size_t done = 0; done < dataLength;) {
		struct blockPiece piece = pieceAt(theSourceBuffer, offsetToData + done, dataLength - done);
		if (piece.bytes == NULL)
			return pieceError(piece);
		memcpy((char *)destination + done, piece.bytes, piece.length);
		done += piece.length;
	}
	return kCMBlockBufferNoErr;
}

/* Allocates what is not yet allocated, then makes sure that all of the range can be written, so that
   a failure leaves the data as it was. */
static OSStatus prepareWrite(CMBlockBufferRef buffer, size_t offset, size_t length)
{
	OSStatus status = assureMemory(buffer);
	/* GUESS: a reference to an empty buffer only matters when the range runs through it */
	if (status != kCMBlockBufferNoErr && status != kCMBlockBufferEmptyBBufErr)
		return status;
	for (size_t done = 0; done < length;) {
		struct blockPiece piece = pieceAt(buffer, offset + done, length - done);
		if (piece.bytes == NULL)
			return pieceError(piece);
		done += piece.length;
	}
	return kCMBlockBufferNoErr;
}

OSStatus CMBlockBufferFillDataBytes(char fillByte, CMBlockBufferRef destinationBuffer, size_t offsetIntoDestination,
	size_t dataLength)
{
	if (destinationBuffer == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	if (destinationBuffer->dataLength == 0)
		return kCMBlockBufferEmptyBBufErr;
	OSStatus status = checkRange(destinationBuffer->dataLength, offsetIntoDestination, dataLength);
	if (status != kCMBlockBufferNoErr || dataLength == 0)
		return status;	// measured: unlike replacing nothing, filling nothing succeeds
	status = prepareWrite(destinationBuffer, offsetIntoDestination, dataLength);
	if (status != kCMBlockBufferNoErr)
		return status;
	for (size_t done = 0; done < dataLength;) {
		struct blockPiece piece = pieceAt(destinationBuffer, offsetIntoDestination + done, dataLength - done);
		memset(piece.bytes, fillByte, piece.length);
		done += piece.length;
	}
	return kCMBlockBufferNoErr;
}

/* The range itself when it is contiguous and no copy was asked for, else an allocated copy of it. */
OSStatus CMBlockBufferCreateContiguous(CFAllocatorRef structureAllocator, CMBlockBufferRef sourceBuffer,
	CFAllocatorRef blockAllocator, const CMBlockBufferCustomBlockSource *customBlockSource, size_t offsetToData,
	size_t dataLength, CMBlockBufferFlags flags, CMBlockBufferRef *blockBufferOut)
{
	if (blockBufferOut == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	*blockBufferOut = NULL;
	if (sourceBuffer == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	/* The errors are the measured ones. Differs from macOS: it leaves the output as it was for these
	   three; it is NULL here. */
	if (sourceBuffer->dataLength == 0)
		return kCMBlockBufferEmptyBBufErr;
	if (offsetToData >= sourceBuffer->dataLength)
		return kCMBlockBufferBadOffsetParameterErr;
	if (dataLength > sourceBuffer->dataLength - offsetToData)
		return kCMBlockBufferBadLengthParameterErr;
	if (dataLength == 0)
		dataLength = sourceBuffer->dataLength - offsetToData;
	/* measured: the custom block source is only looked at when a copy is made */
	if ((flags & kCMBlockBufferAlwaysCopyDataFlag) == 0
		&& CMBlockBufferIsRangeContiguous(sourceBuffer, offsetToData, dataLength))
		return CMBlockBufferCreateWithBufferReference(structureAllocator, sourceBuffer, offsetToData, dataLength,
			flags, blockBufferOut);

	CMBlockBufferRef copy = NULL;
	OSStatus status = CMBlockBufferCreateWithMemoryBlock(structureAllocator, NULL, dataLength, blockAllocator,
		customBlockSource, 0, dataLength, flags | kCMBlockBufferAssureMemoryNowFlag, &copy);
	if (status != kCMBlockBufferNoErr)
		return status;
	/* measured: an unallocated source gives the unallocated block error */
	status = CMBlockBufferCopyDataBytes(sourceBuffer, offsetToData, dataLength, copy->segments[0].memory);
	if (status != kCMBlockBufferNoErr) {
		CFRelease(copy);
		return status;
	}
	*blockBufferOut = copy;
	return kCMBlockBufferNoErr;
}

/* A pointer into the buffer when the range is contiguous, else into temporaryBlock with a copy. */
OSStatus CMBlockBufferAccessDataBytes(CMBlockBufferRef theBuffer, size_t offset, size_t length,
	void *temporaryBlock, char **returnedPointerOut)
{
	if (returnedPointerOut == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	*returnedPointerOut = NULL;
	/* measured: temporaryBlock is required even when nothing has to be copied */
	if (theBuffer == NULL || temporaryBlock == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	/* The measured error. Differs from macOS: for a length of 0 it leaves the pointer as it was; it is
	   NULL here. */
	if (length == 0)
		return kCMBlockBufferBadLengthParameterErr;
	OSStatus status = checkRange(theBuffer->dataLength, offset, length);
	if (status != kCMBlockBufferNoErr)
		return status;
	struct blockPiece piece = pieceAt(theBuffer, offset, length);
	if (piece.bytes != NULL && piece.length == length) {
		*returnedPointerOut = piece.bytes;
		return kCMBlockBufferNoErr;
	}
	status = CMBlockBufferCopyDataBytes(theBuffer, offset, length, temporaryBlock);
	if (status == kCMBlockBufferNoErr)
		*returnedPointerOut = temporaryBlock;
	return status;
}

/* Allocates the memory of the whole buffer first, as documented. */
OSStatus CMBlockBufferReplaceDataBytes(const void *sourceBytes, CMBlockBufferRef destinationBuffer,
	size_t offsetIntoDestination, size_t dataLength)
{
	if (sourceBytes == NULL || destinationBuffer == NULL)
		return kCMBlockBufferBadPointerParameterErr;
	/* measured: replacing nothing is a bad length, also in an empty buffer */
	if (dataLength == 0)
		return kCMBlockBufferBadLengthParameterErr;
	if (destinationBuffer->dataLength == 0)
		return kCMBlockBufferEmptyBBufErr;
	OSStatus status = checkRange(destinationBuffer->dataLength, offsetIntoDestination, dataLength);
	if (status != kCMBlockBufferNoErr)
		return status;
	status = prepareWrite(destinationBuffer, offsetIntoDestination, dataLength);
	if (status != kCMBlockBufferNoErr)
		return status;
	for (size_t done = 0; done < dataLength;) {
		struct blockPiece piece = pieceAt(destinationBuffer, offsetIntoDestination + done, dataLength - done);
		memmove(piece.bytes, (const char *)sourceBytes + done, piece.length);
		done += piece.length;
	}
	return kCMBlockBufferNoErr;
}

#pragma mark - Sample buffers

struct opaqueCMSampleBuffer {
	CFRuntimeBase base;
	CMBlockBufferRef dataBuffer;
	CVImageBufferRef imageBuffer;
	CMFormatDescriptionRef formatDescription;
	CMItemCount numSamples;
	CMSampleTimingInfo *timing;
	CMItemCount numTiming;
	size_t *sizes;
	CMItemCount numSizes;
	CFMutableArrayRef attachments;
	Boolean dataReady;
	OSStatus dataFailure;	// noErr until the data has failed
	CMSampleBufferRef tracked;	// the original of a copy made before the data was ready
	CMSampleBufferMakeDataReadyCallback makeDataReady;
	void *makeDataReadyRefcon;
	CMSampleBufferMakeDataReadyHandler makeDataReadyHandler;
	CMAttachmentStore bearerAttachments;
};

static void sampleBufferFinalize(CFTypeRef cf)
{
	struct opaqueCMSampleBuffer *sbuf = (struct opaqueCMSampleBuffer *)cf;
	if (sbuf->dataBuffer != NULL)
		CFRelease(sbuf->dataBuffer);
	if (sbuf->imageBuffer != NULL)
		CFRelease(sbuf->imageBuffer);
	if (sbuf->formatDescription != NULL)
		CFRelease(sbuf->formatDescription);
	if (sbuf->attachments != NULL)
		CFRelease(sbuf->attachments);
	if (sbuf->tracked != NULL)
		CFRelease(sbuf->tracked);
	if (sbuf->makeDataReadyHandler != NULL)
		Block_release(sbuf->makeDataReadyHandler);
	free(sbuf->timing);
	free(sbuf->sizes);
	CMAttachmentStoreRelease(&sbuf->bearerAttachments);
}

CM_CLASS(CMSampleBuffer_, "CMSampleBuffer", .finalize = sampleBufferFinalize)

CFTypeID CMSampleBufferGetTypeID(void) { return CMSampleBuffer_GetTypeID(); }

static struct opaqueCMSampleBuffer *newSampleBuffer(CFAllocatorRef allocator, CMFormatDescriptionRef formatDescription,
	CMItemCount numSamples, CMItemCount numSampleTimingEntries, const CMSampleTimingInfo *sampleTimingArray,
	CMItemCount numSampleSizeEntries, const size_t *sampleSizeArray, OSStatus *status)
{
	if (numSamples < 0 || numSampleTimingEntries < 0 || numSampleSizeEntries < 0
		|| (numSampleTimingEntries > 0 && sampleTimingArray == NULL) || (numSampleSizeEntries > 0 && sampleSizeArray == NULL)
		|| (numSampleTimingEntries > 1 && numSampleTimingEntries != numSamples)
		|| (numSampleSizeEntries > 1 && numSampleSizeEntries != numSamples)) {
		*status = kCMSampleBufferError_InvalidEntryCount;
		return NULL;
	}
	struct opaqueCMSampleBuffer *sbuf = CM_NEW(struct opaqueCMSampleBuffer *, CMSampleBuffer_, allocator);
	if (sbuf == NULL) {
		*status = kCMSampleBufferError_AllocationFailed;
		return NULL;
	}
	sbuf->formatDescription = formatDescription ? CFRetain(formatDescription) : NULL;
	sbuf->numSamples = numSamples;
	sbuf->timing = copyBytes(sampleTimingArray, numSampleTimingEntries * sizeof(CMSampleTimingInfo));
	sbuf->numTiming = sbuf->timing ? numSampleTimingEntries : 0;
	sbuf->sizes = copyBytes(sampleSizeArray, numSampleSizeEntries * sizeof(size_t));
	sbuf->numSizes = sbuf->sizes ? numSampleSizeEntries : 0;
	*status = noErr;
	return sbuf;
}

/* A buffer that is not ready is made ready by the callback when CMSampleBufferMakeDataReady asks for
   it, not at creation. */
static void setDataReady(struct opaqueCMSampleBuffer *sbuf, Boolean dataReady,
	CMSampleBufferMakeDataReadyCallback callback, void *refcon)
{
	sbuf->dataReady = dataReady;
	if (!dataReady) {
		sbuf->makeDataReady = callback;
		sbuf->makeDataReadyRefcon = refcon;
	}
}

OSStatus CMSampleBufferCreate(CFAllocatorRef allocator, CMBlockBufferRef dataBuffer, Boolean dataReady,
	CMSampleBufferMakeDataReadyCallback makeDataReadyCallback, void *makeDataReadyRefcon,
	CMFormatDescriptionRef formatDescription, CMItemCount numSamples, CMItemCount numSampleTimingEntries,
	const CMSampleTimingInfo *sampleTimingArray, CMItemCount numSampleSizeEntries, const size_t *sampleSizeArray,
	CMSampleBufferRef *sampleBufferOut)
{
	if (sampleBufferOut == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	*sampleBufferOut = NULL;
	OSStatus status;
	struct opaqueCMSampleBuffer *sbuf = newSampleBuffer(allocator, formatDescription, numSamples,
		numSampleTimingEntries, sampleTimingArray, numSampleSizeEntries, sampleSizeArray, &status);
	if (sbuf == NULL)
		return status;
	sbuf->dataBuffer = dataBuffer ? (CMBlockBufferRef)CFRetain(dataBuffer) : NULL;
	setDataReady(sbuf, dataReady, makeDataReadyCallback, makeDataReadyRefcon);
	*sampleBufferOut = sbuf;
	return noErr;
}

OSStatus CMSampleBufferCreateReady(CFAllocatorRef allocator, CMBlockBufferRef dataBuffer,
	CMFormatDescriptionRef formatDescription, CMItemCount numSamples, CMItemCount numSampleTimingEntries,
	const CMSampleTimingInfo *sampleTimingArray, CMItemCount numSampleSizeEntries, const size_t *sampleSizeArray,
	CMSampleBufferRef *sampleBufferOut)
{
	return CMSampleBufferCreate(allocator, dataBuffer, true, NULL, NULL, formatDescription, numSamples,
		numSampleTimingEntries, sampleTimingArray, numSampleSizeEntries, sampleSizeArray, sampleBufferOut);
}

OSStatus CMSampleBufferCreateWithMakeDataReadyHandler(CFAllocatorRef allocator, CMBlockBufferRef dataBuffer,
	Boolean dataReady, CMFormatDescriptionRef formatDescription, CMItemCount numSamples,
	CMItemCount numSampleTimingEntries, const CMSampleTimingInfo *sampleTimingArray, CMItemCount numSampleSizeEntries,
	const size_t *sampleSizeArray, CMSampleBufferRef *sampleBufferOut,
	CMSampleBufferMakeDataReadyHandler makeDataReadyHandler)
{
	OSStatus status = CMSampleBufferCreate(allocator, dataBuffer, dataReady, NULL, NULL, formatDescription, numSamples,
		numSampleTimingEntries, sampleTimingArray, numSampleSizeEntries, sampleSizeArray, sampleBufferOut);
	if (status == noErr && !dataReady && makeDataReadyHandler != NULL)
		(*sampleBufferOut)->makeDataReadyHandler = Block_copy(makeDataReadyHandler);
	return status;
}

/* Gives a copy the attachments of the samples from `first` on, each in a dictionary of its own, and those of the
   buffer. */
static void copyAttachments(CMSampleBufferRef original, CMSampleBufferRef copy, CMItemCount first)
{
	if (original->attachments != NULL) {
		CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray(copy, true);
		for (CMItemCount i = 0; i < copy->numSamples; i++) {
			CFMutableDictionaryRef dict = CFDictionaryCreateMutableCopy(NULL, 0,
				CFArrayGetValueAtIndex(original->attachments, first + i));
			CFArraySetValueAtIndex((CFMutableArrayRef)attachments, i, dict);
			CFRelease(dict);
		}
	}
	CMPropagateAttachments(original, copy);
}

/* The status codes and the readiness of a copy are the ones of macOS 26.7.3 (black-box).
   Test: tests/src/coremedia_sample_buffer_data.c */
OSStatus CMSampleBufferCreateCopyWithNewTiming(CFAllocatorRef allocator, CMSampleBufferRef originalSBuf,
	CMItemCount numSampleTimingEntries, const CMSampleTimingInfo *sampleTimingArray, CMSampleBufferRef *sampleBufferOut)
{
	if (sampleBufferOut != NULL)
		*sampleBufferOut = NULL;
	if (originalSBuf == NULL || sampleBufferOut == NULL || (numSampleTimingEntries > 0 && sampleTimingArray == NULL))
		return kCMSampleBufferError_RequiredParameterMissing;
	OSStatus status;
	struct opaqueCMSampleBuffer *copy = newSampleBuffer(allocator, originalSBuf->formatDescription,
		originalSBuf->numSamples, numSampleTimingEntries, sampleTimingArray, originalSBuf->numSizes,
		originalSBuf->sizes, &status);
	if (copy == NULL)
		return status;
	if (originalSBuf->dataBuffer != NULL)
		copy->dataBuffer = (CMBlockBufferRef)CFRetain(originalSBuf->dataBuffer);
	if (originalSBuf->imageBuffer != NULL)
		copy->imageBuffer = (CVImageBufferRef)CFRetain(originalSBuf->imageBuffer);
	copy->dataReady = CMSampleBufferDataIsReady(originalSBuf);
	if (!copy->dataReady)
		copy->tracked = (CMSampleBufferRef)CFRetain(originalSBuf);
	copyAttachments(originalSBuf, copy, 0);
	*sampleBufferOut = copy;
	return noErr;
}

OSStatus CMSampleBufferCreateForImageBuffer(CFAllocatorRef allocator, CVImageBufferRef imageBuffer,
	Boolean dataReady, CMSampleBufferMakeDataReadyCallback makeDataReadyCallback, void *makeDataReadyRefcon,
	CMVideoFormatDescriptionRef formatDescription, const CMSampleTimingInfo *sampleTiming,
	CMSampleBufferRef *sampleBufferOut)
{
	if (sampleBufferOut != NULL)
		*sampleBufferOut = NULL;
	if (imageBuffer == NULL || formatDescription == NULL || sampleTiming == NULL || sampleBufferOut == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	if (!CMVideoFormatDescriptionMatchesImageBuffer(formatDescription, imageBuffer))
		return kCMSampleBufferError_InvalidMediaFormat;
	OSStatus status;
	struct opaqueCMSampleBuffer *sbuf = newSampleBuffer(allocator, formatDescription, 1, 1, sampleTiming, 0, NULL, &status);
	if (sbuf == NULL)
		return status;
	sbuf->imageBuffer = (CVImageBufferRef)CFRetain(imageBuffer);
	setDataReady(sbuf, dataReady, makeDataReadyCallback, makeDataReadyRefcon);
	*sampleBufferOut = sbuf;
	return noErr;
}

OSStatus CMSampleBufferCreateReadyWithImageBuffer(CFAllocatorRef allocator, CVImageBufferRef imageBuffer,
	CMVideoFormatDescriptionRef formatDescription, const CMSampleTimingInfo *sampleTiming,
	CMSampleBufferRef *sampleBufferOut)
{
	return CMSampleBufferCreateForImageBuffer(allocator, imageBuffer, true, NULL, NULL, formatDescription,
		sampleTiming, sampleBufferOut);
}

/* A copy made before the data was ready follows its original until it is marked itself. */
Boolean CMSampleBufferDataIsReady(CMSampleBufferRef sbuf)
{
	while (sbuf != NULL && !sbuf->dataReady && sbuf->dataFailure == noErr)
		sbuf = sbuf->tracked;
	return sbuf != NULL && sbuf->dataReady;
}

/* The status is only written for data that has failed. */
Boolean CMSampleBufferHasDataFailed(CMSampleBufferRef sbuf, OSStatus *statusOut)
{
	while (sbuf != NULL && !sbuf->dataReady && sbuf->dataFailure == noErr)
		sbuf = sbuf->tracked;
	if (sbuf == NULL || sbuf->dataReady)
		return false;
	if (statusOut != NULL)
		*statusOut = sbuf->dataFailure;
	return true;
}

/* Neither function below posts its notification: Darling has no CMNotificationCenter to post it to. */
OSStatus CMSampleBufferSetDataReady(CMSampleBufferRef sbuf)
{
	if (sbuf == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	OSStatus failure;
	if (CMSampleBufferHasDataFailed(sbuf, &failure))
		return failure;
	sbuf->dataReady = true;
	return noErr;
}

OSStatus CMSampleBufferSetDataFailed(CMSampleBufferRef sbuf, OSStatus status)
{
	if (sbuf == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	if (CMSampleBufferDataIsReady(sbuf))
		return kCMSampleBufferError_AlreadyHasDataBuffer;
	if (CMSampleBufferHasDataFailed(sbuf, NULL))
		return kCMSampleBufferError_DataFailed;
	sbuf->dataFailure = status != noErr ? status : kCMSampleBufferError_DataFailed;
	return noErr;
}

OSStatus CMSampleBufferMakeDataReady(CMSampleBufferRef sbuf)
{
	if (sbuf == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	if (CMSampleBufferDataIsReady(sbuf))
		return noErr;
	OSStatus status;
	if (CMSampleBufferHasDataFailed(sbuf, &status))
		return status;
	if (sbuf->tracked != NULL)
		return CMSampleBufferMakeDataReady(sbuf->tracked);
	if (sbuf->makeDataReadyHandler != NULL)
		status = sbuf->makeDataReadyHandler(sbuf);
	else if (sbuf->makeDataReady != NULL)
		status = sbuf->makeDataReady(sbuf, sbuf->makeDataReadyRefcon);
	else
		return kCMSampleBufferError_BufferNotReady;
	if (status == noErr)
		sbuf->dataReady = true;
	return status;
}

OSStatus CMSampleBufferSetDataBuffer(CMSampleBufferRef sbuf, CMBlockBufferRef dataBuffer)
{
	if (sbuf == NULL || dataBuffer == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	if (sbuf->dataBuffer != NULL || sbuf->imageBuffer != NULL)
		return kCMSampleBufferError_AlreadyHasDataBuffer;
	sbuf->dataBuffer = (CMBlockBufferRef)CFRetain(dataBuffer);
	return noErr;
}

/* Whether a list has the buffers of so many frames of PCM audio: one for all channels, or one per
   channel if they are not interleaved. */
static Boolean matchesFrames(const AudioBufferList *list, const AudioStreamBasicDescription *asbd, uint64_t numFrames)
{
	Boolean planar = (asbd->mFormatFlags & kAudioFormatFlagIsNonInterleaved) != 0;
	if (list->mNumberBuffers != (planar ? asbd->mChannelsPerFrame : 1))
		return false;
	for (UInt32 i = 0; i < list->mNumberBuffers; i++) {
		const AudioBuffer *buffer = &list->mBuffers[i];
		if (buffer->mData == NULL || buffer->mNumberChannels != (planar ? 1 : asbd->mChannelsPerFrame)
			|| buffer->mDataByteSize != numFrames * asbd->mBytesPerFrame)
			return false;
	}
	return true;
}

/* The buffers follow each other in one block of memory. When they have to be aligned, each has a block of its
   own, whose data starts at the first aligned address. The data is ready afterwards, unless it was marked as failed.
   Differs from macOS: it refuses PCM audio for a sample buffer without timing (observed, not documented). */
OSStatus CMSampleBufferSetDataBufferFromAudioBufferList(CMSampleBufferRef sbuf,
	CFAllocatorRef blockBufferStructureAllocator, CFAllocatorRef blockBufferBlockAllocator, uint32_t flags,
	const AudioBufferList *bufferList)
{
	if (sbuf == NULL || bufferList == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	if (sbuf->dataBuffer != NULL || sbuf->imageBuffer != NULL)
		return kCMSampleBufferError_AlreadyHasDataBuffer;
	const AudioStreamBasicDescription *asbd = CMAudioFormatDescriptionGetStreamBasicDescription(sbuf->formatDescription);
	if (asbd == NULL)
		return kCMFormatDescriptionError_InvalidParameter;
	const AudioBuffer *buffers = bufferList->mBuffers;
	if (asbd->mFormatID == kAudioFormatLinearPCM ? !matchesFrames(bufferList, asbd, sbuf->numSamples)
		: bufferList->mNumberBuffers != 1 || buffers[0].mData == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	size_t total = 0;
	for (UInt32 i = 0; i < bufferList->mNumberBuffers; i++)
		total += buffers[i].mDataByteSize;
	if (total == 0)
		return kCMSampleBufferError_RequiredParameterMissing;

	Boolean align = (flags & kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment) != 0;
	CMBlockBufferRef block;
	OSStatus status = CMBlockBufferCreateEmpty(blockBufferStructureAllocator, align ? bufferList->mNumberBuffers : 1, 0, &block);
	size_t done = 0;
	for (UInt32 i = 0; i < bufferList->mNumberBuffers && status == noErr; i++) {
		if (align || i == 0) {
			size_t length = align ? buffers[i].mDataByteSize : total, blockLength = length + (align ? 15 : 0);
			char *memory = CFAllocatorAllocate(blockBufferBlockAllocator, blockLength, 0);
			if (memory == NULL) {
				status = kCMBlockBufferBlockAllocationFailedErr;
				break;
			}
			status = CMBlockBufferAppendMemoryBlock(block, memory, blockLength, blockBufferBlockAllocator, NULL,
				align ? -(uintptr_t)memory & 15 : 0, length, 0);
			if (status != noErr) {
				CFAllocatorDeallocate(blockBufferBlockAllocator, memory);
				break;
			}
		}
		status = CMBlockBufferReplaceDataBytes(buffers[i].mData, block, done, buffers[i].mDataByteSize);
		done += buffers[i].mDataByteSize;
	}
	if (status == noErr) {
		sbuf->dataBuffer = (CMBlockBufferRef)CFRetain(block);
		CMSampleBufferSetDataReady(sbuf);
	}
	if (block != NULL)
		CFRelease(block);
	return status;
}

/* The channels of audio that is not interleaved follow each other in the data.
   Differs from macOS: it reports success, and copies nothing, for a list with another number of buffers
   than the format has. */
OSStatus CMSampleBufferCopyPCMDataIntoAudioBufferList(CMSampleBufferRef sbuf, int32_t frameOffset, int32_t numFrames,
	AudioBufferList *bufferList)
{
	if (sbuf == NULL || bufferList == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	const AudioStreamBasicDescription *asbd = CMAudioFormatDescriptionGetStreamBasicDescription(sbuf->formatDescription);
	if (asbd == NULL)
		return kCMSampleBufferError_InvalidMediaTypeForOperation;
	if (asbd->mFormatID != kAudioFormatLinearPCM)
		return kCMSampleBufferError_InvalidSampleData;
	if (sbuf->dataBuffer == NULL || !CMSampleBufferDataIsReady(sbuf))
		return kCMSampleBufferError_BufferNotReady;
	if (numFrames < 0)
		return kCMSampleBufferError_RequiredParameterMissing;
	if (frameOffset >= sbuf->numSamples || numFrames > sbuf->numSamples - frameOffset)
		return kCMSampleBufferError_SampleIndexOutOfRange;
	if (numFrames == 0 || !matchesFrames(bufferList, asbd, numFrames))
		return kCMSampleBufferError_RequiredParameterMissing;
	if (frameOffset < 0)
		return kCMBlockBufferBadOffsetParameterErr;
	OSStatus status = noErr;
	for (UInt32 i = 0; i < bufferList->mNumberBuffers && status == noErr; i++) {
		AudioBuffer *buffer = &bufferList->mBuffers[i];
		status = CMBlockBufferCopyDataBytes(sbuf->dataBuffer,
			((size_t)i * sbuf->numSamples + frameOffset) * asbd->mBytesPerFrame, buffer->mDataByteSize, buffer->mData);
	}
	return status;
}

/* The list has one buffer for all channels, or one per channel if they are not interleaved. A buffer points into the
   data of the sample buffer if its part of that is contiguous, and aligned when asked for, and to a copy otherwise.
   Differs from macOS: it also refuses a list that is larger than needed (observed, not documented). */
OSStatus CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(CMSampleBufferRef sbuf, size_t *bufferListSizeNeededOut,
	AudioBufferList *bufferListOut, size_t bufferListSize, CFAllocatorRef blockBufferStructureAllocator,
	CFAllocatorRef blockBufferBlockAllocator, uint32_t flags, CMBlockBufferRef *blockBufferOut)
{
	if (sbuf == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	const AudioStreamBasicDescription *asbd = CMAudioFormatDescriptionGetStreamBasicDescription(sbuf->formatDescription);
	if (asbd == NULL)
		return kCMFormatDescriptionError_InvalidParameter;
	Boolean planar = asbd->mFormatID == kAudioFormatLinearPCM && (asbd->mFormatFlags & kAudioFormatFlagIsNonInterleaved) != 0;
	UInt32 count = planar ? asbd->mChannelsPerFrame : 1;
	if (count == 0)
		return kCMSampleBufferError_InvalidMediaFormat;
	size_t sizeNeeded = offsetof(AudioBufferList, mBuffers) + count * sizeof(AudioBuffer);
	if (bufferListSizeNeededOut != NULL)
		*bufferListSizeNeededOut = sizeNeeded;
	if (bufferListOut == NULL)
		return noErr;
	if (bufferListSize < sizeNeeded)
		return kCMSampleBufferError_ArrayTooSmall;
	if (blockBufferOut == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	if (sbuf->dataBuffer == NULL || !CMSampleBufferDataIsReady(sbuf))
		return kCMSampleBufferError_BufferNotReady;

	Boolean align = (flags & kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment) != 0, copied = false;
	size_t length = CMBlockBufferGetDataLength(sbuf->dataBuffer) / count;
	CMBlockBufferRef block;
	OSStatus status = CMBlockBufferCreateEmpty(blockBufferStructureAllocator, count, 0, &block);
	for (UInt32 i = 0; i < count && status == noErr; i++) {
		char *data = NULL;
		size_t contiguous = 0;
		if (length > 0)
			status = CMBlockBufferGetDataPointer(sbuf->dataBuffer, i * length, &contiguous, NULL, &data);
		if (status == noErr && (contiguous < length || (align && ((uintptr_t)data & 15) != 0))) {
			char *memory = CFAllocatorAllocate(blockBufferBlockAllocator, length + 15, 0);
			if (memory == NULL) {
				status = kCMBlockBufferBlockAllocationFailedErr;
				break;
			}
			size_t padding = -(uintptr_t)memory & 15;
			data = memory + padding;
			copied = true;
			status = CMBlockBufferCopyDataBytes(sbuf->dataBuffer, i * length, length, data);
			if (status == noErr)
				status = CMBlockBufferAppendMemoryBlock(block, memory, length + 15, blockBufferBlockAllocator, NULL,
					padding, length, 0);
			if (status != noErr)
				CFAllocatorDeallocate(blockBufferBlockAllocator, memory);
		} else if (status == noErr && length > 0) {
			status = CMBlockBufferAppendBufferReference(block, sbuf->dataBuffer, i * length, length, 0);
		}
		bufferListOut->mBuffers[i] = (AudioBuffer){ planar ? 1 : asbd->mChannelsPerFrame, (UInt32)length, data };
	}
	if (status == noErr) {
		bufferListOut->mNumberBuffers = count;
		*blockBufferOut = (CMBlockBufferRef)CFRetain(copied ? block : sbuf->dataBuffer);
	}
	if (block != NULL)
		CFRelease(block);
	return status;
}

CVImageBufferRef CMSampleBufferGetImageBuffer(CMSampleBufferRef sbuf) { return sbuf ? sbuf->imageBuffer : NULL; }
CMBlockBufferRef CMSampleBufferGetDataBuffer(CMSampleBufferRef sbuf) { return sbuf ? sbuf->dataBuffer : NULL; }
CMFormatDescriptionRef CMSampleBufferGetFormatDescription(CMSampleBufferRef sbuf) { return sbuf ? sbuf->formatDescription : NULL; }
CMItemCount CMSampleBufferGetNumSamples(CMSampleBufferRef sbuf) { return sbuf ? sbuf->numSamples : 0; }

CMTime CMSampleBufferGetPresentationTimeStamp(CMSampleBufferRef sbuf)
{
	return sbuf && sbuf->numTiming > 0 ? sbuf->timing[0].presentationTimeStamp : kCMTimeInvalid;
}

CMTime CMSampleBufferGetDecodeTimeStamp(CMSampleBufferRef sbuf)
{
	return sbuf && sbuf->numTiming > 0 ? sbuf->timing[0].decodeTimeStamp : kCMTimeInvalid;
}

/* No trim or speed attachments are applied to the output timing. */
CMTime CMSampleBufferGetOutputPresentationTimeStamp(CMSampleBufferRef sbuf)
{
	return CMSampleBufferGetPresentationTimeStamp(sbuf);
}

size_t CMSampleBufferGetSampleSize(CMSampleBufferRef sbuf, CMItemIndex sampleIndex)
{
	if (!sbuf || sampleIndex < 0 || sampleIndex >= sbuf->numSamples || !sbuf->numSizes)
		return 0;
	return sbuf->sizes[sbuf->numSizes == 1 ? 0 : sampleIndex];
}

/* One size entry for many samples gives each sample's size. */
size_t CMSampleBufferGetTotalSampleSize(CMSampleBufferRef sbuf)
{
	// QUIRK: the sample of an image buffer is as big as the pixel buffer's data size, although it has no sample size
	// entries (CMSampleBufferGetSampleSize gives 0 for it). Evidence: black-box observation of Apple's CoreMedia on
	// macOS 26.1, arm64 and x86_64 (tier 2), with packed, planar, IOSurface-backed, CreateWithBytes and
	// CreateWithPlanarBytes buffers (the last with data sizes 0, 4096 and 99999).
	// Test: the sample buffer checks of tests/src/coremedia_sample_buffer_data.c.
	if (sbuf != NULL && sbuf->imageBuffer != NULL)
		return CVPixelBufferGetDataSize(sbuf->imageBuffer);
	if (sbuf == NULL || sbuf->numSizes == 0)
		return 0;
	if (sbuf->numSizes == 1)
		return sbuf->sizes[0] * sbuf->numSamples;
	size_t total = 0;
	for (CMItemCount i = 0; i < sbuf->numSizes; i++)
		total += sbuf->sizes[i];
	return total;
}

Boolean CMSampleBufferIsValid(CMSampleBufferRef sbuf) { return sbuf != NULL; }

/* One timing entry for many samples gives each sample's duration. */
CMTime CMSampleBufferGetDuration(CMSampleBufferRef sbuf)
{
	if (sbuf == NULL)
		return kCMTimeInvalid;
	if (sbuf->numTiming == 1)
		return CMTimeMultiply(sbuf->timing[0].duration, (int32_t)sbuf->numSamples);
	CMTime total = kCMTimeZero;
	for (CMItemCount i = 0; i < sbuf->numTiming; i++)
		total = CMTimeAdd(total, sbuf->timing[i].duration);
	return total;
}

CFArrayRef CMSampleBufferGetSampleAttachmentsArray(CMSampleBufferRef sbuf, Boolean createIfNecessary)
{
	if (sbuf == NULL)
		return NULL;
	if (sbuf->attachments == NULL && createIfNecessary) {
		struct opaqueCMSampleBuffer *mutable = (struct opaqueCMSampleBuffer *)sbuf;
		mutable->attachments = CFArrayCreateMutable(NULL, sbuf->numSamples, &kCFTypeArrayCallBacks);
		for (CMItemCount i = 0; i < sbuf->numSamples; i++) {
			CFMutableDictionaryRef dict = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
				&kCFTypeDictionaryValueCallBacks);
			CFArrayAppendValue(mutable->attachments, dict);
			CFRelease(dict);
		}
	}
	return sbuf->attachments;
}

/* The timing of one sample; a single entry for many samples gives the first one's, the others follow it. */
static CMSampleTimingInfo timingOfSample(CMSampleBufferRef sbuf, CMItemCount index)
{
	CMSampleTimingInfo timing = sbuf->timing[sbuf->numTiming == 1 ? 0 : index];
	if (sbuf->numTiming == 1 && CMTIME_IS_NUMERIC(timing.duration)) {
		CMTime step = timing.duration;
		if (index <= INT32_MAX)
			step = CMTimeMultiply(step, (int32_t)index);
		else if (__builtin_mul_overflow(step.value, index, &step.value))
			step = CMTimeMakeWithSeconds(CMTimeGetSeconds(timing.duration) * index, step.timescale);
		timing.presentationTimeStamp = CMTimeAdd(timing.presentationTimeStamp, step);
		if (CMTIME_IS_VALID(timing.decodeTimeStamp))
			timing.decodeTimeStamp = CMTimeAdd(timing.decodeTimeStamp, step);
	}
	return timing;
}

OSStatus CMSampleBufferGetSampleTimingInfo(CMSampleBufferRef sbuf, CMItemIndex sampleIndex,
	CMSampleTimingInfo *timingInfoOut)
{
	if (!sbuf || !timingInfoOut)
		return kCMSampleBufferError_RequiredParameterMissing;
	if (sampleIndex < 0 || sampleIndex >= sbuf->numSamples)
		return kCMSampleBufferError_SampleIndexOutOfRange;
	if (!sbuf->numTiming)
		return kCMSampleBufferError_BufferHasNoSampleTimingInfo;
	*timingInfoOut = timingOfSample(sbuf, sampleIndex);
	return noErr;
}

/* Each sample in turn, as a sample buffer of its own sharing the data through a block buffer that
   refers to the parent's. */
OSStatus CMSampleBufferCallForEachSample(CMSampleBufferRef sbuf,
	OSStatus (*callback)(CMSampleBufferRef sampleBuffer, CMItemCount index, void *refcon), void *refcon)
{
	if (sbuf == NULL || callback == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	if (sbuf->numSamples > 1 && sbuf->numSizes == 0)
		return kCMSampleBufferError_BufferHasNoSampleSizes;
	if (sbuf->numSamples <= 1)
		return sbuf->numSamples == 1 ? callback(sbuf, 0, refcon) : noErr;
	/* Measured on macOS 26.7.3 (25G342): several samples without timing are refused, after the check of
	   their sizes. https://github.com/cristim/darling/actions/runs/51299916754
	   GUESS: a single sample without timing is still handed out. */
	if (sbuf->numTiming == 0)
		return kCMSampleBufferError_BufferHasNoSampleTimingInfo;
	size_t offset = 0;
	for (CMItemCount i = 0; i < sbuf->numSamples; i++) {
		size_t size = sbuf->sizes[sbuf->numSizes == 1 ? 0 : i];
		CMSampleTimingInfo timing = timingOfSample(sbuf, i);
		CMBlockBufferRef block = NULL;
		OSStatus status = noErr;
		size_t dataLength = CMBlockBufferGetDataLength(sbuf->dataBuffer);
		if (size == 0 && offset < dataLength)
			status = newBlockBuffer(NULL, 0, &block);	// a sample without bytes gets an empty data buffer
		else if (offset < dataLength && size <= dataLength - offset)
			status = CMBlockBufferCreateWithBufferReference(NULL, sbuf->dataBuffer, offset, size, 0, &block);
		CMSampleBufferRef sample = NULL;
		if (status == noErr)
			status = CMSampleBufferCreate(NULL, block, true, NULL, NULL, sbuf->formatDescription, 1, 1, &timing, 1,
				&size, &sample);
		if (block != NULL)
			CFRelease(block);
		if (status == noErr)
			status = callback(sample, i, refcon);
		if (sample != NULL)
			CFRelease(sample);
		if (status != noErr)
			return status;
		offset += size;
	}
	return noErr;
}

/* The new buffer refers to the data of the original, it does not copy the bytes. A range of a buffer that has no data
   yet does not get the data attached to the original later, as with CMSampleBufferCreateCopyWithNewTiming.
   QUIRK: the documentation says nothing about the ranges and buffers below. An empty range that starts at a sample
   gives a buffer without samples and data, one that starts at the end is out of range, and a buffer with data but no
   sample sizes is refused even for all its samples; planar audio with sizes is copied like any other. Black-box
   observation on macOS 26.7.3 (tier 2). Test: tests/src/coremedia_sample_buffer_data.c */
OSStatus CMSampleBufferCopySampleBufferForRange(CFAllocatorRef allocator, CMSampleBufferRef sbuf, CFRange sampleRange,
	CMSampleBufferRef *sampleBufferOut)
{
	if (sampleBufferOut != NULL)
		*sampleBufferOut = NULL;
	if (sbuf == NULL || sampleBufferOut == NULL)
		return kCMSampleBufferError_RequiredParameterMissing;
	CMItemCount first = sampleRange.location, count = sampleRange.length;
	if (first < 0 || count < 0 || first >= sbuf->numSamples || count > sbuf->numSamples - first)
		return kCMSampleBufferError_SampleIndexOutOfRange;
	Boolean whole = count == sbuf->numSamples;
	if (sbuf->dataBuffer != NULL && sbuf->numSizes == 0)
		return kCMSampleBufferError_BufferHasNoSampleSizes;

	// one entry stays one entry, at the time of the first sample of the range
	CMSampleTimingInfo firstTiming;
	const CMSampleTimingInfo *timing = NULL;
	CMItemCount numTiming = 0;
	if (count != 0 && sbuf->numTiming == 1) {
		firstTiming = timingOfSample(sbuf, first);
		timing = &firstTiming;
		numTiming = 1;
	} else if (count != 0 && sbuf->numTiming > 1) {
		timing = sbuf->timing + first;
		numTiming = count;
	}
	OSStatus status;
	struct opaqueCMSampleBuffer *copy = newSampleBuffer(allocator, sbuf->formatDescription, count, numTiming, timing,
		count == 0 ? 0 : sbuf->numSizes > 1 ? count : sbuf->numSizes, sbuf->numSizes > 1 ? sbuf->sizes + first : sbuf->sizes, &status);
	if (copy == NULL)
		return status;
	if (sbuf->dataBuffer != NULL && count != 0 && whole) {
		copy->dataBuffer = (CMBlockBufferRef)CFRetain(sbuf->dataBuffer);
	} else if (sbuf->dataBuffer != NULL && count != 0) {
		size_t offset = 0, length = 0;
		for (CMItemCount i = 0; i < first + count; i++) {
			size_t size = sbuf->sizes[sbuf->numSizes == 1 ? 0 : i];
			*(i < first ? &offset : &length) += size;
		}
		status = length == 0 ? newBlockBuffer(NULL, 0, &copy->dataBuffer)
			: CMBlockBufferCreateWithBufferReference(NULL, sbuf->dataBuffer, offset, length, 0, &copy->dataBuffer);
		if (status != noErr) {
			CFRelease(copy);
			return status;
		}
	}
	if (sbuf->imageBuffer != NULL)
		copy->imageBuffer = (CVImageBufferRef)CFRetain(sbuf->imageBuffer);
	copy->dataReady = CMSampleBufferDataIsReady(sbuf);
	if (!copy->dataReady)
		copy->tracked = (CMSampleBufferRef)CFRetain(sbuf);
	copyAttachments(sbuf, copy, first);
	*sampleBufferOut = copy;
	return noErr;
}

#pragma mark - Clocks

/* The host time clock is the only clock: it reads mach_absolute_time and reports it with a large integer
   timescale. GUESS: the documentation gives nanoseconds only as an example ("e.g."), without saying which
   timescale it is; one billion is that example. */
#define kHostClockTimeScale 1000000000

struct OpaqueCMClock {
	CFRuntimeBase base;
};

CM_CLASS(CMClock_, "CMClock")

CFTypeID CMClockGetTypeID(void) { return CMClock_GetTypeID(); }

CMClockRef CMClockGetHostTimeClock(void)
{
	static CMClockRef hostClock;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ hostClock = CM_NEW(CMClockRef, CMClock_, kCFAllocatorSystemDefault); });
	return hostClock;
}

/* Darling's only clock is the host time clock, which the audio clock of an iOS program is a view of. */
OSStatus CMAudioClockCreate(CFAllocatorRef allocator, CMClockRef *clockOut)
{
	if (clockOut == NULL)
		return kCMClockError_MissingRequiredParameter;
	*clockOut = (CMClockRef) CFRetain(CMClockGetHostTimeClock());
	return noErr;
}

static Boolean hostTimebase(mach_timebase_info_data_t *info)
{
	return mach_timebase_info(info) == KERN_SUCCESS && info->numer != 0 && info->denom != 0;
}

/* a * b / c rounded to the nearest integer, without a 128-bit type (the i386 slice has none). Returns false
   when c is 0 or the result does not fit 64 bits. The host time conversions round to the nearest unit, halves
   away from zero (observed on macOS 26.7.3 and 10.14.4 with positive and, on magnitudes, negative times). */
static Boolean mulDivRounded(uint64_t a, uint64_t b, uint64_t c, uint64_t *result)
{
	if (c == 0)
		return false;
	uint64_t a0 = a & 0xffffffffu, a1 = a >> 32, b0 = b & 0xffffffffu, b1 = b >> 32;
	uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
	uint64_t mid = (p00 >> 32) + (p01 & 0xffffffffu) + (p10 & 0xffffffffu);
	uint64_t lo = (p00 & 0xffffffffu) | (mid << 32);
	uint64_t hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);

	/* binary long division of hi:lo by c; the running remainder can need a 65th bit */
	uint64_t quotientHigh = 0, quotientLow = 0, remainder = 0;
	for (int bit = 127; bit >= 0; bit--) {
		Boolean carry = (remainder >> 63) != 0;
		remainder = (remainder << 1) | (((bit >= 64 ? hi : lo) >> (bit & 63)) & 1);
		Boolean subtract = carry || remainder >= c;
		if (subtract)
			remainder -= c;
		if (bit >= 64)
			quotientHigh |= (uint64_t)subtract << (bit - 64);
		else
			quotientLow |= (uint64_t)subtract << bit;
	}
	if (quotientHigh != 0)
		return false;
	if (remainder >= c - remainder) {
		if (quotientLow == UINT64_MAX)
			return false;
		quotientLow++;
	}
	*result = quotientLow;
	return true;
}

CMTime CMClockMakeHostTimeFromSystemUnits(uint64_t hostTime)
{
	mach_timebase_info_data_t info;
	uint64_t ns;
	/* GUESS: the documentation does not cover a failing timebase query (mach_timebase_info does not fail in
	   practice); the time is then invalid. */
	if (!hostTimebase(&info))
		return kCMTimeInvalid;
	/* nanoseconds per tick are numer / denom. GUESS: a nanosecond count that needs more than 64 bits is not
	   representable; the documentation does not say what the conversion returns then, so it gives an invalid
	   time. */
	if (!mulDivRounded(hostTime, info.numer, info.denom, &ns))
		return kCMTimeInvalid;
	/* QUIRK: a nanosecond count above INT64_MAX is not rejected: the value wraps to a negative one, as the
	   64-bit value of a CMTime is signed. Observed on macOS 26.7.3 and 10.14.4 (x86_64 and i386) with a 1:1
	   timebase, for UINT64_MAX (value -1) and 2^63 (value INT64_MIN) (tier 2, black-box probe
	   mac-probes/cristim/batch7a/hosttime.c and hosttime2.c).
	   Test: tests/src/coremedia_clock.c, "host time above INT64_MAX wraps (quirk)". */
	return CMTimeMake((int64_t)ns, kHostClockTimeScale);
}

uint64_t CMClockConvertHostTimeToSystemUnits(CMTime hostTime)
{
	mach_timebase_info_data_t info;
	uint64_t ticks;
	/* An invalid, infinite or indefinite time gives 0, and so does a zero timescale, a failing timebase
	   query or ticks that need more than 64 bits (macOS 26.7.3 and 10.14.4 give 0 for the time cases; the
	   other two are GUESS: the documentation does not cover them). */
	if (!hostTimebase(&info) || (hostTime.flags & (kCMTimeFlags_Valid | kCMTimeFlags_ImpliedValueFlagsMask)) != kCMTimeFlags_Valid
			|| hostTime.timescale == 0)
		return 0;
	/* ticks = value / timescale seconds * 1e9 ns/s * denom / numer ticks/ns, on magnitudes, rounded to the
	   nearest tick with halves away from zero (observed for positive and negative times). */
	const Boolean negative = (hostTime.value < 0) != (hostTime.timescale < 0);
	const uint64_t magnitude = hostTime.value < 0 ? 0 - (uint64_t)hostTime.value : (uint64_t)hostTime.value;
	const uint64_t scale = hostTime.timescale < 0 ? 0 - (uint64_t)(int64_t)hostTime.timescale : (uint64_t)hostTime.timescale;
	if (!mulDivRounded(magnitude, 1000000000ull * info.denom, scale * info.numer, &ticks))
		return 0;
	/* QUIRK: a negative time is not rejected: its tick count is negated modulo 2^64 (-5 ns gives
	   2^64 - 5 with a 1:1 timebase), which also covers a negative timescale. Observed on macOS 26.7.3 and
	   10.14.4 (x86_64 and i386) (tier 2, black-box probe mac-probes/cristim/batch7a/hosttime2.c).
	   Test: tests/src/coremedia_clock.c, "negative host time wraps (quirk)". */
	return negative ? 0 - ticks : ticks;
}

CMTime CMClockGetTime(CMClockRef clock)
{
	/* GUESS: the documentation does not say what a NULL or foreign clock gives; an invalid time. */
	if (clock == NULL || CFGetTypeID(clock) != CMClock_GetTypeID())
		return kCMTimeInvalid;
	return CMClockMakeHostTimeFromSystemUnits(mach_absolute_time());
}

OSStatus CMClockGetAnchorTime(CMClockRef clock, CMTime *clockTimeOut, CMTime *referenceClockTimeOut)
{
	/* The clock must be given, and be a clock; both outputs are optional. Observed on macOS 26.7.3 and 10.14.4
	   (tests/src/coremedia_clock_invalidate.c): NULL is MissingRequiredParameter, a non-clock InvalidParameter,
	   and a NULL output is simply not written. */
	if (clock == NULL)
		return kCMClockError_MissingRequiredParameter;
	if (CFGetTypeID(clock) != CMClock_GetTypeID())
		return kCMClockError_InvalidParameter;
	CMTime now = CMClockMakeHostTimeFromSystemUnits(mach_absolute_time());
	if (!CMTIME_IS_VALID(now))
		return kCMClockError_UnsupportedOperation;
	/* The host time clock is its own reference clock: both outputs are the same reading (observed on macOS
	   26.7.3 and 10.14.4, tests/src/coremedia_clock_invalidate.c). */
	if (clockTimeOut != NULL)
		*clockTimeOut = now;
	if (referenceClockTimeOut != NULL)
		*referenceClockTimeOut = now;
	return noErr;
}

Boolean CMClockMightDrift(CMClockRef clock, CMClockRef otherClock)
{
	/* QUIRK: true whenever the two arguments are not the same object, whatever they are (a CFString passed
	   as the second clock gives true), false for the same object. The host time clock is the only clock, so
	   it never drifts against itself. Evidence: black-box observation on macOS 26.7.3 and 10.14.4, tier 2
	   (a clock against itself 0, against another object 1, NULL against NULL 0; NULL against a clock crashes
	   there and is true here). Test: tests/src/coremedia_clock_invalidate.c, clock_might_drift_other_object. */
	return clock != otherClock;
}

void CMClockInvalidate(CMClockRef clock)
{
	/* The documentation says that invalidating makes a clock fail from then on, and that only the owner of a
	   clock should do it. The host time clock is a singleton with no client owner, and macOS crashes when it
	   is invalidated (observed on 26.7.3 and 10.14.4), so there is no behaviour to follow; the call is ignored
	   here, because every timebase in the process depends on that clock. NULL and other objects are ignored on
	   macOS too. */
	(void)clock;
}

#pragma mark - Attachment bearers

CMAttachmentStore *CMCoreGetAttachmentStore(CFTypeRef object)
{
	CFTypeID type = CFGetTypeID(object);
	if (type == CMSampleBuffer_GetTypeID())
		return &((struct opaqueCMSampleBuffer *)object)->bearerAttachments;
	if (type == CMBlockBuffer_GetTypeID())
		return &((struct OpaqueCMBlockBuffer *)object)->bearerAttachments;
	return NULL;
}

void CMAttachmentStoreRelease(CMAttachmentStore *store)
{
	if (store->propagating != NULL)
		CFRelease(store->propagating);
	if (store->local != NULL)
		CFRelease(store->local);
	store->propagating = store->local = NULL;
}
