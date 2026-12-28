/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// Graphics importers of the Image Compression Manager (32-bit only, as on macOS): a component of the type 'grip'
// that decodes the image of a file and draws it into a QuickDraw graphics world, transformed by a matrix.
// PICT files (with or without the 512 byte header) are played by QuickDraw; JPEG, PNG, GIF, TIFF and BMP files
// are decoded by ImageIO. One component is registered per file type; GetGraphicsImporterForFile finds the type by
// looking at the file's first bytes and opens that component. The state of an importer is the storage of its
// component instance.
// The matrix may scale and translate (no rotation: codecUnimpErr from the drawing). The quality is stored and not
// used, and the graphics device is ignored.
// Reference: Image Compression Manager Reference, "Graphics Importer Components".
#ifndef __LP64__

#include <QuickTime/ImageCompression.h>
#include <ImageIO/ImageIO.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The sizes of the file formats' headers that the type detection reads
#define kSniffBytes 1024

// Where the image data comes from: a file, or a handle (a data reference of type 'hndl' or SetDataHandle)
struct Source {
	char path[1024];
	Handle handle;
};

struct Importer {
	UInt32 magic;
	struct Source source;
	Handle dataRef;              // a copy of the data reference that set the data, if one did
	OSType dataRefType;
	Boolean haveFile;            // a data source is set
	OSType type;                 // the file type ('PICT', 'JPEG', ...)
	Rect natural;
	CGrafPtr port;
	Boolean havePort;
	MatrixRecord matrix;
	Boolean haveMatrix;
	Rect bounds;
	Boolean haveBounds;
	CodecQ quality;
};

static void releaseDataRef(struct Importer *importer);

enum { kImporterMagic = 0x47524950 /* 'GRIP' */ };

static const OSType kImporterTypes[] = { 'PICT', 'JPEG', 'PNGf', 'GIFf', 'TIFF', 'BMPf', '8BPS', 'TPIC' };

// An importer is also registered under each file name extension it reads, in upper case and padded to four
// characters, with a flag that marks the subtype as an extension. Which extensions there are, the flag (0x1000) and
// that OpenADefaultComponent finds them is black-box observation of the component list of macOS 10.14.4.
// Test: quicktime_graphics_importer_registry.
enum { kSubTypeIsFileExtension = 0x1000 };

static const struct {
	OSType extension;
	OSType type;
} kImporterExtensions[] = {
	{ 'BMP ', 'BMPf' }, { 'GIF ', 'GIFf' }, { 'JPE ', 'JPEG' }, { 'JPEG', 'JPEG' }, { 'JPG ', 'JPEG' },
	{ 'PCT ', 'PICT' }, { 'PIC ', 'PICT' }, { 'PICT', 'PICT' }, { 'PNG ', 'PNGf' }, { 'PSD ', '8BPS' },
	{ 'TGA ', 'TPIC' }, { 'TIF ', 'TIFF' }, { 'TIFF', 'TIFF' },
};

static struct Importer *importerOf(ComponentInstance ci)
{
	Handle storage = ci ? GetComponentInstanceStorage(ci) : NULL;
	struct Importer *importer = storage ? (struct Importer *) *storage : NULL;
	return importer && importer->magic == kImporterMagic ? importer : NULL;
}

static ComponentResult importerEntry(ComponentParameters *cp, Handle storage)
{
	switch (cp->what) {
		case kComponentOpenSelect: {
			Handle h = NewHandleClear(sizeof(struct Importer));
			if (!h)
				return memFullErr;
			struct Importer *importer = (struct Importer *) *h;
			importer->magic = kImporterMagic;
			importer->quality = codecNormalQuality;
			SetIdentityMatrix(&importer->matrix);
			SetComponentInstanceStorage((ComponentInstance) cp->params[0], h);
			return noErr;
		}
		case kComponentCloseSelect:
			if (storage) {
				releaseDataRef((struct Importer *) *storage);
				DisposeHandle(storage);
			}
			return noErr;
		case kComponentVersionSelect:
			return 0x00010000;
		default:
			return badComponentSelector;
	}
}

static pthread_once_t g_registered = PTHREAD_ONCE_INIT;

static void registerImporters(void)
{
	for (size_t i = 0; i < sizeof(kImporterTypes) / sizeof(kImporterTypes[0]); i++) {
		ComponentDescription description = { GraphicsImporterComponentType, kImporterTypes[i], 'appl', 0, 0 };
		RegisterComponent(&description, importerEntry, registerComponentGlobal, NULL, NULL, NULL);
	}
	for (size_t i = 0; i < sizeof(kImporterExtensions) / sizeof(kImporterExtensions[0]); i++) {
		ComponentDescription description = { GraphicsImporterComponentType, kImporterExtensions[i].extension, 'appl',
			kSubTypeIsFileExtension, 0 };
		RegisterComponent(&description, importerEntry, registerComponentGlobal, NULL, NULL, NULL);
	}
}

// A program may open an importer through the Component Manager without calling any QuickTime function first, so the
// importers are there as soon as the framework is.
__attribute__((constructor)) static void registerImportersAtLoad(void)
{
	pthread_once(&g_registered, registerImporters);
}

// ---- matrices -------------------------------------------------------------------------------------------------

