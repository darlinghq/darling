/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-only */
/* The notice methods of a draw context (QASetNoticeMethod): procedure pointers of the program that the engine calls at
   defined points of a frame, on the thread that made the RAVE call.
   - kQAMethod_RenderCompletion: when the drawing of a frame has completed (the end of QARenderEnd);
   - kQAMethod_ImageBufferInitialize: at the start of a frame, in place of the engine's own initialization of the image
     buffer (the clear to the background color; the depth buffer is still cleared by the engine);
   - kQAMethod_ImageBuffer2DComposite: after the 3D drawing of a frame and before the frame is shown, so that the program
     can add its own 2D drawing to the image buffer.
   The two buffer methods get the image buffer as a memory device in the pixel type of the draw context's device, which the
   program reads and writes; what it leaves in the buffer is what the frame continues from.

   A program of the classic Mac OS gives a PowerPC routine as its transition vector, which Mach-O code cannot call as a
   function: the pointer is turned into a callable one by the converter that the launcher installs for the Toolbox
   (CarbonCore's MixedModeCallable.h), which gives any other pointer back as it is.

   Sources: "Inside Macintosh: QuickDraw 3D RAVE", "Notice Methods" and QASetNoticeMethod, QAGetNoticeMethod. */
#include "rave_private.h"

#include <CarbonCore/MixedModeCallable.h>

#include <stdlib.h>

void rave_notice_call_standard(struct rave_context *c, TQAMethodSelector method)
{
	TQAStandardNoticeMethod procedure = c->notice[method].standardNoticeMethod;

	if (procedure == NULL)
		return;
	procedure = _MixedModeCallableProc(procedure);
	procedure(&c->pub, c->notice_refcon[method]);
}

int rave_notice_call_buffer(struct rave_context *c, TQAMethodSelector method, const TQARect *dirty)
{
	TQABufferNoticeMethod procedure = c->notice[method].bufferNoticeMethod;
	TQAImagePixelType type;
	TQADevice buffer;
	TQARect whole = { 0, c->width, 0, c->height };
	unsigned char *pixels;
	size_t bytes;

	if (procedure == NULL)
		return 0;
	type = rave_device_pixel_type(c);
	bytes = (type == kQAPixel_RGB16 || type == kQAPixel_ARGB16) ? 2 : 4;
	pixels = malloc((size_t) c->width * (size_t) c->height * bytes);
	if (pixels == NULL)
		return 0;
	rave_pixels_to_device(c, type, pixels);
	buffer.deviceType = kQADeviceMemory;
	buffer.device.memoryDevice.rowBytes = (long) ((size_t) c->width * bytes);
	buffer.device.memoryDevice.pixelType = type;
	buffer.device.memoryDevice.width = c->width;
	buffer.device.memoryDevice.height = c->height;
	buffer.device.memoryDevice.baseAddr = pixels;
	procedure = _MixedModeCallableProc(procedure);
	procedure(&c->pub, &buffer, dirty != NULL ? dirty : &whole, c->notice_refcon[method]);
	rave_pixels_from_device(c, type, pixels);
	free(pixels);
	return 1;
}
