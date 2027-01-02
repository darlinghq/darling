/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh volume II, "The Printing Manager" (TPrint, TPrInfo, TPrStl, TPrXInfo, TPrJob, TPrPort and the routines of the
   trap _PrGlue); Inside Macintosh: Imaging With QuickDraw, "Printing"; Multiversal PrintMgr.yaml (MIT) for the trap word, the selectors and
   the signatures; Printing (Carbon) Reference for the PrintCore calls under it; Inside Macintosh: Imaging With QuickDraw, "Printing Manager"
   (PrGeneral, TPrDlg, PrDlgMain) and Macintosh Toolbox Essentials, "Dialog Manager", for the dialog calls. See classic_print.h. */
#include "classic_print.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "classic_be.h"
#include "classic_callback.h"
#include "classic_glue.h"
#include "classic_grafport.h"
#include "classic_image.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_zone.h"

/* The records of the books, in the guest's byte order */
enum {
	TPRINT_SIZE = 120, TP_VERSION = 0, TP_INFO = 2, TP_PAPER = 16, TP_STL = 24, TP_INFO_PT = 32, TP_XINFO = 46, TP_JOB = 62, TP_PRINTX = 82,
	/* TPrInfo: iDev, iVRes, iHRes, rPage */
	INFO_DEV = 0, INFO_VRES = 2, INFO_HRES = 4, INFO_PAGE = 6,
	/* TPrStl: wDev, iPageV, iPageH, bPort, feed */
	STL_DEV = 0, STL_PAGE_V = 2, STL_PAGE_H = 4,
	/* TPrJob: iFstPage, iLstPage, iCopies, bJDocLoop, fFromUsr, pIdleProc, pFileName, iFileVol, bFileVers, bJobX */
	JOB_FST = 0, JOB_LST = 2, JOB_COPIES = 4, JOB_LOOP = 6, JOB_FROM_USR = 7, JOB_FILE_NAME = 12,
	/* TPrPort: gPort (GrafPort), saveprocs (QDProcs), spare, fOurPtr, fOurBits */
	TPRPORT_SIZE = 178, PORT_OUR_PTR = 176, PORT_OUR_BITS = 177,
	BITMAP_SIZE = 14,
	/* TPrDlg: a DialogRecord (170 bytes: a WindowRecord, the item list handle at 156, ... aDefItem at 168), pFltrProc, pItemProc, hPrintUsr,
	   fDoIt, fDone, lUser1 to lUser4, iNumFst, iNumLst */
	TPRDLG_SIZE = 204, DLG_ITEMS = 156, DLG_DEF_ITEM = 168, DLG_FILTER = 170, DLG_ITEM_PROC = 174, DLG_HPRINT = 178, DLG_DO_IT = 182, DLG_DONE = 183,
	DLG_NUM_FIRST = 200, DLG_NUM_LAST = 202,
	/* TGnlData and the records that extend it: iOpCode, iError, lReserved, then TGetRslBlk (iRgType, xRslRg, yRslRg, iRslRecCnt and 27
	   TRslRec), TSetRslBlk (hPrint, iXRsl, iYRsl) or TGetRotnBlk (hPrint, fLandscape, bXtra) */
	GNL_OP = 0, GNL_ERROR = 2, GNL_RG_TYPE = 8, GNL_X_RANGE = 10, GNL_Y_RANGE = 14, GNL_REC_COUNT = 18, GNL_RECS = 20, GNL_REC_MAX = 27,
	GNL_HPRINT = 8, GNL_X_RSL = 12, GNL_Y_RSL = 14, GNL_LANDSCAPE = 12,
	OP_GET_RSL = 4, OP_SET_RSL = 5, OP_DRAFT_BITS = 6, OP_NO_DRAFT_BITS = 7, OP_GET_ROTN = 8,
	ERR_NO_SUCH_RSL = 1, ERR_OP_NOT_IMPL = 2,
	/* PrCtlCall: the control codes */
	CTL_BITS = 4, CTL_IO = 5, CTL_DEVICE = 7, PR_CONTROL_ERR = -17,
	/* the dialogs of PrStlInit and PrJobInit */
	KIND_STYLE = 0, KIND_JOB = 1, ITEM_OK = 1, ITEM_CANCEL = 2, ITEM_PORTRAIT = 4, ITEM_LANDSCAPE = 5, ITEM_SCALE = 7,
	ITEM_COPIES = 4, ITEM_FIRST = 6, ITEM_LAST = 8, DI_BUTTON = 4, DI_RADIO = 6, DI_STATIC = 8 + 128, DI_EDIT = 16,
	/* Mixed Mode procInfo of pascal routines: PDlgInit (a long for a long), PItemProc (a long and a word) */
	INIT_PROC_INFO = 0xF0, ITEM_PROC_INFO = 0x2C0, FILTER_PROC_INFO = 0xFD0,
	EV_KEY_DOWN_WHAT = 3, EV_AUTO_KEY_WHAT = 5, KEY_RETURN = 13, KEY_ENTER = 3
};

/* What the record's printX words (private to the driver, 38 bytes) hold: the orientation (0 portrait, 1 landscape) and the scale in
   percent. Evidence for their being the driver's: Inside Macintosh volume II, "TPrint": printX is reserved for the print driver. */
enum { X_ORIENTATION = 0, X_SCALE = 2 };

enum { PR_ERR_NONE = 0, PR_ERR_IO = -36, PR_ERR_MEM_FULL = -108, PR_ERR_NO_DRIVER = -192 };
enum { BJ_SPOOL_LOOP = 1, DEV_LASER = 3, PAGE_ALL = 9999, DPI = 72, RECORD_VERSION = 7 };

/* PMDestinationType is a UInt16 (PMDefinitions.h): the call stores two bytes */
#define PM_DESTINATION_FILE 2u
#define PM_PORTRAIT 1u
#define PM_LANDSCAPE 2u

struct pm_rect { double top, left, bottom, right; };
struct pm_margins { double top, left, bottom, right; };

#ifdef __LP64__
typedef double cgfloat;
#else
typedef float cgfloat;
#endif
struct cg_rect { cgfloat x, y, w, h; };

#ifdef CLASSIC_LATE_BIND
/* PrintCore's objects are pointers here (PMPrintSession, PMPageFormat, PMPrintSettings, PMPrinter, PMPaper, a CGContextRef, CFTypes) */
CLASSIC_LATE(int32_t, PMCreateSession, (void **session), (session))
CLASSIC_LATE(int32_t, PMRelease, (void *object), (object))
CLASSIC_LATE(int32_t, PMCreatePageFormat, (void **format), (format))
CLASSIC_LATE(int32_t, PMSessionDefaultPageFormat, (void *session, void *format), (session, format))
CLASSIC_LATE(int32_t, PMSessionValidatePageFormat, (void *session, void *format, uint8_t *changed), (session, format, changed))
CLASSIC_LATE(int32_t, PMSessionGetCurrentPrinter, (void *session, void **printer), (session, printer))
CLASSIC_LATE(int32_t, PMPrinterGetPaperList, (void *printer, void **list), (printer, list))
CLASSIC_LATE(int32_t, PMPaperGetWidth, (void *paper, double *width), (paper, width))
CLASSIC_LATE(int32_t, PMPaperGetHeight, (void *paper, double *height), (paper, height))
CLASSIC_LATE(int32_t, PMPaperCreateCustom, (void *printer, void *id, void *name, double width, double height, const struct pm_margins *margins,
	void **paper), (printer, id, name, width, height, margins, paper))
