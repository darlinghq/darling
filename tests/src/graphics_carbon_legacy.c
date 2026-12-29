/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <ColorSync/CMApplication.h>
#include <ColorSync/CMMComponent.h>
#include <ColorSync/CMDeviceIntegration.h>
#include <ColorSync/CMScriptingPlugin.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #e); exit(1); } } while (0)

static void transfer(CustomXFerRecPtr info)
{
	CHECK(info && info->refCon == 19);
}

static void quickDrawState(void)
{
	CGrafPtr original;
	GDHandle device;
	GetGWorld(&original, &device);
	GWorldPtr world;
	Rect bounds = {0, 0, 12, 12};
	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	SetGWorld(world, NULL);
	RgnHandle region = NewRgn();
	CHECK(region != NULL);
	RectRgn(region, &bounds);
	PaintRect(&bounds);
	QDRegionBitsRef snapshot = QDSaveRegionBits(region);
	CHECK(snapshot != NULL);
	EraseRect(&bounds);
	CHECK(QDRestoreRegionBits(region, snapshot) == noErr);
	RGBColor pixel;
	GetCPixel(1, 1, &pixel);
	CHECK(pixel.red == 0 && pixel.green == 0 && pixel.blue == 0);
	CHECK(QDDisposeRegionBits(snapshot) == paramErr); // the restore disposed of them
	snapshot = QDSaveRegionBits(region);
	CHECK(snapshot != NULL && QDDisposeRegionBits(snapshot) == noErr);
	CHECK(QDRestoreRegionBits(region, NULL) != noErr);
	Point pattern = {3, 5}, actual;
	QDSetPatternOrigin(pattern);
	QDGetPatternOrigin(&actual);
	CHECK(actual.v == pattern.v && actual.h == pattern.h);
	CustomXFerProcPtr proc;
	UInt32 flags, refcon;
	CHECK(SetPortCustomXFerProc(world, transfer, kXFerConvertPixelToRGB32, 19) == noErr);
	CHECK(GetPortCustomXFerProc(world, &proc, &flags, &refcon) == noErr);
	CHECK(proc == transfer && flags == kXFerConvertPixelToRGB32 && refcon == 19);
	CHECK(SetPortCustomXFerProc(world, NULL, 0, 0) == noErr);
	CHECK(SetPortCustomXFerProc(NULL, transfer, 0, 0) != noErr);
	const char cursorName[128] = "graphics-test-cursor";
	PixMapHandle pixMap = GetGWorldPixMap(world);
	CHECK(pixMap && LockPixels(pixMap));
	CHECK(!QDIsNamedPixMapCursorRegistered(cursorName));
	CHECK(QDRegisterNamedPixMapCursor(NULL, NULL, (Point) {0, 0}, cursorName) != noErr);
	CHECK(QDRegisterNamedPixMapCursor(pixMap, NULL, (Point) {1, 1}, cursorName) == noErr);
	CHECK(QDIsNamedPixMapCursorRegistered(cursorName));
	CHECK(QDUnregisterNamedPixMapCursor(cursorName) == noErr);
	CHECK(!QDIsNamedPixMapCursorRegistered(cursorName));
	UnlockPixels(pixMap);
	PicHandle picture = OpenPicture(&bounds);
	CHECK(picture && IsPortPictureBeingDefined(world));
	Handle open = SwapPortPicSaveHandle(world, NULL);
	CHECK(open != NULL && !IsPortPictureBeingDefined(world));
	SwapPortPicSaveHandle(world, open);
	CHECK(IsPortPictureBeingDefined(world));
	ClosePicture();
	KillPicture(picture);
	DisposeRgn(region);
	SetGWorld(original, device);
	DisposeGWorld(world);
}

static FMFont getFont(void)
{
	FMFontIterator iterator;
	FMFont font;
	CHECK(FMCreateFontIterator(NULL, NULL, 0, &iterator) == noErr);
	CHECK(FMGetNextFont(&iterator, &font) == noErr);
	CHECK(FMDisposeFontIterator(&iterator) == noErr);
	return font;
}

