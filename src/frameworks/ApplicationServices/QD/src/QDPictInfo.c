/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Picture Utilities (Pack15, 32-bit only as on macOS): what a picture or a pixel map is made of, its colors, comments, fonts
// and shapes. A picture is played into a scratch world and the playback (QDPictures.c) tells what it draws. The colors of
// a picture are those it draws with (the foreground and background of its shapes and text, and the pixels of its images).
// The color picking methods: popularMethod takes the most frequent colors, medianMethod and systemMethod cut the color space
// at medians. Custom pick methods are not supported. A palette or table that was asked for lists the colors most frequent
// first. Reference: Inside Macintosh: Advanced Color Imaging, chapter 4, "Picture Utilities".
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/MacMemory.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

enum { kMaxColorsRequested = 256, kAllVerbs = returnColorTable | returnPalette | recordComments | recordFontInfo | suppressBlackAndWhite };

struct colorCount {
	uint64_t key; // red, green and blue, 16 bits each, plus 1 (0: an empty slot)
	uint32_t count;
};

struct fontUse {
	short font;
	short style;
	SInt32 sizes[4];
	Str255 name;
};

struct QDPictStats {
	struct colorCount *colors; // open addressing, a power of two of slots
	size_t slots, used;
	SInt32 shapes[7];
	SInt32 textCount, commentCount;
	CommentSpec *comments;
	size_t commentKinds;
	struct fontUse *fonts;
	size_t fontCount;
	Fixed hRes, vRes;
	Rect sourceRect;
	short depth;
	Boolean haveSource, failed; // failed: out of memory
	short verb, colorsRequested, method;
	PictInfoID id;
	struct QDPictStats *next;
};

static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static struct QDPictStats *gInfos;
static PictInfoID gNextID = 1;

static size_t slotOf(uint64_t key, size_t slots)
{
	return (size_t) ((key * 0x9E3779B97F4A7C15ULL) >> 32) & (slots - 1);
}

static Boolean growColors(struct QDPictStats *s)
{
	size_t slots = s->slots ? s->slots * 2 : 256;
	struct colorCount *table = calloc(slots, sizeof(*table));
	if (!table)
		return false;
	for (size_t i = 0; i < s->slots; i++) {
		if (!s->colors[i].key)
			continue;
		size_t j = slotOf(s->colors[i].key, slots);
		while (table[j].key)
			j = (j + 1) & (slots - 1);
		table[j] = s->colors[i];
	}
	free(s->colors);
	s->colors = table;
	s->slots = slots;
	return true;
}

void QDPictStatsColor(struct QDPictStats *s, RGBColor c)
{
	if ((s->used + 1) * 2 > s->slots && !growColors(s)) {
		s->failed = true;
		return;
	}
	uint64_t key = (((uint64_t) c.red << 32) | ((uint64_t) c.green << 16) | c.blue) + 1;
	size_t i = slotOf(key, s->slots);
	while (s->colors[i].key && s->colors[i].key != key)
		i = (i + 1) & (s->slots - 1);
	if (!s->colors[i].key) {
		s->colors[i].key = key;
		s->used++;
	}
	s->colors[i].count++;
}

void QDPictStatsShape(struct QDPictStats *s, int kind)
{
	s->shapes[kind]++;
}

void QDPictStatsDepth(struct QDPictStats *s, short depth)
{
	if (depth > s->depth)
		s->depth = depth;
}

void QDPictStatsComment(struct QDPictStats *s, short kind)
{
	s->commentCount++;
	for (size_t i = 0; i < s->commentKinds; i++)
		if (s->comments[i].ID == kind) {
			s->comments[i].count++;
			return;
		}
	CommentSpec *grown = realloc(s->comments, (s->commentKinds + 1) * sizeof(*grown));
	if (!grown) {
		s->failed = true;
		return;
	}
	s->comments = grown;
	grown[s->commentKinds].count = 1;
	grown[s->commentKinds].ID = kind;
	s->commentKinds++;
}