// The third column of a matrix is a Fract (2.30), the others Fixed (16.16)
static void toDouble(const MatrixRecord *m, double d[3][3])
{
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			d[i][j] = m->matrix[i][j] / (j == 2 ? 1073741824.0 : 65536.0);
}

static void fromDouble(const double d[3][3], MatrixRecord *m)
{
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			m->matrix[i][j] = (Fixed) (d[i][j] * (j == 2 ? 1073741824.0 : 65536.0) + (d[i][j] < 0 ? -0.5 : 0.5));
}

// next = first * second, the transformation of the first applied before that of the second
static void multiply(const double a[3][3], const double b[3][3], double out[3][3])
{
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			out[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
}

void SetIdentityMatrix(MatrixRecord *matrix)
{
	if (!matrix)
		return;
	memset(matrix, 0, sizeof(*matrix));
	matrix->matrix[0][0] = 0x10000;
	matrix->matrix[1][1] = 0x10000;
	matrix->matrix[2][2] = 0x40000000;
}

// The transformations are added to the matrix: what it did before happens first
static void concatDouble(MatrixRecord *m, const double t[3][3])
{
	double a[3][3], r[3][3];
	toDouble(m, a);
	multiply(a, t, r);
	fromDouble(r, m);
}

void TranslateMatrix(MatrixRecord *m, Fixed deltaH, Fixed deltaV)
{
	if (!m)
		return;
	double t[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { deltaH / 65536.0, deltaV / 65536.0, 1 } };
	concatDouble(m, t);
}

void ScaleMatrix(MatrixRecord *m, Fixed scaleX, Fixed scaleY, Fixed aboutX, Fixed aboutY)
{
	if (!m)
		return;
	double sx = scaleX / 65536.0, sy = scaleY / 65536.0, ax = aboutX / 65536.0, ay = aboutY / 65536.0;
	double t[3][3] = { { sx, 0, 0 }, { 0, sy, 0 }, { ax - sx * ax, ay - sy * ay, 1 } };
	concatDouble(m, t);
}

void ConcatMatrix(const MatrixRecord *a, MatrixRecord *b)
{
	if (!a || !b)
		return;
	double x[3][3], y[3][3], r[3][3];
	toDouble(a, x);
	toDouble(b, y);
	multiply(x, y, r);
	fromDouble(r, b);
}

void RectMatrix(MatrixRecord *matrix, const Rect *srcRect, const Rect *dstRect)
{
	if (!matrix || !srcRect || !dstRect)
		return;
	double sw = srcRect->right - srcRect->left, sh = srcRect->bottom - srcRect->top;
	double sx = sw != 0 ? (dstRect->right - dstRect->left) / sw : 1, sy = sh != 0 ? (dstRect->bottom - dstRect->top) / sh : 1;
	double t[3][3] = { { sx, 0, 0 }, { 0, sy, 0 }, { dstRect->left - sx * srcRect->left, dstRect->top - sy * srcRect->top, 1 } };
	fromDouble(t, matrix);
}

// ---- pixel worlds ---------------------------------------------------------------------------------------------

OSErr QTNewGWorldFromPtr(GWorldPtr *gw, OSType pixelFormat, const Rect *boundsRect, CTabHandle cTable,
	GDHandle aGDevice, GWorldFlags flags, void *baseAddr, long rowBytes)
{
	return NewGWorldFromPtr(gw, pixelFormat, boundsRect, cTable, aGDevice, flags, (Ptr) baseAddr, (SInt32) rowBytes);
}

// ---- files ----------------------------------------------------------------------------------------------------

// The data of a source as a stream. A handle's data is read in place; the stream is closed with fclose.
static FILE *openSource(const struct Source *src)
{
	if (src->handle) {
		long size = GetHandleSize(src->handle);
		return size > 0 ? fmemopen(*src->handle, (size_t) size, "rb") : NULL;
	}
	return fopen(src->path, "rb");
}

static Boolean readFile(const struct Source *src, uint8_t *buffer, size_t size, size_t *got)
{
	FILE *f = openSource(src);
	if (!f)
		return false;
	*got = fread(buffer, 1, size, f);
	fclose(f);
	return true;
}

static Boolean looksLikePict(const uint8_t *b, size_t n, size_t *offset)
{
	// version 2 pictures: the size and the frame, then 0x0011 0x02FF
	for (size_t o = 0; o <= 512 && o + 14 <= n; o += 512)
		if (b[o + 10] == 0x00 && b[o + 11] == 0x11 && b[o + 12] == 0x02 && b[o + 13] == 0xFF) {
			*offset = o;
			return true;
		}
	return false;
}

static OSType typeOfFile(const struct Source *src, size_t *pictOffset)
{
	uint8_t b[kSniffBytes];
	size_t n = 0;
	*pictOffset = 0;
	memset(b, 0xFF, sizeof(b));
	if (!readFile(src, b, sizeof(b), &n) || n < 4)
		return 0;
	if (b[0] == 0xFF && b[1] == 0xD8)
		return 'JPEG';
	if (b[0] == 0x89 && memcmp(b + 1, "PNG", 3) == 0)
		return 'PNGf';
	if (memcmp(b, "GIF8", 4) == 0)
		return 'GIFf';
	if (memcmp(b, "II*\0", 4) == 0 || memcmp(b, "MM\0*", 4) == 0)
		return 'TIFF';
	if (b[0] == 'B' && b[1] == 'M')
		return 'BMPf';
	if (memcmp(b, "8BPS", 4) == 0 && b[4] == 0 && b[5] == 1)
		return '8BPS';
	if (looksLikePict(b, n, pictOffset))
		return 'PICT';
	// A TGA file has no signature; ImageIO knows its header
	CFDataRef head = CFDataCreate(NULL, b, (CFIndex) (n < sizeof(b) ? n : sizeof(b)));
	CGImageSourceRef source = head ? CGImageSourceCreateWithData(head, NULL) : NULL;
	CFStringRef uti = source ? CGImageSourceGetType(source) : NULL;
	Boolean targa = uti && CFEqual(uti, CFSTR("com.truevision.tga-image"));
	if (source)
		CFRelease(source);
	if (head)
		CFRelease(head);
	return targa ? 'TPIC' : 0;
}

static Boolean pathOfSpec(const FSSpec *spec, char *path, size_t size)
{
	FSRef ref;
	if (!spec || FSpMakeFSRef(spec, &ref) != noErr)
		return false;
	return FSRefMakePath(&ref, (UInt8 *) path, (UInt32) size) == noErr;
}

// What the file holds, for the description and the bounds
struct Details {
	Rect natural;
	SInt16 depth;
	CodecType codec;
	const char *name;
	long fileSize;
};

// The picture's own pixel depth: that of the deepest pixel map it draws (QuickDraw plays the picture to find out);
// a picture of shapes only is 32 deep, as QuickTime describes it
extern short _QDPictureGetPixelDepth(PicHandle pic);

static Boolean pictDetails(const struct Source *src, size_t offset, struct Details *d)
{
	FILE *f = openSource(src);
	long size;
	if (!f)
		return false;
	fseek(f, 0, SEEK_END);
	size = ftell(f) - (long) offset;
	if (size < 10) {
		fclose(f);
		return false;
	}
	Handle pic = NewHandle(size);
	if (!pic) {
		fclose(f);
		return false;
	}
	fseek(f, (long) offset, SEEK_SET);
	size_t got = fread(*pic, 1, (size_t) size, f);
	fclose(f);
	if ((long) got != size) {
		DisposeHandle(pic);
		return false;
	}
	const uint8_t *b = (const uint8_t *) *pic;
	d->natural.top = (short) (b[2] << 8 | b[3]);
	d->natural.left = (short) (b[4] << 8 | b[5]);
	d->natural.bottom = (short) (b[6] << 8 | b[7]);
	d->natural.right = (short) (b[8] << 8 | b[9]);
	short depth = _QDPictureGetPixelDepth((PicHandle) pic);
	d->depth = depth > 1 ? depth : 32;
	DisposeHandle(pic);
	d->codec = 'PICT';
	d->name = "Photo - JPEG";
	return true;
}

static CGImageRef copyImage(const struct Source *src)
{
	if (src->handle) {
		CFDataRef data = CFDataCreate(NULL, (const UInt8 *) *src->handle, GetHandleSize(src->handle));
		CGImageSourceRef source = data ? CGImageSourceCreateWithData(data, NULL) : NULL;
		CGImageRef image = source ? CGImageSourceCreateImageAtIndex(source, 0, NULL) : NULL;
		if (source)
			CFRelease(source);
		if (data)
			CFRelease(data);
		return image;
	}
	const char *path = src->path;
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *) path, (CFIndex) strlen(path), false);
	CGImageSourceRef source = url ? CGImageSourceCreateWithURL(url, NULL) : NULL;
	CGImageRef image = source ? CGImageSourceCreateImageAtIndex(source, 0, NULL) : NULL;
	if (source)
		CFRelease(source);
	if (url)
		CFRelease(url);
	return image;
}

