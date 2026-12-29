/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The bottleneck procedures of a port (32-bit only, as on macOS): the record of procedures that a port can have, the
// calls to get and set it, SetStdCProcs, and the creation, disposal and calling of the procedure pointers that QuickDraw
// calls UPPs (in 32-bit Intel code a UPP is the procedure's address itself). QuickDraw draws through the procedures of
// the port that are set, one for each kind of drawing: text, lines, rectangles, round rectangles, ovals, arcs, polygons, regions,
// bits (CopyBits into the port), comments (PicComment), text measuring, and the input and output of picture data and the opcode
// seen in a picture. The Std procedures (StdText, StdLine, ...) are the standard drawing, which a procedure of the application
// calls to draw. Reference: Inside Macintosh: Imaging With QuickDraw, "Customizing
// QuickDraw Operations", and the QuickDraw Reference (Carbon).
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <string.h>


CQDProcsPtr GetPortGrafProcs(CGrafPtr port)
{
	struct QDPort *p = PORT_FROM(port);
	return p && QDPortIsLive(p) ? (CQDProcsPtr) p->grafProcs : NULL;
}

// The port draws through the record from now on, which has to stay valid for as long as it is set; NULL sets the
// standard drawing again.
void SetPortGrafProcs(CGrafPtr port, CQDProcsPtr procs)
{
	struct QDPort *p = PORT_FROM(port);
	if (p && QDPortIsLive(p))
		p->grafProcs = procs;
}

// Fills the record with the standard procedures, every one of the fourteen kinds. The six reserved fields (newProc1 to newProc6)
// are NULL.
// QUIRK: Mac OS X 10.14.4 (i386) leaves newProc1 pointing at something (a code address) that is not a standard procedure of the
// documented set; it is not reproduced. Observed black-box (tier 2), probe sp1.c; test: tests/src/qd_std_procs.c.
void SetStdCProcs(CQDProcs *procs)
{
	if (!procs)
		return;
	memset(procs, 0, sizeof(*procs));
	procs->textProc = StdText;
	procs->lineProc = StdLine;
	procs->rectProc = StdRect;
	procs->rRectProc = StdRRect;
	procs->ovalProc = StdOval;
	procs->arcProc = StdArc;
	procs->polyProc = StdPoly;
	procs->rgnProc = StdRgn;
	procs->bitsProc = StdBits;
	procs->commentProc = StdComment;
	procs->txMeasProc = StdTxMeas;
	procs->getPicProc = StdGetPic;
	procs->putPicProc = StdPutPic;
	procs->opcodeProc = StdOpcode;
}

// The record of a classic (non-color) port has the first thirteen of these (no opcode procedure and no reserved fields).
void SetStdProcs(QDProcs *procs)
{
	if (!procs)
		return;
	memset(procs, 0, sizeof(*procs));
	procs->textProc = StdText;
	procs->lineProc = StdLine;
	procs->rectProc = StdRect;
	procs->rRectProc = StdRRect;
	procs->ovalProc = StdOval;
	procs->arcProc = StdArc;
	procs->polyProc = StdPoly;
	procs->rgnProc = StdRgn;
	procs->bitsProc = StdBits;
	procs->commentProc = StdComment;
	procs->txMeasProc = StdTxMeas;
	procs->getPicProc = StdGetPic;
	procs->putPicProc = StdPutPic;
}

QDBitsUPP NewQDBitsUPP(QDBitsProcPtr userRoutine) { return userRoutine; }
void DisposeQDBitsUPP(QDBitsUPP userUPP) { }
void InvokeQDBitsUPP(const BitMap *srcBits, const Rect *srcRect, const Rect *dstRect, short mode, RgnHandle maskRgn, QDBitsUPP userUPP)
{
	userUPP(srcBits, srcRect, dstRect, mode, maskRgn);
}
QDRectUPP NewQDRectUPP(QDRectProcPtr userRoutine) { return userRoutine; }
QDRgnUPP NewQDRgnUPP(QDRgnProcPtr userRoutine) { return userRoutine; }
QDLineUPP NewQDLineUPP(QDLineProcPtr userRoutine) { return userRoutine; }
QDPolyUPP NewQDPolyUPP(QDPolyProcPtr userRoutine) { return userRoutine; }
void DisposeQDRectUPP(QDRectUPP userUPP) { }
void DisposeQDRgnUPP(QDRgnUPP userUPP) { }
void DisposeQDLineUPP(QDLineUPP userUPP) { }
void DisposeQDPolyUPP(QDPolyUPP userUPP) { }
void InvokeQDRectUPP(GrafVerb verb, const Rect *r, QDRectUPP userUPP) { userUPP(verb, r); }
void InvokeQDRgnUPP(GrafVerb verb, RgnHandle rgn, QDRgnUPP userUPP) { userUPP(verb, rgn); }
void InvokeQDLineUPP(Point newPt, QDLineUPP userUPP) { userUPP(newPt); }
void InvokeQDPolyUPP(GrafVerb verb, PolyHandle poly, QDPolyUPP userUPP) { userUPP(verb, poly); }
QDTextUPP NewQDTextUPP(QDTextProcPtr userRoutine) { return userRoutine; }
void DisposeQDTextUPP(QDTextUPP userUPP) { }
void InvokeQDTextUPP(short byteCount, const void *textBuf, Point numer, Point denom, QDTextUPP userUPP) { userUPP(byteCount, textBuf, numer, denom); }
QDRRectUPP NewQDRRectUPP(QDRRectProcPtr userRoutine) { return userRoutine; }
void DisposeQDRRectUPP(QDRRectUPP userUPP) { }
void InvokeQDRRectUPP(GrafVerb verb, const Rect *r, short ovalWidth, short ovalHeight, QDRRectUPP userUPP) { userUPP(verb, r, ovalWidth, ovalHeight); }
QDOvalUPP NewQDOvalUPP(QDOvalProcPtr userRoutine) { return userRoutine; }
void DisposeQDOvalUPP(QDOvalUPP userUPP) { }
void InvokeQDOvalUPP(GrafVerb verb, const Rect *r, QDOvalUPP userUPP) { userUPP(verb, r); }
QDArcUPP NewQDArcUPP(QDArcProcPtr userRoutine) { return userRoutine; }
void DisposeQDArcUPP(QDArcUPP userUPP) { }
void InvokeQDArcUPP(GrafVerb verb, const Rect *r, short startAngle, short arcAngle, QDArcUPP userUPP) { userUPP(verb, r, startAngle, arcAngle); }
QDCommentUPP NewQDCommentUPP(QDCommentProcPtr userRoutine) { return userRoutine; }
void DisposeQDCommentUPP(QDCommentUPP userUPP) { }
void InvokeQDCommentUPP(short kind, short dataSize, Handle dataHandle, QDCommentUPP userUPP) { userUPP(kind, dataSize, dataHandle); }
QDPutPicUPP NewQDPutPicUPP(QDPutPicProcPtr userRoutine) { return userRoutine; }
void DisposeQDPutPicUPP(QDPutPicUPP userUPP) { }
void InvokeQDPutPicUPP(const void *dataPtr, short byteCount, QDPutPicUPP userUPP) { userUPP(dataPtr, byteCount); }

#endif /* !__LP64__ */