static struct fontUse *fontOf(struct QDPictStats *s, short font)
{
	for (size_t i = 0; i < s->fontCount; i++)
		if (s->fonts[i].font == font)
			return &s->fonts[i];
	struct fontUse *grown = realloc(s->fonts, (s->fontCount + 1) * sizeof(*grown));
	if (!grown) {
		s->failed = true;
		return NULL;
	}
	s->fonts = grown;
	struct fontUse *f = &grown[s->fontCount++];
	memset(f, 0, sizeof(*f));
	f->font = font;
	return f;
}

void QDPictStatsText(struct QDPictStats *s, short font, Style face, short size)
{
	s->textCount++;
	struct fontUse *f = fontOf(s, font);
	if (!f)
		return;
	f->style |= face;
	// the set of sizes: bit 0 is size 1, the last bit stands for every size above 127; size 0 is the default of 12
	int bit = (size <= 0 ? 12 : size) - 1;
	if (bit > 127)
		bit = 127;
	f->sizes[bit / 32] |= (SInt32) (1u << (bit % 32));
}

void QDPictStatsFontName(struct QDPictStats *s, short font, const unsigned char *name)
{
	struct fontUse *f = fontOf(s, font);
	if (f)
		memcpy(f->name, name, (size_t) name[0] + 1);
}

void QDPictStatsHeader(struct QDPictStats *s, Fixed hRes, Fixed vRes, const Rect *source)
{
	s->hRes = hRes;
	s->vRes = vRes;
	s->sourceRect = *source;
	s->haveSource = true;
}

static void freeStats(struct QDPictStats *s)
{
	free(s->colors);
	free(s->comments);
	free(s->fonts);
	free(s);
}

static OSErr checkArguments(short verb, short colorsRequested, short method, short version)
{
	if (version != 0)
		return pictInfoVersionErr;
	if (verb & ~kAllVerbs)
		return pictInfoVerbErr;
	if ((verb & (returnColorTable | returnPalette)) && (colorsRequested < 1 || colorsRequested > kMaxColorsRequested))
		return colorsRequestedErr;
	if (method != systemMethod && method != popularMethod && method != medianMethod)
		return cantLoadPickMethodErr;
	return noErr;
}

static struct QDPictStats *newStats(short verb, short colorsRequested, short method)
{
	struct QDPictStats *s = calloc(1, sizeof(*s));
	if (s) {
		s->verb = verb;
		s->colorsRequested = colorsRequested;
		s->method = method;
		s->hRes = s->vRes = 72 << 16;
	}
	return s;
}

static OSErr addPicture(struct QDPictStats *s, PicHandle pic)
{
	if (!pic || !*pic)
		return paramErr;
	if (!s->haveSource) {
		s->sourceRect = (*pic)->picFrame;
		s->haveSource = true;
	}
	QDErr err = QDPictPlayForStats(pic, s);
	if (s->failed)
		return cNoMemErr;
	return err;
}