// QuickTime describes a gray image by the depth 32 plus its bits per pixel (an 8-bit gray image is 40 deep), a color
// image by 24, or 32 when it has an alpha channel, a palette image by its bits per pixel. The importer reads that off
// the file's own header (the image decoder may give a gray file as RGB): the frame header of a JPEG file and the
// header chunk of a PNG file. For the other formats the decoded image tells.
static SInt16 depthOfHeader(const struct Source *src, OSType type)
{
	uint8_t b[64];
	size_t n = 0;
	if (!readFile(src, b, sizeof(b), &n))
		return 0;
	if (type == 'PNGf' && n >= 26 && memcmp(b + 12, "IHDR", 4) == 0) {
		int bits = b[24], colorType = b[25];
		switch (colorType) {
			case 0: case 4: return (SInt16) (32 + (bits > 8 ? 16 : bits));
			case 2: return 24;
			case 3: return (SInt16) bits;
			case 6: return 32;
		}
		return 0;
	}
	if (type == 'JPEG') {
		FILE *f = openSource(src);
		int c;
		SInt16 depth = 0;
		if (!f)
			return 0;
		fseek(f, 2, SEEK_SET);
		// the markers, up to the frame header: precision, height, width, the number of components
		while ((c = fgetc(f)) == 0xFF) {
			int marker = fgetc(f), length;
			uint8_t segment[8];
			if (marker == EOF)
				break;
			length = (fgetc(f) << 8) | fgetc(f);
			if (length < 2)
				break;
			if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC) {
				if (length >= 8 && fread(segment, 1, 6, f) == 6) {
					int precision = segment[0], components = segment[5];
					depth = components == 1 ? (SInt16) (32 + (precision > 8 ? 16 : precision)) : components == 4 ? 32 : 24;
				}
				break;
			}
			fseek(f, length - 2, SEEK_CUR);
		}
		fclose(f);
		return depth;
	}
	if (type == 'GIFf')
		return 8;
	if (type == '8BPS' && n >= 24) {
		// a Photoshop file's depth is its channels times the bits of a channel
		int depth = ((b[12] << 8) | b[13]) * ((b[22] << 8) | b[23]);
		return (SInt16) (depth > 32 ? 32 : depth);
	}
	return 0;
}