static void fontTables(FMFont font)
{
	FourCharCode format;
	CHECK(FMGetFontFormat(font, &format) == noErr && format != 0);
	CHECK(FMGetFontFormat(font, NULL) != noErr);
	ByteCount size = 0;
	CHECK(ATSFontGetTableDirectory(font, 0, NULL, &size) == noErr && size >= 12);
	UInt8 *buffer = malloc(size);
	ByteCount returned = 0;
	CHECK(buffer != NULL);
	CHECK(ATSFontGetTableDirectory(font, size, buffer, &returned) == noErr && returned == size);
	CHECK(ATSFontGetTableDirectory(font, 1, buffer, &returned) == noErr && returned == 1);
	free(buffer);
	FMFontFamily family;
	FMFontStyle style;
	CHECK(FMGetFontFamilyInstanceFromFont(font, &family, &style) == noErr);
	FMFontFamilyInstanceIterator iterator;
	CHECK(FMCreateFontFamilyInstanceIterator(family, &iterator) == noErr);
	FMFont instance;
	FMFontSize pointSize;
	CHECK(FMGetNextFontFamilyInstance(&iterator, &instance, &style, &pointSize) == noErr);
	CHECK(FMDisposeFontFamilyInstanceIterator(&iterator) == noErr);
	CHECK(ATSFontIteratorCreate(kATSFontContextLocal, NULL, NULL, 0, NULL) != noErr);
	FMFilter filter = { kFMCurrentFilterFormat, kFMFontTechnologyFilterSelector, { .fontTechnologyFilter = format } };
	FMFontIterator filtered;
	CHECK(FMCreateFontIterator(&filter, NULL, 0, &filtered) == noErr);
	CHECK(FMGetNextFont(&filtered, &instance) == noErr);
	FourCharCode foundFormat;
	CHECK(FMGetFontFormat(instance, &foundFormat) == noErr && foundFormat == format);
	CHECK(FMDisposeFontIterator(&filtered) == noErr);
	ATSFontContainerRef container;
	CHECK(ATSFontActivateFromMemory(NULL, 0, kATSFontContextLocal, kATSFontFormatUnspecified,
		NULL, kATSOptionFlagsDefault, &container) != noErr);
	CHECK(ATSFontFindFromContainer(0, kATSOptionFlagsDefault, 0, NULL, NULL) != noErr);
	CHECK(ATSCreateFontQueryRunLoopSource(0, 0, NULL, NULL) == NULL);
}

