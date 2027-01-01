/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The Objective-C types that the Swift API of Settings names. */

#import <Foundation/Foundation.h>

#if __has_include(<AE/AE.h>)
#import <AE/AE.h>
#endif

#if __has_include(<IconServices/ISIcon.h>)
#import <IconServices/ISIcon.h>
#else
@interface ISIcon : NSObject
@end
#endif

/* It belongs in ExtensionFoundation, which does not declare it yet. Its members are not known. */
@protocol _EXExtensionRepresenting <NSObject>
@end