CLASSIC_LATE(int32_t, PMCreatePageFormatWithPMPaper, (void **format, void *paper), (format, paper))
CLASSIC_LATE(int32_t, PMGetPageFormatPaper, (void *format, void **paper), (format, paper))
CLASSIC_LATE(int32_t, PMGetOrientation, (void *format, uint16_t *orientation), (format, orientation))
CLASSIC_LATE(int32_t, PMSetOrientation, (void *format, uint16_t orientation, uint8_t lock), (format, orientation, lock))
CLASSIC_LATE(int32_t, PMGetScale, (void *format, double *scale), (format, scale))
CLASSIC_LATE(int32_t, PMSetScale, (void *format, double scale), (format, scale))
CLASSIC_LATE(int32_t, PMGetAdjustedPageRect, (void *format, struct pm_rect *rect), (format, rect))
CLASSIC_LATE(int32_t, PMGetAdjustedPaperRect, (void *format, struct pm_rect *rect), (format, rect))
CLASSIC_LATE(int32_t, PMCreatePrintSettings, (void **settings), (settings))
CLASSIC_LATE(int32_t, PMCopyPrintSettings, (void *source, void *destination), (source, destination))
CLASSIC_LATE(int32_t, PMSessionDefaultPrintSettings, (void *session, void *settings), (session, settings))
CLASSIC_LATE(int32_t, PMSessionValidatePrintSettings, (void *session, void *settings, uint8_t *changed), (session, settings, changed))
CLASSIC_LATE(int32_t, PMGetCopies, (void *settings, uint32_t *copies), (settings, copies))
CLASSIC_LATE(int32_t, PMSetCopies, (void *settings, uint32_t copies, uint8_t lock), (settings, copies, lock))
CLASSIC_LATE(int32_t, PMGetFirstPage, (void *settings, uint32_t *first), (settings, first))
CLASSIC_LATE(int32_t, PMSetFirstPage, (void *settings, uint32_t first, uint8_t lock), (settings, first, lock))
CLASSIC_LATE(int32_t, PMGetLastPage, (void *settings, uint32_t *last), (settings, last))
CLASSIC_LATE(int32_t, PMSetLastPage, (void *settings, uint32_t last, uint8_t lock), (settings, last, lock))
CLASSIC_LATE(int32_t, PMSessionGetDestinationType, (void *session, void *settings, uint16_t *type), (session, settings, type))
CLASSIC_LATE(int32_t, PMSessionSetDestination, (void *session, void *settings, uint16_t type, void *format, void *location),
	(session, settings, type, format, location))
CLASSIC_LATE(int32_t, PMSessionPageSetupDialog, (void *session, void *format, uint8_t *accepted), (session, format, accepted))
CLASSIC_LATE(int32_t, PMSessionPrintDialog, (void *session, void *settings, void *format, uint8_t *accepted), (session, settings, format, accepted))
CLASSIC_LATE(int32_t, PMSessionBeginCGDocumentNoDialog, (void *session, void *settings, void *format), (session, settings, format))
CLASSIC_LATE(int32_t, PMSessionEndDocumentNoDialog, (void *session), (session))
CLASSIC_LATE(int32_t, PMSessionBeginPageNoDialog, (void *session, void *format, const struct pm_rect *frame), (session, format, frame))
CLASSIC_LATE(int32_t, PMSessionEndPageNoDialog, (void *session), (session))
CLASSIC_LATE(int32_t, PMSessionGetCGGraphicsContext, (void *session, void **context), (session, context))
/* QuickDraw's PortSize on the current port: its rectangle keeps its top left and takes the size */
CLASSIC_LATE_VOID(PortSize, (int16_t width, int16_t height), (width, height))
/* and its visible and clip regions, which OpenPort made for the size of a screen */
CLASSIC_LATE_VOID(GetPort, (void **port), (port))
CLASSIC_LATE(void *, NewRgn, (void), ())
CLASSIC_LATE_VOID(RectRgn, (void *rgn, const int16_t *rect), (rgn, rect))
CLASSIC_LATE_VOID(SetPortVisibleRegion, (void *port, void *rgn), (port, rgn))
CLASSIC_LATE_VOID(DisposeRgn, (void *rgn), (rgn))
CLASSIC_LATE_VOID(ClipRect, (const int16_t *rect), (rect))
CLASSIC_LATE(void *, CFStringCreateWithCString, (void *allocator, const char *string, uint32_t encoding), (allocator, string, encoding))
CLASSIC_LATE(void *, CFURLCreateFromFileSystemRepresentation, (void *allocator, const uint8_t *path, long length, uint8_t is_directory),
	(allocator, path, length, is_directory))
CLASSIC_LATE(void, CFRelease, (void *object), (object))
CLASSIC_LATE(long, CFArrayGetCount, (void *array), (array))
CLASSIC_LATE(void *, CFArrayGetValueAtIndex, (void *array, long index), (array, index))
CLASSIC_LATE(void *, CGColorSpaceCreateDeviceGray, (void), ())
CLASSIC_LATE(void, CGColorSpaceRelease, (void *space), (space))
CLASSIC_LATE(void *, CGDataProviderCreateWithData, (void *info, const void *data, unsigned long size,
	void (*release)(void *info, const void *data, unsigned long size)), (info, data, size, release))
CLASSIC_LATE(void, CGDataProviderRelease, (void *provider), (provider))
CLASSIC_LATE(void *, CGImageCreate, (unsigned long width, unsigned long height, unsigned long bits_per_component, unsigned long bits_per_pixel,
	unsigned long bytes_per_row, void *space, uint32_t bitmap_info, void *provider, const cgfloat *decode, uint8_t interpolate, int32_t intent),
	(width, height, bits_per_component, bits_per_pixel, bytes_per_row, space, bitmap_info, provider, decode, interpolate, intent))
CLASSIC_LATE(void, CGImageRelease, (void *image), (image))
CLASSIC_LATE(void, CGContextSaveGState, (void *context), (context))
CLASSIC_LATE(void, CGContextRestoreGState, (void *context), (context))
CLASSIC_LATE(void, CGContextSetInterpolationQuality, (void *context, int32_t quality), (context, quality))
CLASSIC_LATE(void, CGContextDrawImage, (void *context, struct cg_rect rect, void *image), (context, rect, image))
CLASSIC_LATE(void *, NewHandle, (int32_t size), (size))
CLASSIC_LATE_VOID(DisposeHandle, (void *handle), (handle))
CLASSIC_LATE(void *, NewDialog, (void *storage, const void *bounds, const uint8_t *title, uint8_t visible, int16_t proc, void *behind,
	uint8_t go_away, int32_t ref_con, void *items), (storage, bounds, title, visible, proc, behind, go_away, ref_con, items))
CLASSIC_LATE_VOID(DisposeDialog, (void *dialog), (dialog))
CLASSIC_LATE_VOID(ModalDialog, (void *filter, int16_t *item), (filter, item))
CLASSIC_LATE_VOID(GetDialogItem, (void *dialog, int16_t item, int16_t *type, void **handle, void *box), (dialog, item, type, handle, box))
CLASSIC_LATE_VOID(GetDialogItemText, (void *handle, uint8_t *text), (handle, text))
CLASSIC_LATE_VOID(SetDialogItemText, (void *handle, const uint8_t *text), (handle, text))
CLASSIC_LATE(int16_t, GetControlValue, (void *control), (control))
CLASSIC_LATE_VOID(SetControlValue, (void *control, int16_t value), (control, value))
CLASSIC_LATE(int32_t, SetDialogDefaultItem, (void *dialog, int16_t item), (dialog, item))
CLASSIC_LATE(int32_t, SetDialogCancelItem, (void *dialog, int16_t item), (dialog, item))
CLASSIC_LATE(void *, GetDialogWindow, (void *dialog), (dialog))
CLASSIC_LATE_VOID(ShowWindow, (void *window), (window))
CLASSIC_LATE_VOID(SelectWindow, (void *window), (window))
#else
int32_t PMCreateSession(void **session);
int32_t PMRelease(void *object);
int32_t PMCreatePageFormat(void **format);
int32_t PMSessionDefaultPageFormat(void *session, void *format);
int32_t PMSessionValidatePageFormat(void *session, void *format, uint8_t *changed);
int32_t PMSessionGetCurrentPrinter(void *session, void **printer);
int32_t PMPrinterGetPaperList(void *printer, void **list);
int32_t PMPaperGetWidth(void *paper, double *width);
int32_t PMPaperGetHeight(void *paper, double *height);
int32_t PMPaperCreateCustom(void *printer, void *id, void *name, double width, double height, const struct pm_margins *margins, void **paper);
int32_t PMCreatePageFormatWithPMPaper(void **format, void *paper);
int32_t PMGetPageFormatPaper(void *format, void **paper);
int32_t PMGetOrientation(void *format, uint16_t *orientation);
int32_t PMSetOrientation(void *format, uint16_t orientation, uint8_t lock);
int32_t PMGetScale(void *format, double *scale);
int32_t PMSetScale(void *format, double scale);
int32_t PMGetAdjustedPageRect(void *format, struct pm_rect *rect);
int32_t PMGetAdjustedPaperRect(void *format, struct pm_rect *rect);
int32_t PMCreatePrintSettings(void **settings);
int32_t PMCopyPrintSettings(void *source, void *destination);
int32_t PMSessionDefaultPrintSettings(void *session, void *settings);
int32_t PMSessionValidatePrintSettings(void *session, void *settings, uint8_t *changed);
int32_t PMGetCopies(void *settings, uint32_t *copies);
int32_t PMSetCopies(void *settings, uint32_t copies, uint8_t lock);
int32_t PMGetFirstPage(void *settings, uint32_t *first);
int32_t PMSetFirstPage(void *settings, uint32_t first, uint8_t lock);
int32_t PMGetLastPage(void *settings, uint32_t *last);
int32_t PMSetLastPage(void *settings, uint32_t last, uint8_t lock);
int32_t PMSessionGetDestinationType(void *session, void *settings, uint16_t *type);
int32_t PMSessionSetDestination(void *session, void *settings, uint16_t type, void *format, void *location);
int32_t PMSessionPageSetupDialog(void *session, void *format, uint8_t *accepted);
int32_t PMSessionPrintDialog(void *session, void *settings, void *format, uint8_t *accepted);
int32_t PMSessionBeginCGDocumentNoDialog(void *session, void *settings, void *format);
int32_t PMSessionEndDocumentNoDialog(void *session);
int32_t PMSessionBeginPageNoDialog(void *session, void *format, const struct pm_rect *frame);
int32_t PMSessionEndPageNoDialog(void *session);
int32_t PMSessionGetCGGraphicsContext(void *session, void **context);
void PortSize(int16_t width, int16_t height);
void GetPort(void **port);
void *NewRgn(void);
void RectRgn(void *rgn, const int16_t *rect);
void SetPortVisibleRegion(void *port, void *rgn);
void DisposeRgn(void *rgn);
void ClipRect(const int16_t *rect);
void *CFStringCreateWithCString(void *allocator, const char *string, uint32_t encoding);
void *CFURLCreateFromFileSystemRepresentation(void *allocator, const uint8_t *path, long length, uint8_t is_directory);
void CFRelease(void *object);
long CFArrayGetCount(void *array);
void *CFArrayGetValueAtIndex(void *array, long index);
void *CGColorSpaceCreateDeviceGray(void);
void CGColorSpaceRelease(void *space);
void *CGDataProviderCreateWithData(void *info, const void *data, unsigned long size, void (*release)(void *info, const void *data, unsigned long size));
void CGDataProviderRelease(void *provider);
void *CGImageCreate(unsigned long width, unsigned long height, unsigned long bits_per_component, unsigned long bits_per_pixel,
	unsigned long bytes_per_row, void *space, uint32_t bitmap_info, void *provider, const cgfloat *decode, uint8_t interpolate, int32_t intent);