static void styledText(FMFont font)
{
	ATSUStyle style, copy;
	CHECK(ATSUCreateStyle(&style) == noErr && ATSUCreateStyle(&copy) == noErr);
	Fixed pointSize = 14 << 16;
	ATSUAttributeTag tag = kATSUSizeTag;
	ByteCount size = sizeof(pointSize);
	ATSUAttributeValuePtr attribute = &pointSize;
	CHECK(ATSUSetAttributes(style, 1, &tag, &size, &attribute) == noErr);
	Handle clipboard = NewHandle(0);
	CHECK(clipboard && ATSUCopyToHandle(style, clipboard) == noErr);
	CHECK(ATSUPasteFromHandle(copy, clipboard) == noErr);
	Fixed actualSize = 0;
	CHECK(ATSUGetAttribute(copy, tag, sizeof(actualSize), &actualSize, NULL) == noErr);
	CHECK(actualSize == pointSize);
	CHECK(ATSUPasteFromHandle(copy, NULL) != noErr);
	DisposeHandle(clipboard);

	ATSUStyleRunInfo run = {3, 0}, recovered;
	ByteCount needed = 0;
	CHECK(ATSUFlattenStyleRunsToStream(kATSUDataStreamUnicodeStyledText, 0,
		1, &run, 1, &style, 0, NULL, &needed) == noErr && needed > 0);
	UInt8 *bytes = malloc(needed);
	CHECK(bytes && ATSUFlattenStyleRunsToStream(kATSUDataStreamUnicodeStyledText, 0,
		1, &run, 1, &style, needed, bytes, &size) == noErr && size == needed);
	ATSUStyle unflattened = NULL;
	ItemCount runs = 0, styles = 0;
	CHECK(ATSUUnflattenStyleRunsFromStream(kATSUDataStreamUnicodeStyledText, 0, size, bytes,
		1, 1, &recovered, &unflattened, &runs, &styles) == noErr);
	CHECK(runs == 1 && styles == 1 && unflattened && recovered.runLength == run.runLength);
	CHECK(ATSUUnflattenStyleRunsFromStream(kATSUDataStreamUnicodeStyledText, 0, 1, bytes,
		0, 0, NULL, NULL, &runs, &styles) != noErr);
	free(bytes);
	ATSUDisposeStyle(unflattened);

	UniChar text[] = {'A', 'B', 'C'};
	UniCharCount length = 3;
	ATSUTextLayout layout;
	CHECK(ATSUCreateTextLayoutWithTextPtr(text, 0, length, length, 1, &length, &style, &layout) == noErr);
	ATSUTab tab = {40 << 16, kATSULeftTab}, got;
	ItemCount count = 0;
	CHECK(ATSUSetTabArray(layout, &tab, 1) == noErr);
	CHECK(ATSUGetTabArray(layout, 1, &got, &count) == noErr && count == 1 && got.tabPosition == tab.tabPosition);
	CHECK(ATSUSetTabArray(NULL, &tab, 1) != noErr);
	ATSUTab unsorted[3] = {{100 << 16, kATSULeftTab}, {50 << 16, kATSURightTab}, {200 << 16, kATSUDecimalTab}};
	ATSUTab sorted[3];
	CHECK(ATSUSetTabArray(layout, unsorted, 3) == noErr);
	CHECK(ATSUGetTabArray(layout, 3, sorted, &count) == noErr && count == 3);
	CHECK(sorted[0].tabPosition == 50 << 16 && sorted[1].tabPosition == 100 << 16 && sorted[2].tabPosition == 200 << 16);
	void *records = NULL;
	CHECK(ATSUDirectGetLayoutDataArrayPtrFromTextLayout(layout, 0,
		kATSUDirectDataLayoutRecordATSLayoutRecordCurrent, &records, &count) == noErr);
	CHECK(records && count >= length);
	CHECK(ATSUDirectReleaseLayoutDataArrayPtr(NULL, kATSUDirectDataLayoutRecordATSLayoutRecordCurrent, &records) == noErr);
	CHECK(ATSUGetGlyphInfo(layout, 0, length, &size, NULL) == noErr && size > 0);
	ATSUFontFallbacks fallback;
	CHECK(ATSUCreateFontFallbacks(&fallback) == noErr);
	ATSUFontID requested = font, found = 0;
	CHECK(ATSUSetObjFontFallbacks(fallback, 1, &requested, kATSUSequentialFallbacksPreferred) == noErr);
	ATSUFontFallbackMethod method;
	CHECK(ATSUGetObjFontFallbacks(fallback, 1, &found, &method, &count) == noErr);
	CHECK(count == 1 && found == requested && method == kATSUSequentialFallbacksPreferred);
	CHECK(ATSUDisposeFontFallbacks(fallback) == noErr);
	ATSUDisposeTextLayout(layout);
	ATSUDisposeStyle(copy);
	ATSUDisposeStyle(style);
}

