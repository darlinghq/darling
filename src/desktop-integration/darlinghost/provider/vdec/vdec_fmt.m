/* SPDX-License-Identifier: GPL-3.0-only */

#include "vdec_fmt.h"
#include "vdec_avcc.h"

OSStatus vdec_fmt_create_desc(const uint8_t *avcc, size_t n, CMVideoFormatDescriptionRef *out)
{
	vdec_avcc a;
	if (vdec_avcc_parse(avcc, n, &a) != VDEC_AVCC_OK)
		return paramErr;
	return CMVideoFormatDescriptionCreateFromH264ParameterSets(kCFAllocatorDefault, a.n_sps + a.n_pps, a.set, a.len,
	    (int)a.nal_len, out);
}

OSType vdec_fmt_pixel_type(vdec_out_fmt f)
{
	switch (f) {
	case VDEC_OUT_420V:
		return kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	case VDEC_OUT_420F:
		return kCVPixelFormatType_420YpCbCr8BiPlanarFullRange;
	case VDEC_OUT_BGRA:
		return kCVPixelFormatType_32BGRA;
	}
	return 0;
}

CFDictionaryRef vdec_fmt_attrs(vdec_out_fmt f)
{
	OSType t = vdec_fmt_pixel_type(f);
	if (!t)
		return NULL;
	CFNumberRef n = CFNumberCreate(NULL, kCFNumberSInt32Type, &(SInt32){ (SInt32)t });
	const void *k[1] = { kCVPixelBufferPixelFormatTypeKey }, *v[1] = { n };
	CFDictionaryRef d = CFDictionaryCreate(NULL, k, v, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(n);
	return d;
}

OSStatus vdec_fmt_session_create(CMVideoFormatDescriptionRef desc, vdec_out_fmt f, int low_latency,
    VTDecompressionOutputCallback cb, void *refcon, VTDecompressionSessionRef *out)
{
	CFDictionaryRef attrs = vdec_fmt_attrs(f);
	if (!attrs)
		return paramErr;
	VTDecompressionOutputCallbackRecord rec = { cb, refcon };
	VTDecompressionSessionRef s = NULL;
	OSStatus e = VTDecompressionSessionCreate(kCFAllocatorDefault, desc, NULL, attrs, &rec, &s);
	CFRelease(attrs);
	if (e)
		return e;
	if (!low_latency) {
		e = VTSessionSetProperty(s, kVTDecompressionPropertyKey_RealTime, kCFBooleanFalse);
		if (e) {
			VTDecompressionSessionInvalidate(s);
			CFRelease(s);
			return e;
		}
	}
	*out = s;
	return noErr;
}

OSStatus vdec_fmt_make_sample(const vdec_sample *s, CMFormatDescriptionRef fd, CMSampleBufferRef *out)
{
	if (!s->len)
		return paramErr;
	CMBlockBufferRef bb = NULL;
	OSStatus e = CMBlockBufferCreateWithMemoryBlock(NULL, NULL, s->len, NULL, NULL, 0, s->len,
	    kCMBlockBufferAssureMemoryNowFlag, &bb);
	if (e)
		return e;
	e = CMBlockBufferReplaceDataBytes(s->data, bb, 0, s->len);
	CMSampleBufferRef sb = NULL;
	if (!e) {
		CMSampleTimingInfo ti = { kCMTimeInvalid, s->pts, s->dts };
		size_t sz = s->len;
		e = CMSampleBufferCreateReady(NULL, bb, fd, 1, 1, &ti, 1, &sz, &sb);
	}
	CFRelease(bb);
	if (e)
		return e;
	if (!s->keyframe) {
		CFArrayRef att = CMSampleBufferGetSampleAttachmentsArray(sb, true);
		if (!att || !CFArrayGetCount(att)) {
			CFRelease(sb);
			return kCMSampleBufferError_RequiredParameterMissing;
		}
		CFDictionarySetValue((CFMutableDictionaryRef)CFArrayGetValueAtIndex(att, 0), kCMSampleAttachmentKey_NotSync,
		    kCFBooleanTrue);
	}
	if (s->discontinuity)
		CMSetAttachment(sb, kCMSampleBufferAttachmentKey_ResetDecoderBeforeDecoding, kCFBooleanTrue,
		    kCMAttachmentMode_ShouldPropagate);
	*out = sb;
	return noErr;
}

void vdec_fmt_cicp(CVPixelBufferRef pb, uint8_t cicp[3])
{
	CFTypeRef p = CVBufferCopyAttachment(pb, kCVImageBufferColorPrimariesKey, NULL);
	CFTypeRef t = CVBufferCopyAttachment(pb, kCVImageBufferTransferFunctionKey, NULL);
	CFTypeRef m = CVBufferCopyAttachment(pb, kCVImageBufferYCbCrMatrixKey, NULL);
	/* These also parse the "Name#n" strings CoreVideo uses for code points without a constant; unknown and NULL give 2. */
	cicp[0] = (uint8_t)CVColorPrimariesGetIntegerCodePointForString(p);
	cicp[1] = (uint8_t)CVTransferFunctionGetIntegerCodePointForString(t);
	cicp[2] = (uint8_t)CVYCbCrMatrixGetIntegerCodePointForString(m);
	/* Overrides CoreVideo's 1; H.273 would say 15 for 12-bit, which the string cannot tell. */
	if (t && CFEqual(t, kCVImageBufferTransferFunction_ITU_R_2020))
		cicp[1] = 14;
	if (p)
		CFRelease(p);
	if (t)
		CFRelease(t);
	if (m)
		CFRelease(m);
}
