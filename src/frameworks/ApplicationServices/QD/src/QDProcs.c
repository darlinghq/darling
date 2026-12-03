/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The bottleneck procedures of a port (32-bit only, as on macOS): the record of procedures that a port can have, the
// calls to get and set it, SetStdCProcs, and the creation, disposal and calling of the procedure pointers that QuickDraw
// calls UPPs (in 32-bit Intel code a UPP is the procedure's address itself). QuickDraw draws through the procedures of
// the port that are set: rectangles (rectProc), regions (rgnProc), polygons (polyProc) and lines (lineProc); StdRect, StdRgn, StdPoly and StdLine
// are the standard drawing, which a procedure of the application calls to draw. The other kinds of drawing (text,
// rounded rectangles, ovals, arcs, bits, comments, text measuring and picture data) have fields in the record,
// but this QuickDraw does not draw through them. Reference: Inside Macintosh: Imaging With QuickDraw, "Customizing
// QuickDraw Operations", and the QuickDraw Reference (Carbon).
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <string.h>

void StdRect(SInt8 verb, const Rect *r);
void StdRgn(SInt8 verb, RgnHandle rgn);
void StdLine(Point newPt);
void StdPoly(GrafVerb verb, PolyHandle poly);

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

// Fills the record with the standard procedures. The fields of the kinds of drawing that this QuickDraw does not draw through
// are NULL.
void SetStdCProcs(CQDProcs *procs)
{
	if (!procs)
		return;
	memset(procs, 0, sizeof(*procs));
	procs->lineProc = StdLine;
	procs->rectProc = StdRect;
	procs->rgnProc = StdRgn;
	procs->polyProc = StdPoly;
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

#endif /* !__LP64__ */
