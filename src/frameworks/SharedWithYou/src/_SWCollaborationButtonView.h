/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SharedWithYou/SWCollaborationView.h>

/* The view of _SWCollaborationToolbarItem. The macOS SDK does not declare the class, but programs refer to it. */
API_AVAILABLE(macos(13.0))
__attribute__((visibility("default")))
@interface _SWCollaborationButtonView : SWCollaborationView
@end