static void fontReferences(FMFont font)
{
	CHECK(FNSEnabled());
	FNSSysInfo system = {0};
	system.iSysInfoVersion = kFNSCurSysInfoVersion;
	FNSSysInfoGet(&system);
	CHECK(system.oCurRefVersion && FNSMatchDefaultsGet());
	FNSFontReference original, copy;
	CHECK(FNSReferenceCreate(font, kFNSVersionDontCare, &original) == noErr);
	CHECK(FNSReferenceCreate(font, kFNSVersionDontCare, NULL) != noErr);
	FNSObjectVersion version;
	CHECK(FNSReferenceGetVersion(original, &version) == noErr && version == system.oCurRefVersion);
	ItemCount names;
	CHECK(FNSReferenceCountNames(original, &names) == noErr && names);
	ByteCount size;
	CHECK(FNSReferenceFlattenedSize(original, &size) == noErr && size > 0);
	void *data = malloc(size);
	CHECK(data && FNSReferenceFlatten(original, data, &size) == noErr);
	CHECK(FNSReferenceUnflatten(data, 0, &copy) != noErr);
	CHECK(FNSReferenceUnflatten(data, size, &copy) == noErr);
	FNSMatchOptions failure;
	CHECK(FNSReferenceMatch(original, copy, kFNSMatchDefaults, &failure) == noErr && failure == 0);
	CHECK(FNSReferenceDispose(copy) == noErr);
	free(data);
	char folder[] = "/tmp/graphics-font-test-XXXXXX";
	CHECK(mkdtemp(folder) != NULL);
	FSRef directory, file;
	CHECK(FSPathMakeRef((const UInt8 *) folder, &directory, NULL) == noErr);
	UniChar name[] = {'f','o','n','t'};
	FNSFontProfile profile;
	CHECK(FNSProfileCreateWithFSRef(&directory, 4, name, kFNSCreatorDefault, 1,
		kFNSVersionDontCare, &profile) == noErr);
	CHECK(FNSProfileAddReference(profile, original) == noErr);
	CHECK(FNSProfileAddReference(profile, original) == kFNSDuplicateReferenceErr);
	CHECK(FNSProfileCountReferences(profile, &names) == noErr && names == 1);
	UInt32 index;
	CHECK(FNSProfileMatchReference(profile, original, 0, 1, &index, &names) == noErr && names == 1);
	CHECK(FNSProfileGetIndReference(profile, index, &copy) == noErr);
	CHECK(FNSReferenceMatch(original, copy, 0, NULL) == noErr);
	CHECK(FNSReferenceDispose(copy) == noErr);
	CHECK(FNSProfileClose(profile) == noErr);
	CHECK(FSMakeFSRefUnicode(&directory, 4, name, kTextEncodingUnknown, &file) == noErr);
	CHECK(FNSProfileOpenWithFSRef(&file, true, &profile) == noErr);
	CHECK(FNSProfileRemoveReference(profile, original) == noErr);
	CHECK(FNSProfileCountReferences(profile, &names) == noErr && names == 0);
	CHECK(FNSProfileCompact(profile) == noErr && FNSProfileClose(profile) == noErr);
	CHECK(FNSReferenceDispose(original) == noErr);
	CHECK(FSDeleteObject(&file) == noErr);
	CHECK(rmdir(folder) == 0);
}

static Boolean initializerCalled;

static void pageInitializer(PMPageFormat format, PMDialog *dialog)
{
	CHECK(format && dialog && *dialog);
	initializerCalled = true;
	DialogRef window = NULL;
	CHECK(PMGetDialogPtr(*dialog, &window) == noErr && window);
	CHECK(PMSetDialogAccepted(*dialog, true) == noErr);
	Boolean state = false;
	CHECK(PMGetDialogAccepted(*dialog, &state) == noErr && state);
	CHECK(PMSetDialogDone(*dialog, true) == noErr);
	state = false;
	CHECK(PMGetDialogDone(*dialog, &state) == noErr && state);
}