static SInt16 depthOfImage(const struct Source *src, OSType type, CGImageRef image)
{
	SInt16 depth = depthOfHeader(src, type);
	if (depth)
		return depth;
	CGColorSpaceRef space = CGImageGetColorSpace(image);
	CGColorSpaceModel model = space ? CGColorSpaceGetModel(space) : kCGColorSpaceModelRGB;
	if (model == kCGColorSpaceModelMonochrome)
		return (SInt16) (32 + (CGImageGetBitsPerComponent(image) > 8 ? 16 : 8));
	if (model == kCGColorSpaceModelIndexed)
		return 8;
	CGImageAlphaInfo alphaInfo = CGImageGetAlphaInfo(image);
	Boolean hasAlpha = alphaInfo != kCGImageAlphaNone && alphaInfo != kCGImageAlphaNoneSkipFirst && alphaInfo != kCGImageAlphaNoneSkipLast;
	return hasAlpha ? 32 : 24;
}

static Boolean imageDetails(const struct Source *src, OSType type, struct Details *d)
{
	CGImageRef image = copyImage(src);
	if (!image)
		return false;
	SetRect(&d->natural, 0, 0, (short) CGImageGetWidth(image), (short) CGImageGetHeight(image));
	d->depth = depthOfImage(src, type, image);
	switch (type) {
		case 'JPEG': d->codec = 'jpeg'; d->name = "Photo - JPEG"; break;
		case 'PNGf': d->codec = 'png '; d->name = "PNG"; break;
		case 'GIFf': d->codec = 'gif '; d->name = "GIF"; break;
		case 'TIFF': d->codec = 'tiff'; d->name = "TIFF"; break;
		case '8BPS': d->codec = '8BPS'; d->name = "Planar RGB"; break;
		case 'TPIC': d->codec = 'tga '; d->name = "TGA"; break;
		default: d->codec = 'WRLE'; d->name = "BMP"; break;
	}
	CGImageRelease(image);
	return true;
}

static Boolean fileDetails(struct Importer *importer, struct Details *d)
{
	size_t pictOffset;
	memset(d, 0, sizeof(*d));
	if (!importer->haveFile)
		return false;
	OSType type = typeOfFile(&importer->source, &pictOffset);
	if (!type)
		return false;
	FILE *f = openSource(&importer->source);
	if (f) {
		fseek(f, 0, SEEK_END);
		d->fileSize = ftell(f);
		fclose(f);
	}
	return type == 'PICT' ? pictDetails(&importer->source, pictOffset, d) : imageDetails(&importer->source, type, d);
}

static OSErr openImporterWithSource(const struct Source *src, ComponentInstance *gi)
{
	size_t pictOffset;
	OSType type = typeOfFile(src, &pictOffset);
	if (!type)
		return src->handle ? cantFindHandler : badFileFormat;
	ComponentDescription description = { GraphicsImporterComponentType, type, 0, 0, 0 };
	Component component = FindNextComponent(NULL, &description);
	if (!component)
		return badFileFormat;
	OSErr err = OpenAComponent(component, gi);
	if (err != noErr)
		return err;
	return noErr;
}

static OSErr openImporterForFile(const FSSpec *theFile, ComponentInstance *gi)
{
	struct Source src;

	if (!gi)
		return paramErr;
	*gi = NULL;
	pthread_once(&g_registered, registerImporters);
	memset(&src, 0, sizeof(src));
	if (!pathOfSpec(theFile, src.path, sizeof(src.path)))
		return fnfErr;
	OSErr err = openImporterWithSource(&src, gi);
	if (err != noErr)
		return err;
	err = (OSErr) GraphicsImportSetDataFile(*gi, theFile);
	if (err != noErr) {
		CloseComponent(*gi);
		*gi = NULL;
	}
	return err;
}

OSErr GetGraphicsImporterForFile(const FSSpec *theFile, ComponentInstance *gi)
{
	return openImporterForFile(theFile, gi);
}

OSErr GetGraphicsImporterForFileWithFlags(const FSSpec *theFile, ComponentInstance *gi, UInt32 flags)
{
	return openImporterForFile(theFile, gi);
}

ComponentResult GraphicsImportSetDataFile(ComponentInstance ci, const FSSpec *theFile)
{
	struct Importer *importer = importerOf(ci);
	struct Source src;
	size_t pictOffset;
	if (!importer)
		return badComponentInstance;
	memset(&src, 0, sizeof(src));
	if (!pathOfSpec(theFile, src.path, sizeof(src.path)))
		return fnfErr;
	if (!typeOfFile(&src, &pictOffset))
		return badFileFormat;
	releaseDataRef(importer);
	importer->source = src;
	importer->haveFile = true;
	struct Details details;
	if (!fileDetails(importer, &details))
		return badImageDescription;
	importer->natural = details.natural;
	return noErr;
}

