/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_HITOOLBAR_INTERNAL_H
#define DARLING_HITOOLBAR_INTERNAL_H

#include <HIToolbox/HIToolbar.h>
#include <HIToolbox/HIView.h>

#if !__LP64__
OSStatus _HIToolbarCreateView(HIToolbarRef toolbar, WindowRef window, HIViewRef* view);
void _HIToolbarDetachView(HIViewRef view);
void _HILayoutWindowToolbar(WindowRef window);
#endif
#endif