void CGImageRelease(void *image);
void CGContextSaveGState(void *context);
void CGContextRestoreGState(void *context);
void CGContextSetInterpolationQuality(void *context, int32_t quality);
void CGContextDrawImage(void *context, struct cg_rect rect, void *image);
void *NewHandle(int32_t size);
void DisposeHandle(void *handle);
void *NewDialog(void *storage, const void *bounds, const uint8_t *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away,
	int32_t ref_con, void *items);
void DisposeDialog(void *dialog);
void ModalDialog(void *filter, int16_t *item);
void GetDialogItem(void *dialog, int16_t item, int16_t *type, void **handle, void *box);
void GetDialogItemText(void *handle, uint8_t *text);
void SetDialogItemText(void *handle, const uint8_t *text);
int16_t GetControlValue(void *control);
void SetControlValue(void *control, int16_t value);
int32_t SetDialogDefaultItem(void *dialog, int16_t item);
int32_t SetDialogCancelItem(void *dialog, int16_t item);
void *GetDialogWindow(void *dialog);
void ShowWindow(void *window);
void SelectWindow(void *window);
#endif

/* The state of the Printing Manager of this process: what PrOpen made and what a document in progress needs */
static struct {
	uint8_t *low;
	void *session;
	void *settings;      /* the print settings the Job dialog accepted, which carry the destination */
	int opened;
	/* the document in progress */
	void *doc_format, *doc_settings;
	int in_doc, in_page;
	uint8_t *port;       /* the TPrPort */
	uint8_t *bitmap;     /* the BitMap record that the port draws into */
	uint8_t *pixels;
	uint16_t row_bytes;
	int16_t rect[4];     /* the page rectangle, top, left, bottom, right */
	double scale;        /* the format's scale, percent */
	double left_off, top_off, paper_h;  /* the page's place on the paper, in points of the unscaled paper */
	int port_owned, bits_owned;
	/* the TPrDlg of PrStlInit and PrJobInit (guest memory), and the 68K default procedures they point at */
	uint8_t *dlg[2];
	uint8_t *procs;
} st;

void classic_print_bind(uint8_t *lowmem)
{
	st.low = lowmem;
}

static void set_error(int16_t err)
{
	uint32_t at;
	struct classic_error e;

	if (st.low != NULL && classic_lowmem_address("PrintErr", 2, &at, &e) == CLASSIC_OK)
		classic_put16(st.low + at, (uint16_t)err);
}

static int16_t get_error(void)
{
	uint32_t at;
	struct classic_error e;

	return st.low != NULL && classic_lowmem_address("PrintErr", 2, &at, &e) == CLASSIC_OK ? (int16_t)classic_get16(st.low + at) : 0;
}

/* ---- guest memory */

static const struct classic_glue_env *guest_env(void)
{
	struct classic_mem *m = classic_mem_peek();

	return m != NULL ? m->env : NULL;
}

static uint32_t guest_address(const void *p)
{
	const struct classic_glue_env *env = guest_env();

	return env != NULL ? cg_guest(env, p) : (uint32_t)(uintptr_t)p;
}

static uint8_t *host_address(uint32_t guest)
{
	const struct classic_glue_env *env = guest_env();

	return env != NULL ? cg_ptr(env, guest) : (uint8_t *)(uintptr_t)guest;
}

/* A block that a 68K routine can reach (a 24-bit program reaches only the memory below 16 MiB: the classic heap's), else plain memory */
static void *guest_block(uint32_t size)
{
	struct classic_mem *m = classic_mem_peek();
	struct classic_carbon seam;

	if (m == NULL)
		return calloc(1, size);
	classic_mem_seam(m, &seam);
	return seam.new_ptr(seam.ctx, (int32_t)size, 1);
}

static void guest_free(void *p)
{
	struct classic_mem *m = classic_mem_peek();
	struct classic_carbon seam;

	if (p == NULL)
		return;
	if (m == NULL) {
		free(p);
		return;
	}
	classic_mem_seam(m, &seam);
	seam.dispose_ptr(seam.ctx, p);
}

/* The 120 bytes of a THPrint, or NULL for a NIL, wild or too small handle. In a 24-bit program's zone the heap says whether h is a handle
   (its master pointers carry flag bytes the program sets and clears); in a 32-bit program the handle is Carbon's and holds the block's address. */
static uint8_t *print_record(void *h)
{
	struct classic_mem *zone = classic_mem_peek();
	uint8_t *block;
	int32_t size;

	if (h == NULL || guest_address(h) < CLASSIC_GLUE_LOWMEM_SIZE)
		return NULL;
	if (zone != NULL && zone->zone != NULL) {
		uint32_t at;

		size = classic24_GetHandleSize(h);
		if (size < TPRINT_SIZE)
			return NULL;
		at = classic_zone_deref(zone->zone, cg_guest(zone->env, h));
		return at < CLASSIC_GLUE_LOWMEM_SIZE ? NULL : cg_host(zone->env, at);
	}
	block = *(uint8_t *const *)h;
	return guest_address(block) < CLASSIC_GLUE_LOWMEM_SIZE ? NULL : block;
}

/* ---- the session */

static int ensure_session(void)
{
	if (st.session != NULL)
		return 1;
	if (PMCreateSession(&st.session) != 0 || st.session == NULL) {
		st.session = NULL;
		return 0;
	}
	return 1;
}

static void put_rect(uint8_t *p, int16_t top, int16_t left, int16_t bottom, int16_t right)
{
	classic_put16(p, (uint16_t)top);
	classic_put16(p + 2, (uint16_t)left);
	classic_put16(p + 4, (uint16_t)bottom);
	classic_put16(p + 6, (uint16_t)right);
}

static int16_t round16(double v)
{
	return (int16_t)lround(v);
}

/* The record's page format: the paper of prStl's size (a paper of the printer when one has that size, else a custom one), the orientation
   and the scale of the record's private words, validated. NULL when PrintCore cannot make one. */
