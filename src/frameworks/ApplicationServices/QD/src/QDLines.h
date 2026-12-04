/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Which pixels a QuickDraw line covers (QDLines.c), shared by the pen drawing and by the scan conversion of polygons.
#ifndef _QD_LINES_H_
#define _QD_LINES_H_

#include <stdbool.h>

#define QD_LINES_HIDDEN __attribute__((visibility("hidden")))

// The offset on the minor axis of each step 0..major of a line, seen from the end of the line with the smaller minor
// coordinate. offsets has major + 1 entries. `steep` says that rows are the major axis, `majorGrows` that the major
// coordinate grows from that end.
QD_LINES_HIDDEN void QDLineMinorOffsets(int major, int minor, bool steep, bool majorGrows, int *offsets);

// For the line from (x0, y0) down to (x1, y1) with y1 > y0: the leftmost pixel of the line in each of the rows
// y0..y1 (rowLeft has y1 - y0 + 1 entries). Returns false when memory ran out.
QD_LINES_HIDDEN bool QDLineRowLeftmost(int x0, int y0, int x1, int y1, int *rowLeft);

#endif
