/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALLSAPPSERVICES_SHIMS_H
#define CALLSAPPSERVICES_SHIMS_H

#import <Foundation/Foundation.h>

/* Types that the signatures of CallsAppServices and CallsAppUI name. Only their names are used here. */
@interface CHRecentCall : NSObject
@end
@interface TUCallProviderManager : NSObject
@end
@interface TUConversationManager : NSObject
@end
@interface CNContact : NSObject
@end
@interface CNContactStore : NSObject
@end

#endif