static void *format_from_record(const uint8_t *rec)
{
	void *format = NULL, *printer = NULL, *list = NULL, *chosen = NULL, *custom = NULL;
	double want_w = (int16_t)classic_get16(rec + TP_STL + STL_PAGE_H) * (double)DPI / 120.0;
	double want_h = (int16_t)classic_get16(rec + TP_STL + STL_PAGE_V) * (double)DPI / 120.0;
	uint16_t orientation = classic_get16(rec + TP_PRINTX + X_ORIENTATION) == 1 ? PM_LANDSCAPE : PM_PORTRAIT;
	uint16_t scale = classic_get16(rec + TP_PRINTX + X_SCALE);

	if (!ensure_session() || PMCreatePageFormat(&format) != 0 || format == NULL)
		return NULL;
	if (PMSessionDefaultPageFormat(st.session, format) != 0) {
		PMRelease(format);
		return NULL;
	}
	if (want_w >= DPI && want_h >= DPI && PMSessionGetCurrentPrinter(st.session, &printer) == 0 && printer != NULL) {
		long i, n;

		if (PMPrinterGetPaperList(printer, &list) == 0 && list != NULL) {
			for (i = 0, n = CFArrayGetCount(list); i < n && chosen == NULL; i++) {
				void *paper = CFArrayGetValueAtIndex(list, i);
				double w = 0, h = 0;

				if (PMPaperGetWidth(paper, &w) == 0 && PMPaperGetHeight(paper, &h) == 0 && fabs(w - want_w) < 1.5 && fabs(h - want_h) < 1.5)
					chosen = paper;
			}
		}
		if (chosen == NULL) {
			/* a size that no paper of the printer has: a custom paper with a quarter inch of unprintable area all round */
			const struct pm_margins margins = { 18, 18, 18, 18 };
			void *id = CFStringCreateWithCString(NULL, "classic-custom", 0x08000100u);
			void *name = CFStringCreateWithCString(NULL, "Custom", 0x08000100u);

			if (PMPaperCreateCustom(printer, id, name, want_w, want_h, &margins, &custom) == 0)
				chosen = custom;
			if (id != NULL)
				CFRelease(id);
			if (name != NULL)
				CFRelease(name);
		}
		if (chosen != NULL) {
			void *with_paper = NULL;

			if (PMCreatePageFormatWithPMPaper(&with_paper, chosen) == 0 && with_paper != NULL) {
				PMRelease(format);
				format = with_paper;
			}
		}
		if (custom != NULL)
			PMRelease(custom);
	}
	PMSetOrientation(format, orientation, 0);
	PMSetScale(format, scale >= 25 && scale <= 400 ? (double)scale : 100.0);
	PMSessionValidatePageFormat(st.session, format, NULL);
	return format;
}

/* Writes what the page format says into the record: the paper size, the rectangles at 72 dpi, the orientation and the scale */
static void record_from_format(uint8_t *rec, void *format)
{
	struct pm_rect page = { 0, 0, 0, 0 }, paper = { 0, 0, 0, 0 };
	void *p = NULL;
	double w = 612, h = 792, scale = 100;
	uint16_t orientation = PM_PORTRAIT;

	if (PMGetPageFormatPaper(format, &p) == 0 && p != NULL) {
		PMPaperGetWidth(p, &w);
		PMPaperGetHeight(p, &h);
	}
	PMGetOrientation(format, &orientation);
	PMGetScale(format, &scale);
	PMGetAdjustedPageRect(format, &page);
	PMGetAdjustedPaperRect(format, &paper);
	classic_put16(rec + TP_STL + STL_DEV, (uint16_t)(DEV_LASER << 8));
	classic_put16(rec + TP_STL + STL_PAGE_V, (uint16_t)round16(h * 120.0 / DPI));
	classic_put16(rec + TP_STL + STL_PAGE_H, (uint16_t)round16(w * 120.0 / DPI));
	classic_put16(rec + TP_INFO + INFO_DEV, (uint16_t)(DEV_LASER << 8));
	classic_put16(rec + TP_INFO + INFO_VRES, DPI);
	classic_put16(rec + TP_INFO + INFO_HRES, DPI);
	put_rect(rec + TP_INFO + INFO_PAGE, round16(page.top), round16(page.left), round16(page.bottom), round16(page.right));
	put_rect(rec + TP_PAPER, round16(paper.top), round16(paper.left), round16(paper.bottom), round16(paper.right));
	memcpy(rec + TP_INFO_PT, rec + TP_INFO, 14);
	classic_put16(rec + TP_PRINTX + X_ORIENTATION, orientation == PM_LANDSCAPE ? 1 : 0);
	classic_put16(rec + TP_PRINTX + X_SCALE, (uint16_t)round16(scale));
}

/* ---- the routines */

void classic_pr_Open(void)
{
	st.opened++;
	set_error(ensure_session() ? PR_ERR_NONE : PR_ERR_NO_DRIVER);
}

void classic_pr_Close(void)
{
	if (st.in_doc)
		classic_pr_CloseDoc(st.port);
	if (st.opened > 0)
		st.opened--;
	set_error(PR_ERR_NONE);
}

int16_t classic_pr_Error(void)
{
	return get_error();
}

void classic_pr_SetError(int16_t err)
{
	set_error(err);
}

void classic_pr_DrvrOpen(void)
{
	set_error(ensure_session() ? PR_ERR_NONE : PR_ERR_NO_DRIVER);
}

void classic_pr_DrvrClose(void)
{
	set_error(PR_ERR_NONE);
}

/* PrintDefault: the record of the default paper in portrait at 100 percent, one copy, every page, a draft loop. GUESS PR1 (the version, the
   device word and the job fields a driver sets are the books' ranges; the values are Darling's). */
void classic_pr_PrintDefault(void *hPrint)
{
	uint8_t *rec = print_record(hPrint);
	void *format;

	if (rec == NULL) {
		set_error(PR_ERR_MEM_FULL);
		return;
	}
	memset(rec, 0, TPRINT_SIZE);
	classic_put16(rec + TP_VERSION, RECORD_VERSION);
	classic_put16(rec + TP_JOB + JOB_FST, 1);
	classic_put16(rec + TP_JOB + JOB_LST, PAGE_ALL);
	classic_put16(rec + TP_JOB + JOB_COPIES, 1);
	classic_put16(rec + TP_PRINTX + X_SCALE, 100);
	format = format_from_record(rec);
	if (format == NULL) {
		set_error(PR_ERR_NO_DRIVER);
		return;
	}
	record_from_format(rec, format);
	PMRelease(format);
	set_error(PR_ERR_NONE);
}

/* PrValidate: brings the record to what the driver can print, TRUE when it changed it */
uint8_t classic_pr_Validate(void *hPrint)
{
	uint8_t *rec = print_record(hPrint);
	uint8_t before[TPRINT_SIZE];
	void *format;
	int16_t first, last, copies;

	if (rec == NULL) {
		set_error(PR_ERR_MEM_FULL);
		return 0;
	}
	/* A record of another printer driver, or one that was never filled in, gets the default values (Inside Macintosh: Imaging With
	   QuickDraw, "PrValidate"). Darling's driver knows its records by the version that PrintDefault writes. */
	if (classic_get16(rec + TP_VERSION) != RECORD_VERSION) {
		classic_pr_PrintDefault(hPrint);
		return 1;
	}
	memcpy(before, rec, TPRINT_SIZE);
	format = format_from_record(rec);
	if (format == NULL) {
		set_error(PR_ERR_NO_DRIVER);
		return 0;
	}
	record_from_format(rec, format);
	PMRelease(format);
	first = (int16_t)classic_get16(rec + TP_JOB + JOB_FST);
	last = (int16_t)classic_get16(rec + TP_JOB + JOB_LST);
	copies = (int16_t)classic_get16(rec + TP_JOB + JOB_COPIES);
	if (first < 1)
		first = 1;
	if (last < first || last > PAGE_ALL)
		last = PAGE_ALL;
	if (rec[TP_JOB + JOB_FROM_USR] > 1)
		rec[TP_JOB + JOB_FROM_USR] = 0;
	if (copies < 1)
		copies = 1;
	classic_put16(rec + TP_JOB + JOB_FST, (uint16_t)first);
	classic_put16(rec + TP_JOB + JOB_LST, (uint16_t)last);
	classic_put16(rec + TP_JOB + JOB_COPIES, (uint16_t)copies);
	set_error(PR_ERR_NONE);
	return memcmp(before, rec, TPRINT_SIZE) != 0;
}

uint8_t classic_pr_StlDialog(void *hPrint)
{
	uint8_t *rec = print_record(hPrint);
	uint8_t accepted = 0;
	void *format;

	if (rec == NULL) {
		set_error(PR_ERR_MEM_FULL);
		return 0;
	}
	format = format_from_record(rec);
	if (format == NULL) {
		set_error(PR_ERR_NO_DRIVER);
		return 0;
	}
	if (PMSessionPageSetupDialog(st.session, format, &accepted) == 0 && accepted)
		record_from_format(rec, format);
	else
		accepted = 0;
	PMRelease(format);
	set_error(PR_ERR_NONE);
	return accepted;
}

