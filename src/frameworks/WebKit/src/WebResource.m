/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <WebKit/WebResource.h>
#import "WKStubForwarding.h"

// WebResource keeps its state in one object, the private pointer of Apple's header (the i386 slice
// has the fragile Objective-C ABI).
@interface WebResourcePrivate : NSObject {
@public
    NSData *data;
    NSURL *URL;
    NSString *MIMEType;
    NSString *textEncodingName;
    NSString *frameName;
}
@end

@implementation WebResourcePrivate
- (void)dealloc {
    [data release];
    [URL release];
    [MIMEType release];
    [textEncodingName release];
    [frameName release];
    [super dealloc];
}
@end

@implementation WebResource

- (instancetype)initWithData:(NSData *)data URL:(NSURL *)URL MIMEType:(NSString *)MIMEType
            textEncodingName:(NSString *)textEncodingName frameName:(NSString *)frameName {
    self = [super init];
    if (self != nil) {
        if (data == nil || URL == nil || MIMEType == nil) {
            [self release];
            return nil;
        }
        _private = [[WebResourcePrivate alloc] init];
        _private->data = [data copy];
        _private->URL = [URL copy];
        _private->MIMEType = [MIMEType copy];
        _private->textEncodingName = [textEncodingName copy];
        _private->frameName = [frameName copy];
    }
    return self;
}

- (void)dealloc {
    [_private release];
    [super dealloc];
}

// Immutable.
- (id)copyWithZone:(NSZone *)zone {
    (void)zone;
    return [self retain];
}

- (NSData *)data { return _private ? _private->data : nil; }
- (NSURL *)URL { return _private ? _private->URL : nil; }
- (NSString *)MIMEType { return _private ? _private->MIMEType : nil; }
- (NSString *)textEncodingName { return _private ? _private->textEncodingName : nil; }
- (NSString *)frameName { return _private ? _private->frameName : nil; }

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