static void printing(void)
{
	PMPrintSession session;
	PMPrintSettings settings, importedSettings;
	PMPageFormat format, importedFormat;
	CHECK(PMCreateSession(&session) == noErr);
	CHECK(PMCreatePrintSettings(&settings) == noErr);
	CHECK(PMCreatePageFormat(&format) == noErr);
	CHECK(PMSessionDefaultPrintSettings(session, settings) == noErr);
	CHECK(PMSessionDefaultPageFormat(session, format) == noErr);
	CHECK(PMSetColorMode(settings, kPMGray) == noErr);
	PMColorMode mode;
	CHECK(PMGetColorMode(settings, &mode) == noErr && mode == kPMGray);
	CHECK(PMGetColorMode(settings, NULL) != noErr);
	PMRect rect = {10, 12, 600, 500}, readback;
	CHECK(PMSetAdjustedPageRect(format, &rect) == noErr);
	CHECK(PMGetAdjustedPageRect(format, &readback) == noErr && readback.left == rect.left);
	Handle flat;
	PMPageFormat restored;
	CHECK(PMFlattenPageFormat(format, &flat) == noErr);
	CHECK(PMUnflattenPageFormat(flat, &restored) == noErr);
	CHECK(PMGetAdjustedPageRect(restored, &readback) == noErr && readback.left == rect.left);
	DisposeHandle(flat);
	PMRelease(restored);
	CHECK(PMSetCopies(settings, 3, false) == noErr);
	Handle record;
	CHECK(PMSessionMakeOldPrintRecord(session, settings, format, &record) == noErr && record);
	CHECK(PMSessionConvertOldPrintRecord(session, record, &importedSettings, &importedFormat) == noErr);
	UInt32 copies;
	CHECK(PMGetCopies(importedSettings, &copies) == noErr && copies == 3);
	DisposeHandle(record);
	CHECK(PMSessionConvertOldPrintRecord(session, NULL, &importedSettings, &importedFormat) != noErr);
	CHECK(PMSessionPrintDialogMain(session, settings, format, NULL, NULL) != noErr);
	CHECK(PMSessionPageSetupDialogMain(session, format, NULL, NULL) != noErr);
	CHECK(PMGetDialogPtr(NULL, NULL) != noErr && PMSetDialogDone(NULL, true) != noErr);
	Boolean accepted = false;
	PMPageSetupDialogInitUPP initializer = NewPMPageSetupDialogInitUPP(pageInitializer);
	CHECK(PMSessionPageSetupDialogMain(session, format, &accepted, initializer) == noErr);
	CHECK(initializerCalled && accepted);
	DisposePMPageSetupDialogInitUPP(initializer);
	PMRelease(importedFormat);
	PMRelease(importedSettings);
	PMRelease(format);
	PMRelease(settings);
	PMRelease(session);
}