/* The print settings of a record's job: its copies and page range */
static void *settings_from_record(const uint8_t *rec)
{
	void *settings = NULL;
	uint16_t first = classic_get16(rec + TP_JOB + JOB_FST), last = classic_get16(rec + TP_JOB + JOB_LST);
	uint16_t copies = classic_get16(rec + TP_JOB + JOB_COPIES);

	if (!ensure_session() || PMCreatePrintSettings(&settings) != 0 || settings == NULL)
		return NULL;
	if (st.settings != NULL)
		PMCopyPrintSettings(st.settings, settings);
	else
		PMSessionDefaultPrintSettings(st.session, settings);
	/* a record that was not made by PrintDefault (one from a document) may hold anything in its job: only a sensible job is shown */
	PMSetCopies(settings, copies > 0 && copies <= 999 ? copies : 1u, 0);
	if (rec[TP_JOB + JOB_FROM_USR] == 1 && first >= 1 && first <= last && last <= PAGE_ALL) {
		PMSetFirstPage(settings, first, 0);
		PMSetLastPage(settings, last < PAGE_ALL ? last : (uint32_t)INT_MAX, 0);
	}
	return settings;
}

uint8_t classic_pr_JobDialog(void *hPrint)
{
	uint8_t *rec = print_record(hPrint);
	uint8_t accepted = 0;
	void *format, *settings;

	if (rec == NULL) {
		set_error(PR_ERR_MEM_FULL);
		return 0;
	}
	format = format_from_record(rec);
	settings = settings_from_record(rec);
	if (format == NULL || settings == NULL) {
		if (format != NULL)
			PMRelease(format);
		if (settings != NULL)
			PMRelease(settings);
		set_error(PR_ERR_NO_DRIVER);
		return 0;
	}
	if (PMSessionPrintDialog(st.session, settings, format, &accepted) == 0 && accepted) {
		uint32_t copies = 1, first = 1, last = INT_MAX;

		PMSessionValidatePrintSettings(st.session, settings, NULL);
		PMGetCopies(settings, &copies);
		PMGetFirstPage(settings, &first);
		PMGetLastPage(settings, &last);
		if (last > PAGE_ALL)
			last = PAGE_ALL;
		if (copies > 0x7FFF)
			copies = 0x7FFF;
		if (first < 1)
			first = 1;
		classic_put16(rec + TP_JOB + JOB_FST, (uint16_t)first);
		classic_put16(rec + TP_JOB + JOB_LST, (uint16_t)last);
		classic_put16(rec + TP_JOB + JOB_COPIES, (uint16_t)(copies > 0 ? copies : 1));
		rec[TP_JOB + JOB_FROM_USR] = first > 1 || last < PAGE_ALL;
		if (st.settings != NULL)
			PMRelease(st.settings);
		st.settings = settings;
		settings = NULL;
	} else {
		accepted = 0;
	}
	if (settings != NULL)
		PMRelease(settings);
	PMRelease(format);
	set_error(PR_ERR_NONE);
	return accepted;
}

/* PrJobMerge: the job of the source record (copies, page range, loop kind, idle procedure and file) goes into the destination, whose
   page setup stays */
void classic_pr_JobMerge(void *hSrc, void *hDst)
{
	uint8_t *src = print_record(hSrc), *dst = print_record(hDst);

	if (src == NULL || dst == NULL) {
		set_error(PR_ERR_MEM_FULL);
		return;
	}
	memcpy(dst + TP_JOB, src + TP_JOB, 20);
	set_error(PR_ERR_NONE);
}

/* ---- PrGeneral and the driver calls (there is no printer driver: the Printing Manager is this file) */

void classic_pr_General(void *data)
{
	uint8_t *p = data;
	uint8_t *rec;
	int16_t error = 0;

	if (p == NULL) {
		set_error(PR_ERR_MEM_FULL);
		return;
	}
	set_error(PR_ERR_NONE);
	switch ((int16_t)classic_get16(p + GNL_OP)) {
	case OP_GET_RSL:
		/* the one resolution the pages are imaged at; no range of variable resolutions (GUESS PM101) */
		classic_put16(p + GNL_RG_TYPE, 1);
		memset(p + GNL_X_RANGE, 0, 4);
		memset(p + GNL_Y_RANGE, 0, 4);
		classic_put16(p + GNL_REC_COUNT, 1);
		memset(p + GNL_RECS, 0, GNL_REC_MAX * 4);
		classic_put16(p + GNL_RECS, DPI);
		classic_put16(p + GNL_RECS + 2, DPI);
		break;
	case OP_SET_RSL:
		rec = print_record(host_address(classic_get32(p + GNL_HPRINT)));
		if (rec == NULL)
			set_error(PR_ERR_MEM_FULL);
		else if (classic_get16(p + GNL_X_RSL) == DPI && classic_get16(p + GNL_Y_RSL) == DPI) {
			classic_put16(rec + TP_INFO + INFO_VRES, DPI);
			classic_put16(rec + TP_INFO + INFO_HRES, DPI);
		} else
			error = ERR_NO_SUCH_RSL;
		break;
	case OP_DRAFT_BITS:
	case OP_NO_DRAFT_BITS:
		/* bit maps are imaged in every kind of job, so there is nothing to switch */
		break;
	case OP_GET_ROTN:
		rec = print_record(host_address(classic_get32(p + GNL_HPRINT)));
		if (rec == NULL) {
			set_error(PR_ERR_MEM_FULL);
		} else {
			p[GNL_LANDSCAPE] = classic_get16(rec + TP_PRINTX + X_ORIENTATION) == 1;
			p[GNL_LANDSCAPE + 1] = 0;
		}
		break;
	default:
		error = ERR_OP_NOT_IMPL;
		break;
	}
	classic_put16(p + GNL_ERROR, (uint16_t)error);
}

/* The version of the driver: the one the TPrint records carry (GUESS PM102) */
int16_t classic_pr_DrvrVers(void)
{
	set_error(PR_ERR_NONE);
	return 7;
}

/* There is no driver in the unit table, hence no device control entry (GUESS PM102) */
void *classic_pr_DrvrDCE(void)
{
	set_error(PR_ERR_NONE);
	return NULL;
}

/* Raw device control of a printer that is not there: a reset, a line feed or a page end has nothing to act on; output of bits or bytes
   cannot be printed, so it is refused (GUESS PM103) */
void classic_pr_CtlCall(int16_t which, int32_t param1, int32_t param2, int32_t param3)
{
	(void)param1;
	(void)param2;
	(void)param3;
	set_error(which == CTL_DEVICE ? PR_ERR_NONE : PR_CONTROL_ERR);
}

/* ---- the dialogs of PrStlInit, PrJobInit and PrDlgMain: dialogs of the Dialog Manager, so that a program can add items to them */

struct ditem { uint8_t type; int16_t top, left, bottom, right; const char *text; };

static const struct ditem style_items[] = {
	{ DI_BUTTON, 98, 240, 118, 320, "OK" }, { DI_BUTTON, 98, 150, 118, 230, "Cancel" },
	{ DI_STATIC, 12, 12, 28, 120, "Orientation:" }, { DI_RADIO, 12, 130, 30, 240, "Portrait" }, { DI_RADIO, 32, 130, 50, 240, "Landscape" },
	{ DI_STATIC, 60, 12, 76, 120, "Scale (%):" }, { DI_EDIT, 60, 130, 76, 180, "" },
};
static const struct ditem job_items[] = {
	{ DI_BUTTON, 98, 240, 118, 320, "Print" }, { DI_BUTTON, 98, 150, 118, 230, "Cancel" },
	{ DI_STATIC, 14, 12, 30, 110, "Copies:" }, { DI_EDIT, 14, 120, 30, 170, "" },
	{ DI_STATIC, 46, 12, 62, 110, "Pages from:" }, { DI_EDIT, 46, 120, 62, 170, "" },
	{ DI_STATIC, 46, 184, 62, 210, "to:" }, { DI_EDIT, 46, 220, 62, 270, "" },
};

/* A handle to the item list in the layout of a 'DITL' resource */
static void *item_list(const struct ditem *items, int n)
{
	int size = 2, i;
	uint8_t **handle, *raw;

	for (i = 0; i < n; i++)
		size += 14 + (((int)strlen(items[i].text) + 1) & ~1);
	handle = NewHandle(size);
	if (handle == NULL || *handle == NULL)
		return NULL;
	raw = *handle;
	classic_put16(raw, (uint16_t)(n - 1));
	raw += 2;
	for (i = 0; i < n; i++) {
		int len = (int)strlen(items[i].text), padded = (len + 1) & ~1;

		memset(raw, 0, 14 + (size_t)padded);
		put_rect(raw + 4, items[i].top, items[i].left, items[i].bottom, items[i].right);
		raw[12] = items[i].type;
		raw[13] = (uint8_t)len;  /* the text's own length; the pad byte is not part of it */
		memcpy(raw + 14, items[i].text, (size_t)len);
		raw += 14 + padded;
	}
	return handle;
}

