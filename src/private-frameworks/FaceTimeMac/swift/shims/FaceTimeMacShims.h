/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef FACETIMEMAC_SHIMS_H
#define FACETIMEMAC_SHIMS_H

#import <Foundation/Foundation.h>

/* Types that the signatures of FaceTimeMac name. Only their names are used here. */
@protocol DFRControllerDelegate <NSObject>
@end
@protocol DFRControllerProtocol <NSObject>
@end
@interface CHRecentCall : NSObject
@end
@interface FTRecentsItem : NSObject
@end
@interface FTRecentsController : NSObject
@end
@interface TUCallCenter : NSObject
@end
typedef NS_OPTIONS(NSUInteger, TUCallHistoryControllerOptions) {
	TUCallHistoryControllerOptionsNone = 0,
};

#endif
