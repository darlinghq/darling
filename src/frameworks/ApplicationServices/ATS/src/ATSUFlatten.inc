/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// 'ustl' stores offsets and scalar values in big-endian order.

static void stream16(CFMutableDataRef data, UInt16 value)
{
	UInt8 bytes[] = { (UInt8) (value >> 8), (UInt8) value };
	CFDataAppendBytes(data, bytes, 2);
}

static void stream32(CFMutableDataRef data, UInt32 value)
{
	stream16(data, (UInt16) (value >> 16));
	stream16(data, (UInt16) value);
}

static void setStream32(CFMutableDataRef data, CFIndex offset, UInt32 value)
{
	UInt8 *bytes = CFDataGetMutableBytePtr(data) + offset;
	bytes[0] = (UInt8) (value >> 24);
	bytes[1] = (UInt8) (value >> 16);
	bytes[2] = (UInt8) (value >> 8);
	bytes[3] = (UInt8) value;
}

static OSStatus flattenFont(CFMutableDataRef data, ATSUFontID id)
{
	CFStringRef name = ATSFontCopyNameString(id, kFontPostscriptName);
	if (!name)
		return kATSUInvalidFontErr;
	CFDataRef bytes = CFStringCreateExternalRepresentation(NULL, name, kCFStringEncodingUTF16BE, 0);
	CFRelease(name);
	if (!bytes)
		return memFullErr;

	// Use a raw PostScript name so the stream does not depend on process-local font IDs.
	ByteCount length = (ByteCount) CFDataGetLength(bytes);
	stream32(data, kATSFlattenedFontSpecifierRawNameData);
	stream32(data, 4 + sizeof(ATSFlatDataFontSpecRawNameData) + length);
	stream32(data, 1);
	stream32(data, kFontPostscriptName);
	stream32(data, kFontMicrosoftPlatform);
	stream32(data, 1);
	stream32(data, 0x409);
	stream32(data, length);
	CFDataAppendBytes(data, CFDataGetBytePtr(bytes), length);
	CFRelease(bytes);
	return noErr;
}

static unsigned attributeElementSize(ATSUAttributeTag tag)
{
	if (tag == kATSUColorTag || tag == kATSUGlyphSelectorTag)
		return 2;
	if (tag == kATSURGBAlphaColorTag)
		return 4;
	return styleTagSize(tag);
}

static OSStatus flattenStyle(CFMutableDataRef data, const struct OpaqueATSUStyle *style)
{
	CFIndex start = CFDataGetLength(data);
	stream32(data, 0);
	stream32(data, (UInt32) style->attributes.count);
	stream32(data, (UInt32) style->featureCount);
	stream32(data, (UInt32) style->variationCount);
	for (size_t i = 0; i < style->attributes.count; i++) {
		const struct Attribute *attribute = &style->attributes.items[i];
		const UInt8 *bytes = attribute->data;
		stream32(data, attribute->tag);
		if (attribute->tag == kATSUFontTag) {
			CFIndex lengthOffset = CFDataGetLength(data);
			stream32(data, 0);
			ATSUFontID id;
			memcpy(&id, bytes, sizeof(id));
			OSStatus status = flattenFont(data, id);
			if (status != noErr)
				return status;
			setStream32(data, lengthOffset, (UInt32) (CFDataGetLength(data) - lengthOffset - 4));
			continue;
		}
		stream32(data, attribute->size);
		unsigned step = attributeElementSize(attribute->tag);
		for (ByteCount j = 0; j < attribute->size;) {
			if (step == 2 && attribute->size - j >= 2) {
				UInt16 value;
				memcpy(&value, bytes + j, 2);
				stream16(data, value);
				j += 2;
			} else if (step == 4 && attribute->size - j >= 4) {
				UInt32 value;
				memcpy(&value, bytes + j, 4);
				stream32(data, value);
				j += 4;
			} else {
				CFDataAppendBytes(data, bytes + j, 1);
				j++;
			}
		}
		if (attribute->size & 1) {
			UInt8 pad = 0;
			CFDataAppendBytes(data, &pad, 1);
		}
	}
	for (size_t i = 0; i < style->featureCount; i++) {
		stream16(data, style->features[i].type);
		stream16(data, style->features[i].selector);
	}
	for (size_t i = 0; i < style->variationCount; i++) {
		stream32(data, style->variations[i].axis);
		stream32(data, (UInt32) style->variations[i].value);
	}
	setStream32(data, start, (UInt32) (CFDataGetLength(data) - start));
	return noErr;
}