static void *item_handle(void *dialog, int item)
{
	int16_t type = 0;
	void *handle = NULL;
	uint8_t box[8];

	GetDialogItem(dialog, (int16_t)item, &type, &handle, box);
	return handle;
}

static void set_number(void *dialog, int item, long value)
{
	void *h = item_handle(dialog, item);
	char digits[16];
	uint8_t text[17];
	int len = snprintf(digits, sizeof digits, "%ld", value);

	text[0] = (uint8_t)len;
	memcpy(text + 1, digits, (size_t)len);
	if (h != NULL)
		SetDialogItemText(h, text);
}

/* The number typed into an edit item, or fallback when there is none */
static long get_number(void *dialog, int item, long fallback, long low, long high)
{
	void *h = item_handle(dialog, item);
	uint8_t text[256] = { 0 };
	long value = 0;
	int i, digits = 0;

	if (h != NULL)
		GetDialogItemText(h, text);
	for (i = 1; i <= text[0]; i++) {
		if (text[i] >= '0' && text[i] <= '9') {
			value = value * 10 + (text[i] - '0');
			digits++;
			if (value > high)
				value = high;
		} else if (text[i] != ' ') {
			return fallback;
		}
	}
	if (digits == 0)
		return fallback;
	return value < low ? low : value;
}

static void set_radios(void *dialog, int landscape)
{
	void *portrait = item_handle(dialog, ITEM_PORTRAIT), *turned = item_handle(dialog, ITEM_LANDSCAPE);

	if (portrait != NULL)
		SetControlValue(portrait, (int16_t)!landscape);
	if (turned != NULL)
		SetControlValue(turned, (int16_t)landscape);
}

/* The 68K default procedures that a TPrDlg starts with, so that a program can save them and call them from its own:
   the item procedure (PROCEDURE (theDialog, itemNo)) sets fDone, and fDoIt for item 1, on items 1 and 2;
   the filter (FUNCTION (theDialog, VAR theEvent, VAR itemHit): Boolean) answers FALSE. */
static const uint8_t default_item_code[] = {
	0x30, 0x2F, 0x00, 0x04,             /* MOVE.W 4(SP),D0 */
	0x20, 0x6F, 0x00, 0x06,             /* MOVEA.L 6(SP),A0 */
	0x0C, 0x40, 0x00, ITEM_OK,          /* CMPI.W #1,D0 */
	0x66, 0x06,                         /* BNE.S */
	0x31, 0x7C, 0x01, 0x01, 0x00, DLG_DO_IT,   /* MOVE.W #$0101,fDoIt(A0): fDoIt and fDone */
	0x0C, 0x40, 0x00, ITEM_CANCEL,      /* CMPI.W #2,D0 */
	0x66, 0x06,                         /* BNE.S */
	0x31, 0x7C, 0x00, 0x01, 0x00, DLG_DO_IT,   /* MOVE.W #$0001,fDoIt(A0) */
	0x20, 0x5F,                         /* MOVEA.L (SP)+,A0 */
	0x5C, 0x8F,                         /* ADDQ.L #6,SP */
	0x4E, 0xD0                          /* JMP (A0) */
};
static const uint8_t default_filter_code[] = {
	0x42, 0x2F, 0x00, 0x10,             /* CLR.B 16(SP) */
	0x20, 0x5F,                         /* MOVEA.L (SP)+,A0 */
	0x4F, 0xEF, 0x00, 0x0C,             /* LEA 12(SP),SP */
	0x4E, 0xD0                          /* JMP (A0) */
};

static int default_procs(void)
{
	if (st.procs != NULL)
		return 1;
	st.procs = guest_block(sizeof default_item_code + sizeof default_filter_code);
	if (st.procs == NULL)
		return 0;
	memcpy(st.procs, default_item_code, sizeof default_item_code);
	memcpy(st.procs + sizeof default_item_code, default_filter_code, sizeof default_filter_code);
	return 1;
}

static void end_dialog(int kind)
{
	uint8_t *block = st.dlg[kind];
	void *dialog;

	if (block == NULL)
		return;
	dialog = classic_alias_window(block);
	if (dialog != NULL) {
		classic_alias_remove(dialog);
		DisposeDialog(dialog);
	}
	guest_free(block);
	st.dlg[kind] = NULL;
}

/* Makes the dialog, hidden, and its TPrDlg: the program gets the TPrDlg as the DialogPtr (classic_alias_add maps it to the dialog) */
static void *dialog_init(void *hPrint, int kind)
{
	const struct ditem *items = kind == KIND_JOB ? job_items : style_items;
	int n = kind == KIND_JOB ? (int)(sizeof job_items / sizeof *job_items) : (int)(sizeof style_items / sizeof *style_items);
	uint8_t *rec = print_record(hPrint), *block;
	uint8_t bounds[8], title[1] = { 0 };
	void *list, *dialog;

	if (rec == NULL) {
		set_error(PR_ERR_MEM_FULL);
		return NULL;
	}
	end_dialog(kind);
	list = default_procs() ? item_list(items, n) : NULL;
	block = list != NULL ? guest_block(TPRDLG_SIZE) : NULL;
	if (block == NULL) {
		if (list != NULL)
			DisposeHandle(list);
		set_error(PR_ERR_MEM_FULL);
		return NULL;
	}
	put_rect(bounds, 90, 100, 220, 430);
	dialog = NewDialog(NULL, bounds, title, 0, 1, (void *)(intptr_t)-1, 0, 0, list);
	if (dialog == NULL || classic_alias_add(block, dialog) == NULL) {
		if (dialog != NULL)
			DisposeDialog(dialog);
		else
			DisposeHandle(list);
		guest_free(block);
		set_error(PR_ERR_MEM_FULL);
		return NULL;
	}
	st.dlg[kind] = block;
	memset(block + DLG_ITEMS, 0, TPRDLG_SIZE - DLG_ITEMS);
	classic_put32(block + DLG_ITEMS, guest_address(list));
	classic_put16(block + DLG_DEF_ITEM, ITEM_OK);
	classic_put32(block + DLG_FILTER, guest_address(st.procs + sizeof default_item_code));
	classic_put32(block + DLG_ITEM_PROC, guest_address(st.procs));
	classic_put32(block + DLG_HPRINT, guest_address(hPrint));
	classic_put16(block + DLG_NUM_FIRST, classic_get16(rec + TP_JOB + JOB_FST));
	classic_put16(block + DLG_NUM_LAST, classic_get16(rec + TP_JOB + JOB_LST));
	SetDialogDefaultItem(dialog, ITEM_OK);
	SetDialogCancelItem(dialog, ITEM_CANCEL);
	if (kind == KIND_JOB) {
		int16_t first = (int16_t)classic_get16(rec + TP_JOB + JOB_FST), last = (int16_t)classic_get16(rec + TP_JOB + JOB_LST);
		int16_t copies = (int16_t)classic_get16(rec + TP_JOB + JOB_COPIES);

		set_number(dialog, ITEM_COPIES, copies > 0 ? copies : 1);
		if (rec[TP_JOB + JOB_FROM_USR] == 1 && first >= 1 && first <= last && last <= PAGE_ALL) {
			set_number(dialog, ITEM_FIRST, first);
			set_number(dialog, ITEM_LAST, last);
		}
	} else {
		uint16_t scale = classic_get16(rec + TP_PRINTX + X_SCALE);

		set_radios(dialog, classic_get16(rec + TP_PRINTX + X_ORIENTATION) == 1);
		set_number(dialog, ITEM_SCALE, scale >= 25 && scale <= 400 ? scale : 100);
	}
	set_error(PR_ERR_NONE);
	return block;
}

void *classic_pr_StlInit(void *hPrint)
{
	return dialog_init(hPrint, KIND_STYLE);
}

void *classic_pr_JobInit(void *hPrint)
{
	return dialog_init(hPrint, KIND_JOB);
}

