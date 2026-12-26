/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef LOCALAUTHENTICATIONUI_H
#define LOCALAUTHENTICATIONUI_H

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <QuartzCore/CALayer.h>
#import <ViewBridge/NSRemoteViewController.h>

#ifndef LAUI_EXPORT
#define LAUI_EXPORT __attribute__((visibility("default")))
#endif

LAUI_EXPORT extern NSString * const LAUIAuthenticationSheetAccountBlocked;
LAUI_EXPORT extern NSString * const LAUIAuthenticationSheetBackoffTimeout;

/* GUESS: NIL / TAGGED_OR_NON_OBJC / presence-only placeholders; true kinds, types, and values unknown. */
LAUI_EXPORT extern const void * const LAAuthenticatorAnyAdmin;
LAUI_EXPORT extern const void * const LAAuthenticatorAnyAdminOrCurrentUser;
LAUI_EXPORT extern const void * const LAAuthenticatorAnyOwner;
LAUI_EXPORT extern const void * const LAAuthenticatorAnyUser;
LAUI_EXPORT extern const void * const LAAuthenticatorCurrentAdmin;
LAUI_EXPORT extern const void * const LAAuthenticatorCurrentUser;
LAUI_EXPORT extern const void * const LAAuthenticatorNone;
LAUI_EXPORT extern const void * const LAUIUseAlwaysOnPasswordField;
LAUI_EXPORT extern const void * const LAUIUserPasswordViewControllerHorizontalHuggingPriority;

/* GUESS: presence-only in Rung 4 probe; true kinds, signatures, and values unknown. */
LAUI_EXPORT void *_LAUIAuthenticationDialogInit(void);
LAUI_EXPORT void *_LAUIAuthenticationIconForPath(void);
LAUI_EXPORT void *_LAUIAuthenticationIconNamed(void);
LAUI_EXPORT void *_LAUIAuthenticationIconShouldBeShownForPath(void);

LAUI_EXPORT @interface LAUIAuthenticationSheetController : NSViewController @end
LAUI_EXPORT @interface LAUIAuthenticationView : NSView @end
LAUI_EXPORT @interface LAUIAuthenticationViewController : NSViewController @end
LAUI_EXPORT @interface LAUICheckmarkLayer : CALayer @end
LAUI_EXPORT @interface LAUIPKGlyphWrapper : NSObject @end
LAUI_EXPORT @interface LAUIUserPasswordViewController : NSRemoteViewController @end

#endif