static OSStatus makeStyleStream(ItemCount runs, const ATSUStyleRunInfo info[], ItemCount styles,
		const ATSUStyle styleArray[], CFMutableDataRef *stream)
{
	if ((runs && !info) || (styles && !styleArray))
		return paramErr;
	for (ItemCount i = 0; i < runs; i++)
		if (info[i].styleObjectIndex >= styles)
			return paramErr;
	for (ItemCount i = 0; i < styles; i++)
		if (!styleOf(styleArray[i]))
			return kATSUInvalidStyleErr;

	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
	if (!data)
		return memFullErr;
	stream32(data, kATSFlatDataUstlCurrentVersion);
	stream32(data, 0);
	stream32(data, 0);
	stream32(data, sizeof(ATSFlatDataMainHeaderBlock));
	stream32(data, (UInt32) sizeof(ATSFlatDataMainHeaderBlock) + 4 + runs * sizeof(ATSUStyleRunInfo));
	stream32(data, runs);
	for (ItemCount i = 0; i < runs; i++) {
		stream32(data, info[i].runLength);
		stream32(data, info[i].styleObjectIndex);
	}
	stream32(data, styles);
	for (ItemCount i = 0; i < styles; i++) {
		OSStatus status = flattenStyle(data, styleArray[i]);
		if (status != noErr) {
			CFRelease(data);
			return status;
		}
	}
	setStream32(data, 4, (UInt32) CFDataGetLength(data));
	*stream = data;
	return noErr;
}

OSStatus ATSUFlattenStyleRunsToStream(ATSUFlattenedDataStreamFormat iStreamFormat,
		ATSUFlattenStyleRunOptions iFlattenOptions, ItemCount iNumberOfRunInfo, const ATSUStyleRunInfo iRunInfoArray[],
		ItemCount iNumberOfStyleObjects, const ATSUStyle iStyleArray[], ByteCount iStreamBufferSize,
		void *oStreamBuffer, ByteCount *oActualStreamBufferSize)
{
	if (iStreamFormat != kATSUDataStreamUnicodeStyledText)
		return kATSUUnsupportedStreamFormatErr;
	if (!oActualStreamBufferSize || iFlattenOptions != kATSUFlattenOptionNoOptionsMask)
		return paramErr;
	CFMutableDataRef stream;
	OSStatus status = makeStyleStream(iNumberOfRunInfo, iRunInfoArray, iNumberOfStyleObjects, iStyleArray, &stream);
	if (status != noErr)
		return status;
	*oActualStreamBufferSize = (ByteCount) CFDataGetLength(stream);
	if (oStreamBuffer) {
		if (iStreamBufferSize < *oActualStreamBufferSize)
			status = kATSUOutputBufferTooSmallErr;
		else
			memcpy(oStreamBuffer, CFDataGetBytePtr(stream), (size_t) *oActualStreamBufferSize);
	}
	CFRelease(stream);
	return status;
}

static UInt16 flat16(const UInt8 *bytes)
{
	return (UInt16) ((UInt16) bytes[0] << 8 | bytes[1]);
}

static UInt32 flat32(const UInt8 *bytes)
{
	return (UInt32) flat16(bytes) << 16 | flat16(bytes + 2);
}

static OSStatus unflattenFont(const UInt8 *data, size_t size, ATSUFontID *id)
{
	if (size < 12 || flat32(data) != kATSFlattenedFontSpecifierRawNameData ||
			flat32(data + 4) > size - 8)
		return kATSUBadStreamErr;
	const UInt8 *end = data + 8 + flat32(data + 4);
	UInt32 count = flat32(data + 8);
	const UInt8 *p = data + 12;
	for (UInt32 i = 0; i < count; i++) {
		if (end - p < 20)
			return kATSUBadStreamErr;
		ByteCount length = flat32(p + 16);
		if (length > (ByteCount) (end - p - 20))
			return kATSUBadStreamErr;
		if (ATSUFindFontFromName(p + 20, length, flat32(p), flat32(p + 4), flat32(p + 8), flat32(p + 12), id) == noErr)
			return noErr;
		p += 20 + length;
	}
	return kATSUInvalidFontErr;
}