/* Writes what the dialog's items say into the record */
static void record_from_dialog(void *dialog, void *hPrint, int kind)
{
	uint8_t *rec = print_record(hPrint);
	void *format;

	if (rec == NULL)
		return;
	if (kind == KIND_JOB) {
		long copies = get_number(dialog, ITEM_COPIES, 1, 1, 999);
		long first = get_number(dialog, ITEM_FIRST, 1, 1, PAGE_ALL), last = get_number(dialog, ITEM_LAST, PAGE_ALL, 1, PAGE_ALL);

		if (last < first)
			last = first;
		classic_put16(rec + TP_JOB + JOB_COPIES, (uint16_t)copies);
		classic_put16(rec + TP_JOB + JOB_FST, (uint16_t)first);
		classic_put16(rec + TP_JOB + JOB_LST, (uint16_t)last);
		rec[TP_JOB + JOB_FROM_USR] = first > 1 || last < PAGE_ALL;
	} else {
		void *turned = item_handle(dialog, ITEM_LANDSCAPE);

		classic_put16(rec + TP_PRINTX + X_ORIENTATION, turned != NULL && GetControlValue(turned) != 0);
		classic_put16(rec + TP_PRINTX + X_SCALE, (uint16_t)get_number(dialog, ITEM_SCALE, 100, 25, 400));
		format = format_from_record(rec);
		if (format != NULL) {
			record_from_format(rec, format);
			PMRelease(format);
		}
	}
}

/* The filter of the program's own, in pFltrProc */
static uint32_t dialog_filter;
static uint8_t *filter_block;

static uint8_t run_filter(void *dialog, void *event, int16_t *item)
{
	const struct classic_glue_env *env = guest_env();
	uint8_t hit[2];
	uint32_t args[3], result = 0;
	struct classic_cb_buf bufs[2] = { { 1, event, 16, 0 }, { 2, hit, 2, 0 } };
	uint8_t *ev = event;
	int what;

	(void)dialog;
	classic_put16(hit, (uint16_t)*item);
	args[0] = guest_address(filter_block);
	args[1] = guest_address(event);
	args[2] = guest_address(hit);
	if (env->call68k(env->call_ctx, dialog_filter, FILTER_PROC_INFO, args, bufs, 2, &result) == NULL && (result & 0xFF) != 0) {
		*item = (int16_t)classic_get16(hit);
		return 1;
	}
	/* what the default filter does for a program that calls it: Return and Enter press the default button */
	what = (int16_t)classic_get16(ev);
	if ((what == EV_KEY_DOWN_WHAT || what == EV_AUTO_KEY_WHAT) && (ev[5] == KEY_RETURN || ev[5] == KEY_ENTER)) {
		*item = ITEM_OK;
		return 1;
	}
	return 0;
}

/* PrDlgMain: pDlgInit (PrStlInit, PrJobInit or a function of the program that calls one of them and adds items) makes the dialog, which is
   run until fDone; the program's pFltrProc and pItemProc are called on the way. TRUE when the user confirmed. */
uint8_t classic_pr_DlgMain(void *hPrint, uint32_t init)
{
	const struct classic_glue_env *env = guest_env();
	uint32_t args[2], result = 0, stub_item, stub_filter;
	uint8_t *block;
	void *dialog;
	int kind, accepted;

	if (print_record(hPrint) == NULL) {
		set_error(PR_ERR_MEM_FULL);
		return 0;
	}
	args[0] = guest_address(hPrint);
	if (env == NULL || env->call68k == NULL || init == 0
		|| env->call68k(env->call_ctx, init, INIT_PROC_INFO, args, NULL, 0, &result) != NULL || result == 0) {
		set_error(PR_ERR_IO);
		return 0;
	}
	/* the block is the storage of the dialogs window, which cg_ptr would turn into Darlings window: compare 68k addresses */
	if (env->addr_mask)
		result &= env->addr_mask;
	kind = result == guest_address(st.dlg[KIND_JOB]) ? KIND_JOB : KIND_STYLE;
	block = result == guest_address(st.dlg[kind]) ? st.dlg[kind] : NULL;
	dialog = block != NULL ? classic_alias_window(block) : NULL;
	if (dialog == NULL) {
		set_error(PR_ERR_IO);
		return 0;
	}
	stub_item = guest_address(st.procs);
	stub_filter = guest_address(st.procs + sizeof default_item_code);
	block[DLG_DO_IT] = block[DLG_DONE] = 0;
	ShowWindow(GetDialogWindow(dialog));
	SelectWindow(GetDialogWindow(dialog));
	while (!block[DLG_DONE]) {
		uint32_t proc = classic_get32(block + DLG_ITEM_PROC), filter = classic_get32(block + DLG_FILTER);
		int16_t item = 0;

		dialog_filter = filter;
		filter_block = block;
		ModalDialog(filter != 0 && filter != stub_filter ? (void *)(uintptr_t)run_filter : NULL, &item);
		if (kind == KIND_STYLE && (item == ITEM_PORTRAIT || item == ITEM_LANDSCAPE))
			set_radios(dialog, item == ITEM_LANDSCAPE);
		/* the record is written before the program's item procedure sees OK, so that what it then puts in the record stays */
		if (item == ITEM_OK)
			record_from_dialog(dialog, hPrint, kind);
		if (proc == 0 || proc == stub_item) {
			if (item == ITEM_OK || item == ITEM_CANCEL) {
				block[DLG_DO_IT] = item == ITEM_OK;
				block[DLG_DONE] = 1;
			}
		} else {
			args[0] = guest_address(block);
			args[1] = (uint16_t)item;
			if (env->call68k(env->call_ctx, proc, ITEM_PROC_INFO, args, NULL, 0, &result) != NULL) {
				block[DLG_DO_IT] = 0;
				block[DLG_DONE] = 1;
			}
		}
	}
	accepted = block[DLG_DO_IT] != 0;
	if (accepted && kind == KIND_JOB) {
		void *settings = settings_from_record(print_record(hPrint));

		if (settings != NULL) {
			if (st.settings != NULL)
				PMRelease(st.settings);
			st.settings = settings;
		}
	}
	end_dialog(kind);
	set_error(PR_ERR_NONE);
	return (uint8_t)accepted;
}

/* ---- documents and pages */

static void end_doc_objects(void)
{
	if (st.doc_format != NULL)
		PMRelease(st.doc_format);
	if (st.doc_settings != NULL)
		PMRelease(st.doc_settings);
	st.doc_format = st.doc_settings = NULL;
}

/* The place where the document goes when the Job dialog did not choose one: the job's file name (prJob.pFileName, a Pascal string, in the
   program's default directory) or a file of the temporary directory */
static void *destination_url(const uint8_t *rec)
{
	char path[1100];
	const uint8_t *name = NULL;
	uint32_t at = classic_get32(rec + TP_JOB + JOB_FILE_NAME);
	static unsigned sequence;

	if (at != 0 && rec[TP_JOB + JOB_LOOP] == BJ_SPOOL_LOOP)
		name = host_address(at);
	if (name != NULL && name[0] != 0)
		snprintf(path, sizeof path, "%.*s", name[0], (const char *)name + 1);
	else {
		const char *tmp = getenv("TMPDIR");

		snprintf(path, sizeof path, "%s/Print Job %ld-%u.pdf", tmp != NULL && tmp[0] != 0 ? tmp : "/tmp", (long)getpid(), ++sequence);
	}
	return CFURLCreateFromFileSystemRepresentation(NULL, (const uint8_t *)path, (long)strlen(path), 0);
}