static OSErr addPixMap(struct QDPictStats *s, PixMapHandle pmh)
{
	if (!pmh || !*pmh)
		return paramErr;
	PixMap *pm = *pmh;
	const uint8_t *base = (const uint8_t *) GetPixBaseAddr(pmh);
	int width = pm->bounds.right - pm->bounds.left, height = pm->bounds.bottom - pm->bounds.top;
	size_t rowBytes = pm->rowBytes & 0x3FFF;
	int depth = pm->pixelSize;
	if (!base || width <= 0 || height <= 0 || rowBytes < ((size_t) width * depth + 7) / 8)
		return paramErr;
	if (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16 && depth != 32)
		return paramErr;
	CTabHandle table = depth <= 8 ? pm->pmTable : NULL;
	if (!s->haveSource) {
		s->sourceRect = pm->bounds;
		s->hRes = pm->hRes;
		s->vRes = pm->vRes;
		s->haveSource = true;
	}
	QDPictStatsShape(s, kQDPictPixMap);
	QDPictStatsDepth(s, (short) depth);
	for (int y = 0; y < height && !s->failed; y++) {
		const uint8_t *row = base + (size_t) y * rowBytes;
		for (int x = 0; x < width; x++) {
			RGBColor c = { 0, 0, 0 };
			if (depth <= 8) {
				unsigned per = 8 / depth, shift = (per - 1 - x % per) * depth;
				unsigned index = (row[x / per] >> shift) & ((1u << depth) - 1);
				if (table && *table && index <= (unsigned) (*table)->ctSize)
					c = (*table)->ctTable[index].rgb;
				else if (!index)
					c.red = c.green = c.blue = 0xFFFF;
			} else if (depth == 16) {
				const uint8_t *p = row + 2 * x;
				unsigned v = pm->pixelFormat == k16LE555PixelFormat ? p[1] << 8 | p[0] : p[0] << 8 | p[1];
				c.red = (unsigned short) (((v >> 10) & 31) * 0x0842);
				c.green = (unsigned short) (((v >> 5) & 31) * 0x0842);
				c.blue = (unsigned short) ((v & 31) * 0x0842);
			} else {
				const uint8_t *p = row + 4 * x;
				Boolean bgra = pm->pixelFormat == k32BGRAPixelFormat;
				c.red = (unsigned short) (p[bgra ? 2 : 1] * 0x101);
				c.green = (unsigned short) (p[bgra ? 1 : 2] * 0x101);
				c.blue = (unsigned short) (p[bgra ? 0 : 3] * 0x101);
			}
			QDPictStatsColor(s, c);
		}
	}
	return s->failed ? cNoMemErr : noErr;
}

struct weighted {
	RGBColor color;
	uint32_t count;
};

static unsigned component(const RGBColor *c, int axis)
{
	return axis == 0 ? c->red : (axis == 1 ? c->green : c->blue);
}

static __thread int gAxis;

static int byAxis(const void *a, const void *b)
{
	unsigned x = component(&((const struct weighted *) a)->color, gAxis), y = component(&((const struct weighted *) b)->color, gAxis);
	return x < y ? -1 : x > y;
}

static int byCount(const void *a, const void *b)
{
	const struct weighted *x = a, *y = b;
	if (x->count != y->count)
		return x->count > y->count ? -1 : 1;
	for (int axis = 0; axis < 3; axis++) {
		unsigned u = component(&x->color, axis), v = component(&y->color, axis);
		if (u != v)
			return u < v ? -1 : 1;
	}
	return 0;
}

// Median cut: the box with the widest range of a component is split at the median of the pixels until there are `want` boxes;
// each box gives the mean of its colors. Reorders all; want < n.
static void medianCut(struct weighted *all, size_t n, struct weighted *out, size_t want)
{
	struct { size_t first, count; } boxes[kMaxColorsRequested] = { { 0, n } };
	size_t boxCount = 1;
	while (boxCount < want) {
		size_t best = 0;
		int bestAxis = 0;
		unsigned bestRange = 0;
		for (size_t b = 0; b < boxCount; b++)
			for (int axis = 0; axis < 3; axis++) {
				unsigned lo = 0xFFFF, hi = 0;
				for (size_t i = boxes[b].first; i < boxes[b].first + boxes[b].count; i++) {
					unsigned v = component(&all[i].color, axis);
					if (v < lo) lo = v;
					if (v > hi) hi = v;
				}
				if (hi > lo && hi - lo > bestRange) {
					bestRange = hi - lo;
					best = b;
					bestAxis = axis;
				}
			}
		if (!bestRange)
			break;
		gAxis = bestAxis;
		qsort(all + boxes[best].first, boxes[best].count, sizeof(*all), byAxis);
		uint64_t total = 0, half = 0;
		for (size_t i = 0; i < boxes[best].count; i++)
			total += all[boxes[best].first + i].count;
		size_t split = 0;
		while (split < boxes[best].count - 1 && half * 2 < total)
			half += all[boxes[best].first + split++].count;
		boxes[boxCount].first = boxes[best].first + split;
		boxes[boxCount].count = boxes[best].count - split;
		boxes[best].count = split;
		boxCount++;
	}
	for (size_t b = 0; b < want; b++) {
		uint64_t sum[3] = { 0, 0, 0 }, total = 0;
		if (b < boxCount)
			for (size_t i = boxes[b].first; i < boxes[b].first + boxes[b].count; i++) {
				for (int axis = 0; axis < 3; axis++)
					sum[axis] += (uint64_t) component(&all[i].color, axis) * all[i].count;
				total += all[i].count;
			}
		out[b].count = (uint32_t) total;
		out[b].color.red = (unsigned short) (total ? sum[0] / total : 0);
		out[b].color.green = (unsigned short) (total ? sum[1] / total : 0);
		out[b].color.blue = (unsigned short) (total ? sum[2] / total : 0);
	}
}