// ---- data handles and data references ---------------------------------------------------------------------------

static void releaseDataRef(struct Importer *importer)
{
	if (importer->dataRef) {
		DisposeHandle(importer->dataRef);
		importer->dataRef = NULL;
	}
	importer->dataRefType = 0;
}

// The handle that a data reference of type 'hndl' refers to: the reference holds the handle, optionally followed by
// the name of the data. The data kinds that name a file ('alis') are resolved through the alias.
static OSErr sourceOfDataRef(Handle dataRef, OSType dataRefType, struct Source *src)
{
	memset(src, 0, sizeof(*src));
	if (!dataRef)
		return paramErr;
	if (dataRefType == 'hndl') {
		if (GetHandleSize(dataRef) < (long) sizeof(Handle))
			return paramErr;
		memcpy(&src->handle, *dataRef, sizeof(Handle));
		return src->handle ? noErr : paramErr;
	}
	if (dataRefType == 'alis') {
		FSSpec spec;
		Boolean wasChanged;
		OSErr err = ResolveAlias(NULL, (AliasHandle) dataRef, &spec, &wasChanged);
		if (err != noErr)
			return err;
		return pathOfSpec(&spec, src->path, sizeof(src->path)) ? noErr : fnfErr;
	}
	return handlerNotFoundErr;
}

static ComponentResult setImporterData(struct Importer *importer, const struct Source *src)
{
	size_t pictOffset;
	if (!typeOfFile(src, &pictOffset))
		return cantFindHandler;
	importer->source = *src;
	importer->haveFile = true;
	struct Details details;
	if (!fileDetails(importer, &details))
		return badImageDescription;
	importer->natural = details.natural;
	return noErr;
}

ComponentResult GraphicsImportSetDataHandle(ComponentInstance ci, Handle h)
{
	struct Importer *importer = importerOf(ci);
	struct Source src;
	if (!importer)
		return badComponentInstance;
	if (!h)
		return paramErr;
	memset(&src, 0, sizeof(src));
	src.handle = h;
	releaseDataRef(importer);
	return setImporterData(importer, &src);
}

ComponentResult GraphicsImportGetDataHandle(ComponentInstance ci, Handle *h)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	if (!h)
		return paramErr;
	*h = importer->source.handle;
	return importer->source.handle ? noErr : dataNoDataRef;
}

ComponentResult GraphicsImportSetDataReference(ComponentInstance ci, Handle dataRef, OSType dataRefType)
{
	struct Importer *importer = importerOf(ci);
	struct Source src;
	if (!importer)
		return badComponentInstance;
	OSErr err = sourceOfDataRef(dataRef, dataRefType, &src);
	if (err == handlerNotFoundErr)
		return cantFindHandler;
	if (err != noErr)
		return err;
	Handle copy = dataRef;
	if (HandToHand(&copy) != noErr)
		return memFullErr;
	ComponentResult result = setImporterData(importer, &src);
	if (result != noErr) {
		DisposeHandle(copy);
		return result;
	}
	releaseDataRef(importer);
	importer->dataRef = copy;
	importer->dataRefType = dataRefType;
	return noErr;
}

ComponentResult GraphicsImportGetDataReference(ComponentInstance ci, Handle *dataRef, OSType *dataRefType)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	if (!dataRef || !dataRefType)
		return paramErr;
	*dataRef = NULL;
	*dataRefType = 0;
	if (!importer->haveFile)
		return dataNoDataRef;
	if (importer->dataRef) {
		Handle copy = importer->dataRef;
		if (HandToHand(&copy) != noErr)
			return memFullErr;
		*dataRef = copy;
		*dataRefType = importer->dataRefType;
	}
	return noErr;
}

static OSErr openImporterForDataRef(Handle dataRef, OSType dataRefType, ComponentInstance *gi)
{
	struct Source src;
	if (!gi)
		return paramErr;
	*gi = NULL;
	pthread_once(&g_registered, registerImporters);
	OSErr err = sourceOfDataRef(dataRef, dataRefType, &src);
	if (err == handlerNotFoundErr)
		return err;
	if (err != noErr)
		return err;
	ComponentInstance instance = NULL;
	err = openImporterWithSource(&src, &instance);
	if (err != noErr)
		return err;
	err = (OSErr) GraphicsImportSetDataReference(instance, dataRef, dataRefType);
	if (err != noErr) {
		CloseComponent(instance);
		return err;
	}
	*gi = instance;
	return noErr;
}

OSErr GetGraphicsImporterForDataRef(Handle dataRef, OSType dataRefType, ComponentInstance *gi)
{
	return openImporterForDataRef(dataRef, dataRefType, gi);
}

OSErr GetGraphicsImporterForDataRefWithFlags(Handle dataRef, OSType dataRefType, ComponentInstance *gi, UInt32 flags)
{
	return openImporterForDataRef(dataRef, dataRefType, gi);
}