void *classic_pr_OpenDoc(void *hPrint, void *port, void *io_buf)
{
	uint8_t *rec = print_record(hPrint);
	struct pm_rect page = { 0, 0, 0, 0 }, paper = { 0, 0, 0, 0 };
	uint8_t *bits;
	uint16_t type = 0;
	int32_t status;
	uint32_t width, height;
	void *url, *fmt, *p = NULL;
	double w = 612, h = 792;

	(void)io_buf;
	if (rec == NULL) {
		set_error(PR_ERR_MEM_FULL);
		return NULL;
	}
	if (st.in_doc) {
		set_error(PR_ERR_IO);
		return NULL;
	}
	st.doc_format = format_from_record(rec);
	if (st.doc_format == NULL) {
		set_error(PR_ERR_NO_DRIVER);
		return NULL;
	}
	if (PMCreatePrintSettings(&st.doc_settings) != 0 || st.doc_settings == NULL) {
		end_doc_objects();
		set_error(PR_ERR_MEM_FULL);
		return NULL;
	}
	if (st.settings != NULL)
		PMCopyPrintSettings(st.settings, st.doc_settings);
	else
		PMSessionDefaultPrintSettings(st.session, st.doc_settings);
	/* the document is a PDF file: the Job dialog's destination when that is a file, else the file prJob.pFileName names (a job that is a spool
	   loop names its spool file there), else a file of the temporary directory (GUESS PR2: a Printing Manager that has no printer to send to) */
	if (PMSessionGetDestinationType(st.session, st.doc_settings, &type) != 0 || type != PM_DESTINATION_FILE) {
		url = destination_url(rec);
		fmt = CFStringCreateWithCString(NULL, "application/pdf", 0x08000100u);
		status = url != NULL && fmt != NULL ? PMSessionSetDestination(st.session, st.doc_settings, PM_DESTINATION_FILE, fmt, url) : -1;
		if (url != NULL)
			CFRelease(url);
		if (fmt != NULL)
			CFRelease(fmt);
		if (status != 0) {
			end_doc_objects();
			set_error(PR_ERR_IO);
			return NULL;
		}
	}
	if (PMSessionBeginCGDocumentNoDialog(st.session, st.doc_settings, st.doc_format) != 0) {
		end_doc_objects();
		set_error(PR_ERR_IO);
		return NULL;
	}
	PMGetAdjustedPageRect(st.doc_format, &page);
	PMGetAdjustedPaperRect(st.doc_format, &paper);
	PMGetScale(st.doc_format, &st.scale);
	if (PMGetPageFormatPaper(st.doc_format, &p) == 0 && p != NULL) {
		uint16_t orientation = PM_PORTRAIT;

		PMPaperGetWidth(p, &w);
		PMPaperGetHeight(p, &h);
		PMGetOrientation(st.doc_format, &orientation);
		st.paper_h = orientation == PM_LANDSCAPE ? w : h;
	} else {
		st.paper_h = h;
	}
	st.left_off = -paper.left * st.scale / 100.0;
	st.top_off = -paper.top * st.scale / 100.0;
	st.rect[0] = round16(page.top);
	st.rect[1] = round16(page.left);
	st.rect[2] = round16(page.bottom);
	st.rect[3] = round16(page.right);
	width = (uint32_t)(st.rect[3] - st.rect[1]);
	height = (uint32_t)(st.rect[2] - st.rect[0]);
	st.row_bytes = (uint16_t)(((width + 15u) / 16u) * 2u);
	if (width == 0 || height == 0 || width > 8000 || height > 8000) {
		PMSessionEndDocumentNoDialog(st.session);
		end_doc_objects();
		set_error(PR_ERR_IO);
		return NULL;
	}
	bits = guest_block((uint32_t)st.row_bytes * height);
	st.bitmap = guest_block(BITMAP_SIZE);
	st.port_owned = port == NULL;
	st.port = port != NULL ? port : guest_block(TPRPORT_SIZE);
	if (bits == NULL || st.bitmap == NULL || st.port == NULL) {
		if (bits != NULL)
			guest_free(bits);
		if (st.bitmap != NULL)
			guest_free(st.bitmap);
		if (st.port != NULL && st.port_owned)
			guest_free(st.port);
		st.bitmap = st.port = NULL;
		PMSessionEndDocumentNoDialog(st.session);
		end_doc_objects();
		set_error(PR_ERR_MEM_FULL);
		return NULL;
	}
	st.pixels = bits;
	classic_put32(st.bitmap, guest_address(bits));
	classic_put16(st.bitmap + 4, st.row_bytes);
	put_rect(st.bitmap + 6, st.rect[0], st.rect[1], st.rect[2], st.rect[3]);
	/* the port is a GrafPort of the classic QuickDraw over the page image, current as the document starts */
	classic_OpenPort(st.port);
	classic_SetPort(st.port);
	classic_SetPortBits(st.bitmap);
	PortSize((int16_t)width, (int16_t)height);
	{
		void *carbon_port = NULL, *rgn = NewRgn();

		GetPort(&carbon_port);
		if (rgn != NULL) {
			RectRgn(rgn, st.rect);
			SetPortVisibleRegion(carbon_port, rgn);
			DisposeRgn(rgn);
		}
		ClipRect(st.rect);
	}
	st.port[PORT_OUR_PTR] = st.port_owned;
	st.port[PORT_OUR_BITS] = 1;
	st.in_doc = 1;
	st.in_page = 0;
	set_error(PR_ERR_NONE);
	return st.port;
}

void classic_pr_OpenPage(void *port, void *page_frame)
{
	if (!st.in_doc || port != st.port || st.in_page) {
		set_error(PR_ERR_IO);
		return;
	}
	/* a frame to scale the page into is not taken: the page is imaged on the page rectangle */
	(void)page_frame;
	if (PMSessionBeginPageNoDialog(st.session, NULL, NULL) != 0) {
		set_error(PR_ERR_IO);
		return;
	}
	memset(st.pixels, 0, (size_t)st.row_bytes * (size_t)(st.rect[2] - st.rect[0]));
	st.in_page = 1;
	set_error(PR_ERR_NONE);
}

static void release_pixels(void *info, const void *data, unsigned long size)
{
	(void)info;
	(void)size;
	free((void *)data);
}

/* The page image as a gray image of the page rectangle (a 1 bit is black), drawn at the page's place on the paper without smoothing */
static int draw_image(void)
{
	unsigned long width = (unsigned long)(st.rect[3] - st.rect[1]), height = (unsigned long)(st.rect[2] - st.rect[0]), x, y;
	uint8_t *gray = malloc(width * height);
	void *context = NULL, *space, *provider, *image;
	struct cg_rect dest;

	if (gray == NULL)
		return 0;
	for (y = 0; y < height; y++)
		for (x = 0; x < width; x++)
			gray[y * width + x] = (st.pixels[y * st.row_bytes + x / 8] & (0x80u >> (x % 8))) ? 0x00 : 0xFF;
	if (PMSessionGetCGGraphicsContext(st.session, &context) != 0 || context == NULL) {
		free(gray);
		return 0;
	}
	space = CGColorSpaceCreateDeviceGray();
	provider = CGDataProviderCreateWithData(NULL, gray, width * height, release_pixels);
	if (space == NULL || provider == NULL) {
		if (provider != NULL)
			CGDataProviderRelease(provider);
		else
			free(gray);
		if (space != NULL)
			CGColorSpaceRelease(space);
		return 0;
	}
	image = CGImageCreate(width, height, 8, 8, width, space, 0, provider, NULL, 0, 0);
	CGDataProviderRelease(provider);
	CGColorSpaceRelease(space);
	if (image == NULL)
		return 0;
	dest.w = (cgfloat)((double)width * st.scale / 100.0);
	dest.h = (cgfloat)((double)height * st.scale / 100.0);
	dest.x = (cgfloat)st.left_off;
	dest.y = (cgfloat)(st.paper_h - st.top_off - (double)dest.h);
	CGContextSaveGState(context);
	CGContextSetInterpolationQuality(context, 1);  /* kCGInterpolationNone: the page is made of pixels */
	CGContextDrawImage(context, dest, image);
	CGContextRestoreGState(context);
	CGImageRelease(image);
	return 1;
}

void classic_pr_ClosePage(void *port)
{
	if (!st.in_doc || port != st.port || !st.in_page) {
		set_error(PR_ERR_IO);
		return;
	}
	if (!draw_image() || PMSessionEndPageNoDialog(st.session) != 0) {
		PMSessionEndPageNoDialog(st.session);
		st.in_page = 0;
		set_error(PR_ERR_IO);
		return;
	}
	st.in_page = 0;
	set_error(PR_ERR_NONE);
}

void classic_pr_CloseDoc(void *port)
{
	int32_t status = 0;

	if (!st.in_doc || port != st.port) {
		set_error(PR_ERR_IO);
		return;
	}
	if (st.in_page)
		classic_pr_ClosePage(port);
	status = PMSessionEndDocumentNoDialog(st.session);
	classic_ClosePort(st.port);
	guest_free(st.pixels);
	guest_free(st.bitmap);
	if (st.port_owned)
		guest_free(st.port);
	st.pixels = st.bitmap = st.port = NULL;
	st.in_doc = st.in_page = 0;
	end_doc_objects();
	set_error(status == 0 ? PR_ERR_NONE : PR_ERR_IO);
}

/* PrPicFile prints a spool file of a spool loop. The pages are imaged as the application draws them, so there is no file: nothing is left to
   do and the call is done (GUESS PR3). */
void classic_pr_PicFile(void *hPrint, void *port, void *io_buf, void *dev_buf, void *status)
{
	(void)hPrint;
	(void)port;
	(void)io_buf;
	(void)dev_buf;
	(void)status;
	set_error(PR_ERR_NONE);
}

uint8_t *classic_pr_page_image(void *port, uint16_t *row_bytes, int16_t rect[4])
{
	if (!st.in_doc || port != st.port)
		return NULL;
	if (row_bytes != NULL)
		*row_bytes = st.row_bytes;
	if (rect != NULL)
		memcpy(rect, st.rect, sizeof st.rect);
	return st.pixels;
}
