/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#pragma once

#include <CoreSVG/CGSVGDocument.h>

__BEGIN_DECLS

/* Bounds of the unstroked geometry of a named layer in document coordinates.
 * The identifier is a UTF-8 SVG fragment starting with '#'. */
CGRect DarlingSVGDocumentGetLayerBounds(CGSVGDocumentRef document, const char *fragment);

__END_DECLS
