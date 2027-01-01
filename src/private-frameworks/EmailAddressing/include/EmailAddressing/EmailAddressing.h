/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EMAILADDRESSING_H
#define EMAILADDRESSING_H

#import <Foundation/Foundation.h>

#ifndef EMAILADDRESSING_EXPORT
#define EMAILADDRESSING_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS: presence-only in Rung 4 probe; true kind, signature, and behavior unknown. */
EMAILADDRESSING_EXPORT void *EAAddressComment(void);

EMAILADDRESSING_EXPORT
@interface EAEmailAddressGenerator : NSObject
@end

EMAILADDRESSING_EXPORT
@interface EAEmailAddressLists : NSObject
@end

EMAILADDRESSING_EXPORT
@interface EAEmailAddressParser : NSObject
@end

@interface EAEmailAddressParser (Parsing)
+ (NSString *)rawAddressFromFullAddress:(NSString *)fullAddress;
// Darling's own method, not one of Apple's: the "<...>" that holds the address, outside quotes and comments; {NSNotFound, 0} without one.
+ (NSRange)angleRangeInFullAddress:(NSString *)fullAddress;
// Darling's own: what is in the angle brackets, or the whole text without them (without a separator that ends it); nil when
// the text could hold another address. The result is not checked to be an address.
+ (NSString *)singleAddressPartOfFullAddress:(NSString *)fullAddress;
+ (NSString *)addressDomainFromAddress:(NSString *)address;
@end

EMAILADDRESSING_EXPORT
@interface EAEmailAddressSet : NSMutableSet
@end

EMAILADDRESSING_EXPORT
@interface _EAEmailAddress : NSObject
@end

EMAILADDRESSING_EXPORT
@interface _EAEmailAddressSetEnumerator : NSEnumerator
@end

#endif