static OSStatus unflattenStyle(const UInt8 *bytes, size_t length, ATSUStyle style)
{
	const UInt8 *p = bytes + 16, *end = bytes + length;
	UInt32 attributes = flat32(bytes + 4), features = flat32(bytes + 8), variations = flat32(bytes + 12);
	for (UInt32 i = 0; i < attributes; i++) {
		if (end - p < 8)
			return kATSUBadStreamErr;
		ATSUAttributeTag tag = flat32(p);
		ByteCount size = flat32(p + 4);
		p += 8;
		if (size > (size_t) (end - p) || ((size & 1) && size == (size_t) (end - p)) || !size)
			return kATSUBadStreamErr;

		OSStatus status;
		if (tag == kATSUFontTag) {
			ATSUFontID id;
			status = unflattenFont(p, size, &id);
			if (status == noErr) {
				ByteCount idSize = sizeof(id);
				ATSUAttributeValuePtr attribute = &id;
				status = ATSUSetAttributes(style, 1, &tag, &idSize, &attribute);
			}
		} else {
			UInt8 *native = malloc(size);
			if (!native)
				return memFullErr;
			unsigned step = attributeElementSize(tag);
			for (ByteCount j = 0; j < size;) {
				if (step == 2 && size - j >= 2) {
					UInt16 value = flat16(p + j);
					memcpy(native + j, &value, 2);
					j += 2;
				} else if (step == 4 && size - j >= 4) {
					UInt32 value = flat32(p + j);
					memcpy(native + j, &value, 4);
					j += 4;
				} else {
					native[j] = p[j];
					j++;
				}
			}
			ATSUAttributeValuePtr attribute = native;
			status = ATSUSetAttributes(style, 1, &tag, &size, &attribute);
			free(native);
		}
		if (status != noErr)
			return status;
		p += (size_t) size + (size & 1);
	}
	if (features > (size_t) (end - p) / 4)
		return kATSUBadStreamErr;
	for (UInt32 i = 0; i < features; i++, p += 4) {
		ATSUFontFeatureType type = flat16(p);
		ATSUFontFeatureSelector selector = flat16(p + 2);
		OSStatus status = ATSUSetFontFeatures(style, 1, &type, &selector);
		if (status != noErr)
			return status;
	}
	if (variations > (size_t) (end - p) / 8)
		return kATSUBadStreamErr;
	for (UInt32 i = 0; i < variations; i++, p += 8) {
		ATSUFontVariationAxis axis = flat32(p);
		ATSUFontVariationValue value = (Fixed) flat32(p + 4);
		OSStatus status = ATSUSetVariations(style, 1, &axis, &value);
		if (status != noErr)
			return status;
	}
	return noErr;
}