// The colors to report: at most `requested`, most frequent first. Returns their number, or -1 when out of memory.
static int pickColors(const struct QDPictStats *s, short requested, struct weighted *out)
{
	struct weighted *all = malloc((s->used ? s->used : 1) * sizeof(*all));
	if (!all)
		return -1;
	size_t n = 0;
	for (size_t i = 0; i < s->slots; i++) {
		if (!s->colors[i].key)
			continue;
		uint64_t key = s->colors[i].key - 1;
		RGBColor c = { (unsigned short) (key >> 32), (unsigned short) (key >> 16), (unsigned short) key };
		if ((s->verb & suppressBlackAndWhite) && c.red == c.green && c.green == c.blue && (c.red == 0 || c.red == 0xFFFF))
			continue;
		all[n].color = c;
		all[n].count = s->colors[i].count;
		n++;
	}
	size_t want = n < (size_t) requested ? n : (size_t) requested;
	if (want == n || s->method == popularMethod) {
		qsort(all, n, sizeof(*all), byCount);
		memcpy(out, all, want * sizeof(*all));
	} else {
		medianCut(all, n, out, want);
		qsort(out, want, sizeof(*out), byCount);
		while (want && !out[want - 1].count)
			want--;
	}
	free(all);
	return (int) want;
}

static void disposeResults(PictInfo *info)
{
	if (info->theColorTable)
		_RecordDisposeMMHandle((Handle) info->theColorTable);
	if (info->thePalette)
		DisposePalette(info->thePalette);
	if (info->commentHandle)
		_RecordDisposeMMHandle((Handle) info->commentHandle);
	if (info->fontHandle)
		_RecordDisposeMMHandle((Handle) info->fontHandle);
	if (info->fontNamesHandle)
		_RecordDisposeMMHandle(info->fontNamesHandle);
}

