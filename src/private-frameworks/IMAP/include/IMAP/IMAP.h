/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef IMAP_H
#define IMAP_H

#import <Foundation/Foundation.h>
#import <MailCore/MailCore.h>

#ifndef IMAP_EXPORT
#define IMAP_EXPORT __attribute__((visibility("default")))
#endif

IMAP_EXPORT extern NSString * const IMAPIdName;

IMAP_EXPORT @interface IMAPFramework : NSObject @end
IMAP_EXPORT @interface IMAPConnection : MCConnection @end

@interface IMAPFramework (UserAgent)
+ (void)setUserAgent:(NSString *)userAgent;
+ (NSString *)userAgent;
@end

#endif
