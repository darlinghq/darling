/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef BS_INVALIDATABLE_H
#define BS_INVALIDATABLE_H

#import <Foundation/Foundation.h>

// Declaration: WebKit Source/WebKit/Platform/spi/ios/BaseBoardSPI.h @ 2db97d61d769 (BSD-2). See PROVENANCE.
@protocol BSInvalidatable <NSObject>
- (void)invalidate;
@end

#endif