// Fills the record; the handles in it belong to the caller.
static OSErr report(const struct QDPictStats *s, short colorsRequested, PictInfo *info)
{
	memset(info, 0, sizeof(*info));
	info->uniqueColors = (SInt32) s->used;
	info->hRes = s->hRes;
	info->vRes = s->vRes;
	info->depth = s->depth;
	info->sourceRect = s->sourceRect;
	info->textCount = s->textCount;
	info->lineCount = s->shapes[kQDPictLine];
	info->rectCount = s->shapes[kQDPictRect];
	info->rRectCount = s->shapes[kQDPictRRect];
	info->ovalCount = s->shapes[kQDPictOval];
	info->arcCount = s->shapes[kQDPictArc];
	info->bitMapCount = s->shapes[kQDPictBitMap];
	info->pixMapCount = s->shapes[kQDPictPixMap];
	info->commentCount = s->commentCount;

	if (s->verb & (returnColorTable | returnPalette)) {
		if (colorsRequested < 1 || colorsRequested > kMaxColorsRequested)
			return colorsRequestedErr;
		struct weighted picked[kMaxColorsRequested];
		int n = pickColors(s, colorsRequested, picked);
		if (n < 0)
			return cNoMemErr;
		if (n > 0) {
			CTabHandle table = (CTabHandle) _RecordNewMMHandle(offsetof(ColorTable, ctTable) + (size_t) n * sizeof(ColorSpec));
			if (!table)
				return cNoMemErr;
			(*table)->ctSeed = GetCTSeed();
			(*table)->ctSize = (short) (n - 1);
			for (int i = 0; i < n; i++) {
				(*table)->ctTable[i].value = (short) i;
				(*table)->ctTable[i].rgb = picked[i].color;
			}
			if (s->verb & returnPalette)
				info->thePalette = NewPalette((short) n, table, pmCourteous, 0);
			if (s->verb & returnColorTable)
				info->theColorTable = table;
			else
				_RecordDisposeMMHandle((Handle) table);
			if ((s->verb & returnPalette) && !info->thePalette)
				goto noMemory;
		}
	}

	if (s->verb & recordComments) {
		info->uniqueComments = (SInt32) s->commentKinds;
		if (s->commentKinds) {
			Handle h = _RecordNewMMHandle(s->commentKinds * sizeof(CommentSpec));
			if (!h)
				goto noMemory;
			memcpy(*h, s->comments, s->commentKinds * sizeof(CommentSpec));
			info->commentHandle = (CommentSpecHandle) h;
		}
	}

	if ((s->verb & recordFontInfo) && s->fontCount) {
		size_t nameBytes = 0;
		for (size_t i = 0; i < s->fontCount; i++)
			nameBytes += (size_t) s->fonts[i].name[0] + 1;
		Handle specs = _RecordNewMMHandle(s->fontCount * sizeof(FontSpec));
		Handle names = _RecordNewMMHandle(nameBytes);
		info->fontHandle = (FontSpecHandle) specs;
		info->fontNamesHandle = names;
		if (!specs || !names)
			goto noMemory;
		info->uniqueFonts = (SInt32) s->fontCount;
		size_t offset = 0;
		for (size_t i = 0; i < s->fontCount; i++) {
			const struct fontUse *f = &s->fonts[i];
			short system = 0;
			if (f->name[0])
				GetFNum(f->name, &system);
			FontSpec *spec = &((FontSpec *) *specs)[i];
			spec->pictFontID = f->font;
			// a font the system does not know keeps its number
			spec->sysFontID = system ? system : f->font;
			memcpy(spec->size, f->sizes, sizeof(spec->size));
			spec->style = f->style;
			spec->nameOffset = (SInt32) offset;
			memcpy(*names + offset, f->name, (size_t) f->name[0] + 1);
			offset += (size_t) f->name[0] + 1;
		}
	}
	return noErr;

noMemory:
	disposeResults(info);
	memset(info, 0, sizeof(*info));
	return cNoMemErr;
}

OSErr GetPictInfo(PicHandle thePictHandle, PictInfo *thePictInfo, short verb, short colorsRequested,
	short colorPickMethod, short version)
{
	OSErr err = checkArguments(verb, colorsRequested, colorPickMethod, version);
	if (err != noErr)
		return err;
	if (!thePictInfo)
		return paramErr;
	struct QDPictStats *s = newStats(verb, colorsRequested, colorPickMethod);
	if (!s)
		return cNoMemErr;
	err = addPicture(s, thePictHandle);
	if (err == noErr)
		err = report(s, colorsRequested, thePictInfo);
	freeStats(s);
	return err;
}

OSErr GetPixMapInfo(PixMapHandle thePixMapHandle, PictInfo *thePictInfo, short verb, short colorsRequested,
	short colorPickMethod, short version)
{
	// a pixel map has no comments or fonts
	OSErr err = checkArguments(verb, colorsRequested, colorPickMethod, version);
	if (err != noErr)
		return err;
	if (!thePictInfo)
		return paramErr;
	struct QDPictStats *s = newStats(verb, colorsRequested, colorPickMethod);
	if (!s)
		return cNoMemErr;
	err = addPixMap(s, thePixMapHandle);
	if (err == noErr)
		err = report(s, colorsRequested, thePictInfo);
	freeStats(s);
	return err;
}

