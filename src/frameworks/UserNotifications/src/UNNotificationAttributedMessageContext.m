/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <Foundation/Foundation.h>

// The context of a communication notification: a message with attributed content that an intent describes.
@interface UNNotificationAttributedMessageContext : NSObject <NSCopying, NSSecureCoding> {
    id _intent;
    NSAttributedString *_content;
}
@end

@implementation UNNotificationAttributedMessageContext

+ (instancetype)contextWithSendMessageIntent:(id)sendMessageIntent attributedContent:(NSAttributedString *)attributedContent
{
    UNNotificationAttributedMessageContext *context = [[[self alloc] init] autorelease];
    context->_intent = [sendMessageIntent retain];
    context->_content = [attributedContent copy];
    return context;
}

- (void)dealloc
{
    [_intent release];
    [_content release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_content forKey:@"attributedContent"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init]) != nil) {
        _content = [[coder decodeObjectOfClass:[NSAttributedString class] forKey:@"attributedContent"] copy];
    }
    return self;
}

@end