static void color(void)
{
	CMColor source = { .rgb = {65535, 0, 0} }, altered, back;
	CHECK(CMConvertRGBToHSV(&source, &altered, 1) == noErr);
	CHECK(altered.hsv.saturation == 65535 && altered.hsv.value == 65535);
	CHECK(CMConvertHSVToRGB(&altered, &back, 1) == noErr);
	CHECK(back.rgb.red == 65535 && back.rgb.green == 0 && back.rgb.blue == 0);
	CHECK(CMConvertRGBToHLS(&source, &altered, 1) == noErr);
	CHECK(CMConvertHLSToRGB(&altered, &back, 1) == noErr && back.rgb.red == 65535);
	CHECK(CMConvertRGBToGray(&source, &altered, 1) == noErr && altered.gray.gray == 19712);
	// values measured on Mac OS X 10.14.4
	source.rgb = (CMRGBColor) {0, 65535, 0};
	CHECK(CMConvertRGBToGray(&source, &altered, 1) == noErr && altered.gray.gray == 38655);
	source.XYZ = (CMXYZColor) {13000, 7000, 600};
	CHECK(CMConvertXYZToLab(&source, NULL, &altered, 1) == noErr);
	CHECK(abs(altered.Lab.L - 34822) <= 32 && abs(altered.Lab.a - 51453) <= 32 && abs(altered.Lab.b - 48988) <= 32);
	CHECK(CMConvertXYZToLuv(&source, NULL, &altered, 1) == cmRangeOverFlow);
	CHECK(altered.Luv.u == 65280 && abs(altered.Luv.v - 39465) <= 32);
	CHECK(CMConvertXYZToYxy(&source, &altered, 1) == noErr);
	CHECK(altered.Yxy.capY == 14000 && altered.Yxy.x == 41357 && altered.Yxy.y == 22269);
	source.XYZ = (CMXYZColor) {0, 0, 0};
	CHECK(CMConvertXYZToLuv(&source, NULL, &altered, 1) == noErr);
	CHECK(altered.Luv.L == 0 && altered.Luv.u == 0 && altered.Luv.v == 0);
	CHECK(sizeof(CMMultichannel5Color) == 6 && sizeof(CMMultichannel7Color) == 8);
	CHECK(CMConvertRGBToHSV(NULL, &altered, 1) != noErr);
	CMXYZColor white = {31595, 32768, 27030};
	source.XYZ = white;
	CHECK(CMConvertXYZToLab(&source, &white, &altered, 1) == noErr);
	CHECK(altered.Lab.L == 65280 && altered.Lab.a == 32768 && altered.Lab.b == 32768);
	CHECK(CMConvertLabToXYZ(&altered, &white, &back, 1) == noErr);
	CHECK(abs(back.XYZ.Y - source.XYZ.Y) <= 2);
	// a Y word of 0x8000 (1.0) is one more than capY holds
	CHECK(CMConvertXYZToYxy(&source, &altered, 1) == cmRangeOverFlow && altered.Yxy.capY == 65535);
	CHECK(CMConvertYxyToXYZ(&altered, &back, 1) == noErr && abs(back.XYZ.Y - source.XYZ.Y) <= 1);
	CHECK(CMConvertXYZToLuv(&source, &white, &altered, 1) == noErr);
	CHECK(CMConvertLuvToXYZ(&altered, &white, &back, 1) == noErr && abs(back.XYZ.Y - source.XYZ.Y) <= 2);
	CHECK(CMConvertXYZToXYZ(&source, &white, &back, &white, cmBradfordChromaticAdaptation, 1) == noErr);
	CHECK(abs(back.XYZ.Y - source.XYZ.Y) <= 2);

	CMProfileRef profile = NULL;
	CHECK(CMGetDefaultProfileBySpace(cmRGBData, &profile) == noErr && profile);
	UInt32 needed = 0;
	CHECK(CMCreateProfileIdentifier(profile, NULL, &needed) == noErr && needed > 0);
	CMProfileIdentifierPtr identifier = malloc(needed);
	CHECK(identifier && CMCreateProfileIdentifier(profile, identifier, &needed) == noErr);
	UInt32 matches = 0;
	CMProfileRef found = NULL;
	CHECK(CMProfileIdentifierListSearch(identifier, &profile, 1, &matches, &found) == noErr);
	CHECK(matches == 1 && found);
	free(identifier);
	CMWorldRef world;
	CHECK(NCWNewColorWorld(&world, profile, profile) == noErr);
	CMCWInfoRecord info;
	CHECK(CMGetCWInfo(world, &info) == noErr && info.cmmCount > 0);
	CHECK(CMGetCWInfo(world, NULL) != noErr);
	CWDisposeColorWorld(world);
	UInt32 storage = 0;
	CHECK(CMMOpen(&storage, NULL) == noErr);
	Boolean valid = false;
	CHECK(CMMValidateProfile(&storage, profile, &valid) == noErr && valid);
	CHECK(NCMMInit(&storage, profile, profile) == noErr);
	CMColor matched = { .rgb = {12345, 23456, 34567} };
	CHECK(CMMMatchColors(&storage, &matched, 1) == noErr);
	CHECK(abs(matched.rgb.red - 12345) <= 257 && abs(matched.rgb.blue - 34567) <= 257);
	CHECK(CMMMatchColors(&storage, NULL, 1) != noErr);
	CHECK(CMMClose(&storage) == noErr);
	CMMatchRef scope;
	CHECK(NCMBeginMatching(profile, profile, &scope) == noErr);
	CMEndMatching(scope);
	CHECK(CMCloseProfile(profile) == noErr);
	CHECK(CMGetDeviceProfiles(cmPrinterDeviceClass, 0xffffffffu, &needed, NULL) != noErr);
	CHECK(CMGetDeviceProfiles(cmPrinterDeviceClass, 0xffffffffu, NULL, NULL) != noErr);
	CHECK(CMValidImage(NULL) != noErr);
	CHECK(CMCountImageProfiles(NULL, &needed) != noErr);
}

