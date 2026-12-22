/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef BASE_BOARD_H
#define BASE_BOARD_H

#import <Foundation/Foundation.h>

// Wraps an audit_token_t (public, bsm/libbsm.h). Archived as the 32 token bytes under "_auditToken".
// Initialisers and accessors are not declared: their selectors need probe P1.
@interface BSAuditToken : NSObject <NSSecureCoding, NSCopying> {
@private
	unsigned int _token[8]; // audit_token_t layout, declared here for the legacy 32-bit ObjC ABI
}
@end

@interface BSObjCProtocol : NSObject
@end

#import <BaseBoard/BSInvalidatable.h>
#import <BaseBoard/BSSettings.h>
#import <BaseBoard/BSAction.h>

#endif
