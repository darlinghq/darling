/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AppKit/AppKit.h>
#include <stdatomic.h>

/*
 * Not part of the public API.
 *
 * QUIRK: NSTextView does not have these class methods with AppKit alone; it has them once PencilKit is loaded. The value
 * is NO at first, and NSTextView and its subclasses share one. Evidence: black-box observation, calling the methods by
 * name on macOS 26.7.3 x86_64 (tier 2). Test: tests/src/pencilkit_textview.m. What the value changes on macOS was not
 * measured; nothing in Darling reads it.
 */
@interface NSTextView (PencilKit)
+ (BOOL)enableDrawingAttachmentViews;
+ (void)setEnableDrawingAttachmentViews:(BOOL)enable;
@end

static atomic_bool drawing_attachment_views;

@implementation NSTextView (PencilKit)

+ (BOOL)enableDrawingAttachmentViews
{
	return atomic_load(&drawing_attachment_views);
}

+ (void)setEnableDrawingAttachmentViews:(BOOL)enable
{
	atomic_store(&drawing_attachment_views, enable);
}

@end