static void images(void)
{
	char path[] = "/tmp/graphics-icc-test-XXXXXX";
	CHECK(mkdtemp(path) != NULL);
	FSRef directory, file;
	CHECK(FSPathMakeRef((const UInt8 *) path, &directory, NULL) == noErr);
	UniChar name[] = {'p', 'i', 'x', '.', 'p', 'n', 'g'};
	FSSpec spec;
	CHECK(FSCreateFileUnicode(&directory, 7, name, 0, NULL, &file, &spec) == noErr);
	CFURLRef url = CFURLCreateFromFSRef(NULL, &file);
	CHECK(url != NULL);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 2, 2, 8, 8, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CHECK(context != NULL);
	CGContextSetRGBFillColor(context, 1, 0, 0, 1);
	CGContextFillRect(context, CGRectMake(0, 0, 2, 2));
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGImageDestinationRef destination = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, NULL);
	CHECK(image && destination);
	CGImageDestinationAddImage(destination, image, NULL);
	CHECK(CGImageDestinationFinalize(destination));
	CFRelease(destination);
	CGImageRelease(image);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	CFRelease(url);

	CMProfileRef profile, recovered;
	CHECK(CMGetDefaultProfileBySpace(cmRGBData, &profile) == noErr);
	CHECK(CMValidImage(&spec) == noErr);
	OSType colorSpace;
	CHECK(CMGetImageSpace(&spec, &colorSpace) == noErr && colorSpace == cmRGBData);
	CHECK(CMEmbedImage(&spec, &spec, true, profile) == noErr);
	UInt32 count = 0;
	CHECK(CMCountImageProfiles(&spec, &count) == noErr && count == 1);
	CHECK(CMGetIndImageProfile(&spec, 1, &recovered) == noErr && recovered);
	CHECK(CMCloseProfile(recovered) == noErr);
	CHECK(CMGetIndImageProfile(&spec, 2, &recovered) != noErr);
	CHECK(CMUnembedImage(&spec, &spec, true) == noErr);
	CHECK(CMCountImageProfiles(&spec, &count) == noErr && count == 0);
	CHECK(CMCloseProfile(profile) == noErr);
	// The image destination may have put a new file in the place of the one the reference was made for
	CHECK(FSpMakeFSRef(&spec, &file) == noErr);
	CHECK(FSDeleteObject(&file) == noErr);
	CHECK(rmdir(path) == 0);
}

static void dictionaries(void)
{
	FSSpec spec = {0};
	DCMDictionaryID dictionary;
	ItemCount count;
	CHECK(DCMNewDictionary(NULL, &spec, 0, NULL, false, 0, &dictionary) == dcmNoAccessMethodErr);
	CHECK(DCMDeriveNewDictionary(NULL, &spec, 0, false, 0, &dictionary) == dcmNotDictionaryErr);
	CHECK(DCMRegisterDictionaryFile(NULL, &dictionary) == dcmParamErr);
	CHECK(DCMGetFileFromDictionaryID(NULL, &spec) == dcmDictionaryNotOpenErr);
	CHECK(DCMGetDictionaryIDFromFile(&spec, NULL) == dcmParamErr);
	CHECK(LAOpenDictionary(NULL, &spec) == paramErr);
	CHECK(LACloseDictionary(NULL, &spec) == paramErr);
	CHECK(LAListAvailableDictionaries(NULL, 0, &count, NULL, NULL) == paramErr);
	CHECK(LAAddNewWord(NULL, &spec, NULL) == paramErr);
}

int main(void)
{
	quickDrawState();
	FMFont font = getFont();
	fontTables(font);
	styledText(font);
	fontReferences(font);
	printing();
	color();
	images();
	dictionaries();
	return 0;
}