ComponentResult GraphicsImportGetNaturalBounds(ComponentInstance ci, Rect *naturalBounds)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	if (!naturalBounds)
		return paramErr;
	// QUIRK: before any data was set the natural bounds fail with cantOpenHandler (-2004). Observed on macOS 10.14.4
	// (tier 2, mac-probes/rl1204-host5/qt1.c E2). Test: quicktime_graphics_importers (data references).
	if (!importer->haveFile)
		return cantOpenHandler;
	*naturalBounds = importer->natural;
	return noErr;
}

ComponentResult GraphicsImportGetImageDescription(ComponentInstance ci, ImageDescriptionHandle *desc)
{
	struct Importer *importer = importerOf(ci);
	struct Details details;
	if (!importer)
		return badComponentInstance;
	if (!desc)
		return paramErr;
	*desc = NULL;
	if (!fileDetails(importer, &details))
		return importer->haveFile ? badImageDescription : dataNoDataRef;
	Handle h = NewHandleClear(sizeof(ImageDescription));
	if (!h)
		return memFullErr;
	ImageDescription *d = (ImageDescription *) *h;
	d->idSize = sizeof(ImageDescription);
	d->cType = details.codec;
	d->version = 0;
	d->revisionLevel = 0;
	d->temporalQuality = 0;
	d->spatialQuality = codecNormalQuality;
	d->width = details.natural.right - details.natural.left;
	d->height = details.natural.bottom - details.natural.top;
	d->hRes = 72 << 16;
	d->vRes = 72 << 16;
	d->dataSize = details.fileSize;
	d->frameCount = 1;
	d->name[0] = (UInt8) strlen(details.name);
	memcpy(d->name + 1, details.name, d->name[0]);
	d->depth = details.depth;
	d->clutID = -1;
	*desc = (ImageDescriptionHandle) h;
	return noErr;
}

ComponentResult GraphicsImportSetMatrix(ComponentInstance ci, const MatrixRecord *matrix)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	if (!matrix)
		return paramErr;
	importer->matrix = *matrix;
	importer->haveMatrix = true;
	importer->haveBounds = false;
	return noErr;
}

ComponentResult GraphicsImportGetMatrix(ComponentInstance ci, MatrixRecord *matrix)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	if (!matrix)
		return paramErr;
	*matrix = importer->matrix;
	return noErr;
}

// Setting the bounds sets the matrix that maps the natural bounds onto them
ComponentResult GraphicsImportSetBoundsRect(ComponentInstance ci, const Rect *bounds)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	if (!bounds)
		return paramErr;
	importer->bounds = *bounds;
	importer->haveBounds = true;
	RectMatrix(&importer->matrix, &importer->natural, bounds);
	importer->haveMatrix = true;
	return noErr;
}

ComponentResult GraphicsImportGetBoundsRect(ComponentInstance ci, Rect *bounds)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	if (!bounds)
		return paramErr;
	double m[3][3];
	toDouble(&importer->matrix, m);
	bounds->left = (short) (importer->natural.left * m[0][0] + m[2][0] + 0.5);
	bounds->top = (short) (importer->natural.top * m[1][1] + m[2][1] + 0.5);
	bounds->right = (short) (importer->natural.right * m[0][0] + m[2][0] + 0.5);
	bounds->bottom = (short) (importer->natural.bottom * m[1][1] + m[2][1] + 0.5);
	return noErr;
}

ComponentResult GraphicsImportSetGWorld(ComponentInstance ci, CGrafPtr port, GDHandle gd)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	importer->port = port;
	importer->havePort = true;
	return noErr;
}

ComponentResult GraphicsImportGetGWorld(ComponentInstance ci, CGrafPtr *port, GDHandle *gd)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	if (port)
		*port = importer->havePort ? importer->port : NULL;
	if (gd)
		*gd = NULL;
	return noErr;
}

ComponentResult GraphicsImportSetQuality(ComponentInstance ci, CodecQ quality)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	importer->quality = quality;
	return noErr;
}

ComponentResult GraphicsImportGetQuality(ComponentInstance ci, CodecQ *quality)
{
	struct Importer *importer = importerOf(ci);
	if (!importer)
		return badComponentInstance;
	if (!quality)
		return paramErr;
	*quality = importer->quality;
	return noErr;
}

// ---- drawing --------------------------------------------------------------------------------------------------

// The rectangle of the image in the port: the natural bounds through the matrix
static OSErr destinationRect(const struct Importer *importer, Rect *dest)
{
	double m[3][3];
	toDouble(&importer->matrix, m);
	if (m[0][1] != 0 || m[1][0] != 0 || m[0][2] != 0 || m[1][2] != 0)
		return codecUnimpErr;
	double x0 = importer->natural.left * m[0][0] + m[2][0], x1 = importer->natural.right * m[0][0] + m[2][0];
	double y0 = importer->natural.top * m[1][1] + m[2][1], y1 = importer->natural.bottom * m[1][1] + m[2][1];
	dest->left = (short) (x0 < x1 ? x0 + 0.5 : x1 + 0.5);
	dest->right = (short) (x0 < x1 ? x1 + 0.5 : x0 + 0.5);
	dest->top = (short) (y0 < y1 ? y0 + 0.5 : y1 + 0.5);
	dest->bottom = (short) (y0 < y1 ? y1 + 0.5 : y0 + 0.5);
	return noErr;
}

