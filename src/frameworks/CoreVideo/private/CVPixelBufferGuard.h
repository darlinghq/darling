// SPDX-License-Identifier: GPL-3.0-only
// Darling internal, not part of Core Video's API: the check that code which reads or writes the pixels of a pixel
// buffer makes first. The values of a buffer made around the caller's memory (CVPixelBufferCreateWithBytes,
// CVPixelBufferCreateWithPlanarBytes) are the caller's: a base address may be NULL, a stride smaller than a row, a
// plane missing or smaller than its format needs, and the address of the whole buffer may be a descriptor and not
// pixels. Only the planes of a locked buffer are used here, plane 0 for a packed format, whether or not the buffer
// is planar.
//
// What the check proves is that the address, the stride and the size of the plane agree with each other and with
// what the reader needs, and that the span they describe is a size an object can have. It cannot know how much
// memory the caller really gave: a plane that claims rows that are not there is the caller's mistake, as with any
// API that takes a pointer and sizes.
#ifndef DARLING_CV_PIXEL_BUFFER_GUARD_H
#define DARLING_CV_PIXEL_BUFFER_GUARD_H

#include <CoreVideo/CVPixelBuffer.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// True when the plane of a locked buffer holds width x height pixels of bytesPerPixel bytes at the address and stride
// given back: the plane exists, has an address, claims at least that many pixels and rows, a row is not longer than
// the stride, the stride is a size that fits a signed offset, and the span of all rows (every stride but the last,
// plus a row) is at most PTRDIFF_MAX, so that it can be a length and a pointer difference.
static inline bool CVPixelBufferGuardPlane(CVPixelBufferRef buffer, size_t plane, size_t bytesPerPixel, size_t width,
	size_t height, uint8_t** baseOut, size_t* strideOut)
{
	if (buffer == NULL || bytesPerPixel == 0 || width == 0 || height == 0)
		return false;
	if (plane >= (CVPixelBufferIsPlanar(buffer) ? CVPixelBufferGetPlaneCount(buffer) : 1))
		return false;
	uint8_t* base = (uint8_t*) CVPixelBufferGetBaseAddressOfPlane(buffer, plane);
	size_t stride = CVPixelBufferGetBytesPerRowOfPlane(buffer, plane);
	if (base == NULL || CVPixelBufferGetWidthOfPlane(buffer, plane) < width
		|| CVPixelBufferGetHeightOfPlane(buffer, plane) < height)
		return false;
	if (width > (size_t) PTRDIFF_MAX / bytesPerPixel || stride > (size_t) PTRDIFF_MAX || stride < width * bytesPerPixel)
		return false;
	if (height - 1 > ((size_t) PTRDIFF_MAX - width * bytesPerPixel) / stride)
		return false;
	if (baseOut != NULL)
		*baseOut = base;
	if (strideOut != NULL)
		*strideOut = stride;
	return true;
}

#endif
