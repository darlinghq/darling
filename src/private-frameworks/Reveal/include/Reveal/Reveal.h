/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef REVEAL_H
#define REVEAL_H

#import <Foundation/Foundation.h>

#ifndef REVEAL_EXPORT
#define REVEAL_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS: presence-only in Rung 4 probe; types/values follow standard framework version convention. */
extern REVEAL_EXPORT double RevealVersionNumber;
extern REVEAL_EXPORT const unsigned char RevealVersionString[];

REVEAL_EXPORT
@interface RVPresenter : NSObject
@end

REVEAL_EXPORT
@interface RVPresentingContext : NSObject
@end

#endif