OSStatus ATSUUnflattenStyleRunsFromStream(ATSUFlattenedDataStreamFormat iStreamFormat,
		ATSUUnFlattenStyleRunOptions iUnflattenOptions, ByteCount iStreamBufferSize, const void *iStreamBuffer,
		ItemCount iNumberOfRunInfo, ItemCount iNumberOfStyleObjects, ATSUStyleRunInfo oRunInfoArray[],
		ATSUStyle oStyleArray[], ItemCount *oActualNumberOfRunInfo, ItemCount *oActualNumberOfStyleObjects)
{
	if (iStreamFormat != kATSUDataStreamUnicodeStyledText)
		return kATSUUnsupportedStreamFormatErr;
	if (!iStreamBuffer || iUnflattenOptions != kATSUUnFlattenOptionNoOptionsMask)
		return paramErr;
	const UInt8 *data = iStreamBuffer;
	if (iStreamBufferSize < sizeof(ATSFlatDataMainHeaderBlock) ||
			flat32(data) > kATSFlatDataUstlCurrentVersion || flat32(data + 4) > iStreamBufferSize)
		return kATSUBadStreamErr;
	size_t size = flat32(data + 4), runOffset = flat32(data + 12), styleOffset = flat32(data + 16);
	if (size < sizeof(ATSFlatDataMainHeaderBlock) + 8 || runOffset < sizeof(ATSFlatDataMainHeaderBlock) ||
			runOffset > size - 8 || styleOffset < runOffset + 4 || styleOffset > size - 4)
		return kATSUBadStreamErr;
	ItemCount runCount = flat32(data + runOffset), styleCount = flat32(data + styleOffset);
	if (runCount > (styleOffset - runOffset - 4) / 8 || styleCount > (size - styleOffset - 4) / 16)
		return kATSUBadStreamErr;
	for (ItemCount i = 0; i < runCount; i++)
		if (flat32(data + runOffset + 8 + i * 8) >= styleCount)
			return kATSUBadStreamErr;
	if (oActualNumberOfRunInfo)
		*oActualNumberOfRunInfo = runCount;
	if (oActualNumberOfStyleObjects)
		*oActualNumberOfStyleObjects = styleCount;
	if ((oRunInfoArray && iNumberOfRunInfo < runCount) || (oStyleArray && iNumberOfStyleObjects < styleCount))
		return kATSUOutputBufferTooSmallErr;

	const UInt8 *p = data + styleOffset + 4, *end = data + size;
	ItemCount made = 0;
	OSStatus status = noErr;
	for (ItemCount i = 0; i < styleCount; i++) {
		if (end - p < 16 || flat32(p) < 16 || flat32(p) > (size_t) (end - p)) {
			status = kATSUBadStreamErr;
			break;
		}
		size_t length = flat32(p);
		if (oStyleArray) {
			status = ATSUCreateStyle(&oStyleArray[i]);
			if (status != noErr)
				break;
			made++;
			status = unflattenStyle(p, length, oStyleArray[i]);
			if (status != noErr)
				break;
		}
		p += length;
	}
	if (status != noErr) {
		for (ItemCount i = 0; i < made; i++) {
			ATSUDisposeStyle(oStyleArray[i]);
			oStyleArray[i] = NULL;
		}
		return status;
	}
	if (oRunInfoArray)
		for (ItemCount i = 0; i < runCount; i++)
			oRunInfoArray[i] = (ATSUStyleRunInfo) { flat32(data + runOffset + 4 + i * 8),
				flat32(data + runOffset + 8 + i * 8) };
	return noErr;
}

OSStatus ATSUCopyToHandle(ATSUStyle iStyle, Handle oStyleHandle)
{
	if (!oStyleHandle)
		return paramErr;
	CFMutableDataRef data;
	OSStatus status = makeStyleStream(0, NULL, 1, &iStyle, &data);
	if (status != noErr)
		return status;
	Size size = (Size) CFDataGetLength(data);
	SetHandleSize(oStyleHandle, size);
	status = MemError();
	if (status == noErr)
		memcpy(*oStyleHandle, CFDataGetBytePtr(data), (size_t) size);
	CFRelease(data);
	return status;
}

OSStatus ATSUPasteFromHandle(ATSUStyle iStyle, Handle iStyleHandle)
{
	if (!styleOf(iStyle))
		return kATSUInvalidStyleErr;
	if (!iStyleHandle || !*iStyleHandle)
		return paramErr;
	Size size = GetHandleSize(iStyleHandle);
	if (size <= 0)
		return kATSUBadStreamErr;
	SInt8 state = HGetState(iStyleHandle);
	HLock(iStyleHandle);
	ATSUStyle style;
	ItemCount count;
	OSStatus status = ATSUUnflattenStyleRunsFromStream(kATSUDataStreamUnicodeStyledText, 0, (ByteCount) size,
		*iStyleHandle, 0, 1, NULL, &style, NULL, &count);
	HSetState(iStyleHandle, state);
	if (status == noErr) {
		if (count != 1)
			return kATSUBadStreamErr;
		status = ATSUCopyAttributes(style, iStyle);
		ATSUDisposeStyle(style);
	}
	return status;
}