OSErr NewPictInfo(PictInfoID *thePictInfoID, short verb, short colorsRequested, short colorPickMethod, short version)
{
	OSErr err = checkArguments(verb, colorsRequested, colorPickMethod, version);
	if (err != noErr)
		return err;
	if (!thePictInfoID)
		return paramErr;
	struct QDPictStats *s = newStats(verb, colorsRequested, colorPickMethod);
	if (!s)
		return cNoMemErr;
	pthread_mutex_lock(&gLock);
	s->id = gNextID++;
	s->next = gInfos;
	gInfos = s;
	*thePictInfoID = s->id;
	pthread_mutex_unlock(&gLock);
	return noErr;
}

// The accumulation of an ID. The calls on one ID are not to be made from two threads at once.
static struct QDPictStats *find(PictInfoID id)
{
	pthread_mutex_lock(&gLock);
	struct QDPictStats *s = gInfos;
	while (s && s->id != id)
		s = s->next;
	pthread_mutex_unlock(&gLock);
	return s;
}

OSErr RecordPictInfo(PictInfoID thePictInfoID, PicHandle thePictHandle)
{
	struct QDPictStats *s = find(thePictInfoID);
	return s ? addPicture(s, thePictHandle) : pictInfoIDErr;
}

OSErr RecordPixMapInfo(PictInfoID thePictInfoID, PixMapHandle thePixMapHandle)
{
	struct QDPictStats *s = find(thePictInfoID);
	return s ? addPixMap(s, thePixMapHandle) : pictInfoIDErr;
}

OSErr RetrievePictInfo(PictInfoID thePictInfoID, PictInfo *thePictInfo, short colorsRequested)
{
	struct QDPictStats *s = find(thePictInfoID);
	if (!s)
		return pictInfoIDErr;
	return thePictInfo ? report(s, colorsRequested, thePictInfo) : paramErr;
}

OSErr DisposePictInfo(PictInfoID thePictInfoID)
{
	pthread_mutex_lock(&gLock);
	struct QDPictStats **link = &gInfos;
	while (*link && (*link)->id != thePictInfoID)
		link = &(*link)->next;
	struct QDPictStats *s = *link;
	if (s)
		*link = s->next;
	pthread_mutex_unlock(&gLock);
	if (!s)
		return pictInfoIDErr;
	freeStats(s);
	return noErr;
}

InitPickMethodUPP NewInitPickMethodUPP(InitPickMethodProcPtr userRoutine)
{
	return userRoutine;
}

RecordColorsUPP NewRecordColorsUPP(RecordColorsProcPtr userRoutine)
{
	return userRoutine;
}

CalcColorTableUPP NewCalcColorTableUPP(CalcColorTableProcPtr userRoutine)
{
	return userRoutine;
}

DisposeColorPickMethodUPP NewDisposeColorPickMethodUPP(DisposeColorPickMethodProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeInitPickMethodUPP(InitPickMethodUPP userUPP) { }

void DisposeRecordColorsUPP(RecordColorsUPP userUPP) { }

void DisposeCalcColorTableUPP(CalcColorTableUPP userUPP) { }

void DisposeDisposeColorPickMethodUPP(DisposeColorPickMethodUPP userUPP) { }

OSErr InvokeInitPickMethodUPP(SInt16 colorsRequested, UInt32 *dataRef, SInt16 *colorBankType, InitPickMethodUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(colorsRequested, dataRef, colorBankType);
}

OSErr InvokeRecordColorsUPP(UInt32 dataRef, RGBColor *colorsArray, SInt32 colorCount, SInt32 *uniqueColors, RecordColorsUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(dataRef, colorsArray, colorCount, uniqueColors);
}

OSErr InvokeCalcColorTableUPP(UInt32 dataRef, SInt16 colorsRequested, void *colorBankPtr, CSpecArray resultPtr, CalcColorTableUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(dataRef, colorsRequested, colorBankPtr, resultPtr);
}

OSErr InvokeDisposeColorPickMethodUPP(UInt32 dataRef, DisposeColorPickMethodUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(dataRef);
}

#endif /* !__LP64__ */