// Whether a TIFF file's first image has its alpha channel marked as associated (ExtraSamples 1) or unspecified (0),
// not as unassociated (2). The image decoder hands over every image with premultiplied colours, so it cannot tell
// the kinds of file apart; a file of the first two kinds holds colours that are premultiplied already.
static Boolean tiffHasPremultipliedColors(const struct Source *src)
{
	FILE *f = openSource(src);
	uint8_t head[8], entry[12];
	Boolean premultiplied = false;
	if (!f)
		return false;
	if (fread(head, 1, sizeof(head), f) == sizeof(head) && (memcmp(head, "II*\0", 4) == 0 || memcmp(head, "MM\0*", 4) == 0)) {
		Boolean big = head[0] == 'M';
#define U16(p) (big ? (uint32_t) ((p)[0] << 8 | (p)[1]) : (uint32_t) ((p)[1] << 8 | (p)[0]))
#define U32(p) (big ? ((uint32_t) (p)[0] << 24 | (uint32_t) (p)[1] << 16 | (uint32_t) (p)[2] << 8 | (p)[3]) \
	: ((uint32_t) (p)[3] << 24 | (uint32_t) (p)[2] << 16 | (uint32_t) (p)[1] << 8 | (p)[0]))
		uint32_t ifd = U32(head + 4);
		uint8_t count[2];
		if (fseek(f, (long) ifd, SEEK_SET) == 0 && fread(count, 1, 2, f) == 2) {
			uint32_t entries = U16(count);
			for (uint32_t i = 0; i < entries && fread(entry, 1, sizeof(entry), f) == sizeof(entry); i++) {
				if (U16(entry) != 338)
					continue;
				// a SHORT array: the first value is in the entry when there are one or two, else at an offset
				uint32_t n = U32(entry + 4);
				uint8_t value[2];
				if (U16(entry + 2) != 3 || n == 0)
					break;
				if (n <= 2) {
					premultiplied = U16(entry + 8) != 2;
				} else if (fseek(f, (long) U32(entry + 8), SEEK_SET) == 0 && fread(value, 1, 2, f) == 2) {
					premultiplied = U16(value) != 2;
				}
				break;
			}
		}
#undef U16
#undef U32
	}
	fclose(f);
	return premultiplied;
}

// Draws the image of an image file into a graphics world of 32-bit pixels.
//
// QUIRK: a TIFF file with associated or unspecified alpha (ExtraSamples 1 or 0) keeps its colours multiplied by the
// alpha channel, as stored in the file. A pixel of such a file read into a 32-bit ARGB world made over caller memory
// (QTNewGWorldFromPtr) that is (78, 39, 20) with alpha 100 in the file holds the bytes 64 4e 27 14. Not documented.
// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2, mac-probes/rl1210-host5/qt4.c: TIFF files with
// ExtraSamples 0, 1 and 2). Test: quicktime_graphics_importer_tiff_associated_alpha.
//
// QUIRK: the pixels of the image replace those of the destination, and a pixel that is not opaque is stored as it is
// in the file: the colour channels are not multiplied by the alpha channel and the image is not blended over the
// previous content. A half-transparent blue pixel (0, 0, 255, alpha 128) of a file read into a 32-bit ARGB world made
// over caller memory (QTNewGWorldFromPtr) holds the bytes 80 00 00 ff, over any memory content. Not documented.
// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2, mac-probes/rl1205-host5/qt3.c: a Photoshop file
// with alpha and a PNG file). Test: quicktime_graphics_importer_straight_alpha.
static OSErr drawImageFile(const struct Source *src, GWorldPtr world, const Rect *dest)
{
	PixMapHandle pixmap = GetPortPixMap(world);
	if (!pixmap)
		return paramErr;
	CGImageRef image = copyImage(src);
	if (!image)
		return badImageDescription;
	Boolean premultiplied = tiffHasPremultipliedColors(src);
	Rect pixBounds;
	GetPixBounds(pixmap, &pixBounds);
	// The part of the destination that lies in the pixels
	Rect clip;
	clip.left = dest->left > pixBounds.left ? dest->left : pixBounds.left;
	clip.top = dest->top > pixBounds.top ? dest->top : pixBounds.top;
	clip.right = dest->right < pixBounds.right ? dest->right : pixBounds.right;
	clip.bottom = dest->bottom < pixBounds.bottom ? dest->bottom : pixBounds.bottom;
	if (clip.right <= clip.left || clip.bottom <= clip.top || dest->right <= dest->left || dest->bottom <= dest->top) {
		CGImageRelease(image);
		return noErr;
	}
	size_t width = (size_t) (clip.right - clip.left), height = (size_t) (clip.bottom - clip.top);
	// The image is drawn by Quartz into a bitmap of premultiplied pixels (bytes alpha, red, green, blue) that covers
	// the clipped destination; its colours are divided by the alpha channel afterwards, except those of a TIFF file
	// that holds premultiplied colours
	uint8_t *bits = calloc(height, width * 4);
	if (!bits) {
		CGImageRelease(image);
		return memFullErr;
	}
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(bits, width, height, 8, width * 4, space,
		kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Big);
	CGColorSpaceRelease(space);
	if (!context) {
		free(bits);
		CGImageRelease(image);
		return memFullErr;
	}
	// Quartz has its origin at the bottom left of the bitmap
	CGRect target = CGRectMake(dest->left - clip.left, clip.bottom - dest->bottom, dest->right - dest->left, dest->bottom - dest->top);
	CGContextSetInterpolationQuality(context, kCGInterpolationHigh);
	CGContextDrawImage(context, target, image);
	CGContextRelease(context);
	CGImageRelease(image);

	if (!LockPixels(pixmap)) {
		free(bits);
		return memFullErr;
	}
	uint8_t *base = (uint8_t *) GetPixBaseAddr(pixmap);
	long rowBytes = GetPixRowBytes(pixmap);
	OSErr err = base ? noErr : paramErr;
	// The worlds at the display depth hold the pixels as the bytes blue, green, red, alpha; the others alpha first
	Boolean bgra = (**pixmap).pixelFormat == (OSType) 'BGRA';
	for (size_t y = 0; base && y < height; y++) {
		const uint8_t *from = bits + y * width * 4;
		uint8_t *to = base + (clip.top - pixBounds.top + (long) y) * rowBytes + (long) (clip.left - pixBounds.left) * 4;
		for (size_t x = 0; x < width; x++, from += 4, to += 4) {
			uint32_t a = from[0];
			uint8_t straight[4] = { (uint8_t) a, 0, 0, 0 };
			for (int c = 1; c < 4; c++) {
				uint32_t v = premultiplied ? from[c] : a ? ((uint32_t) from[c] * 255 + a / 2) / a : 0;
				straight[c] = (uint8_t) (v > 255 ? 255 : v);
			}
			if (bgra) {
				to[0] = straight[3], to[1] = straight[2], to[2] = straight[1], to[3] = straight[0];
			} else {
				memcpy(to, straight, 4);
			}
		}
	}
	UnlockPixels(pixmap);
	free(bits);
	return err;
}

