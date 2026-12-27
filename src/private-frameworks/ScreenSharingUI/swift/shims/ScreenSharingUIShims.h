/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef SCREENSHARINGUI_SHIMS_H
#define SCREENSHARINGUI_SHIMS_H

/* How many virtual displays a session has. The type of the names in the .tbd is a C enumeration that is not an
   NS_ENUM. PROVENANCE.md has the source of the values. */
typedef enum SSDisplayType : unsigned long {
	SSDisplayTypeStandard = 0,
	SSDisplayTypeOneVirtual = 1,
	SSDisplayTypeTwoVirtual = 2,
} SSDisplayType;

#endif