// A picture file: the picture, played by QuickDraw into the destination
static OSErr drawPictFile(const struct Source *src, size_t offset, GWorldPtr world, const Rect *dest)
{
	FILE *f = openSource(src);
	if (!f)
		return fnfErr;
	fseek(f, 0, SEEK_END);
	long size = ftell(f) - (long) offset;
	if (size < 12) {
		fclose(f);
		return badImageDescription;
	}
	Handle pic = NewHandle(size);
	if (!pic) {
		fclose(f);
		return memFullErr;
	}
	fseek(f, (long) offset, SEEK_SET);
	size_t got = fread(*pic, 1, (size_t) size, f);
	fclose(f);
	if ((long) got != size) {
		DisposeHandle(pic);
		return ioErr;
	}
	CGrafPtr savedPort;
	GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(world, NULL);
	DrawPicture((PicHandle) pic, dest);
	QDErr err = QDError();
	SetGWorld(savedPort, savedDevice);
	DisposeHandle(pic);
	return err;
}

// The graphics worlds of 32-bit pixels are drawn into directly; the others (16-bit and 8-bit gray) go through one
// of 32 bits that holds a copy of what is in the destination, which is copied back afterwards.
ComponentResult GraphicsImportDraw(ComponentInstance ci)
{
	struct Importer *importer = importerOf(ci);
	Rect dest;
	size_t pictOffset;
	if (!importer)
		return badComponentInstance;
	if (!importer->haveFile)
		return dataNoDataRef;
	CGrafPtr port = importer->havePort ? importer->port : NULL;
	if (!port) {
		GrafPtr current;
		GetPort(&current);
		port = current;
	}
	if (!port)
		return paramErr;
	OSErr err = destinationRect(importer, &dest);
	if (err != noErr)
		return err;
	OSType type = typeOfFile(&importer->source, &pictOffset);
	if (!type)
		return badImageDescription;

	PixMapHandle pixels = GetPortPixMap(port);
	short depth = pixels ? GetPixDepth(pixels) : 0;
	GWorldPtr target = port, temp = NULL;
	Rect bounds;
	GetPortBounds(port, &bounds);
	if (depth != 32) {
		// QuickDraw's copy converts between the pixel formats
		if (NewGWorld(&temp, 32, &bounds, NULL, NULL, 0) != noErr || !temp)
			return memFullErr;
		CopyBits(GetPortBitMapForCopyBits(port), GetPortBitMapForCopyBits(temp), &bounds, &bounds, 0, NULL);
		target = temp;
	}
	// QUIRK: a Photoshop file that is not in RGB mode (gray, CMYK, ...) does not draw: codecBadDataErr. Observed on
	// macOS 10.14.4 (tier 2, mac-probes/rl1204-host5/qt2.c, a one channel gray file). Test: quicktime_graphics_importer_data_refs.
	if (type == '8BPS') {
		uint8_t head[26];
		size_t got = 0;
		if (readFile(&importer->source, head, sizeof(head), &got) && got == sizeof(head) && ((head[24] << 8) | head[25]) != 3) {
			err = codecBadDataErr;
			goto done;
		}
	}
	err = type == 'PICT' ? drawPictFile(&importer->source, pictOffset, target, &dest) : drawImageFile(&importer->source, target, &dest);
done:
	if (temp) {
		if (err == noErr)
			CopyBits(GetPortBitMapForCopyBits(temp), GetPortBitMapForCopyBits(port), &bounds, &bounds, 0, NULL);
		DisposeGWorld(temp);
	}
	return err;
}

#endif
