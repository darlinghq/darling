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
#import "WebViewInternal.h"
#import "WKStubForwarding.h"

// WebResource keeps its state in one object, the private pointer of Apple's header (the i386 slice
// has the fragile Objective-C ABI).
static NSString *const kResourceData = @"WebResourceData";
static NSString *const kResourceURL = @"WebResourceURL";
static NSString *const kResourceMIMEType = @"WebResourceMIMEType";
static NSString *const kResourceTextEncodingName = @"WebResourceTextEncodingName";
static NSString *const kResourceFrameName = @"WebResourceFrameName";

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

// The resource in the property list of a web archive (WebArchive.m).
static id valueOfClass(NSDictionary *list, NSString *key, Class valueClass) {
    id value = [list objectForKey:key];
    return [value isKindOfClass:valueClass] ? value : nil;
}

- (id)_initWithPropertyList:(id)list {
    NSString *URLString;
    if (![list isKindOfClass:[NSDictionary class]]) {
        [self release];
        return nil;
    }
    URLString = valueOfClass(list, kResourceURL, [NSString class]);
    return [self initWithData:valueOfClass(list, kResourceData, [NSData class])
                          URL:(URLString != nil ? [NSURL URLWithString:URLString] : nil)
                     MIMEType:valueOfClass(list, kResourceMIMEType, [NSString class])
             textEncodingName:valueOfClass(list, kResourceTextEncodingName, [NSString class])
                    frameName:valueOfClass(list, kResourceFrameName, [NSString class])];
}

- (NSDictionary *)_propertyListWithFrameName:(BOOL)flag {
    NSMutableDictionary *list = [NSMutableDictionary dictionary];
    [list setObject:_private->data forKey:kResourceData];
    [list setObject:[_private->URL absoluteString] forKey:kResourceURL];
    [list setObject:_private->MIMEType forKey:kResourceMIMEType];
    if (_private->textEncodingName != nil) {
        [list setObject:_private->textEncodingName forKey:kResourceTextEncodingName];
    }
    if (flag && _private->frameName != nil) {
        [list setObject:_private->frameName forKey:kResourceFrameName];
    }
    return list;
}

- (id)initWithCoder:(NSCoder *)decoder {
    return [self initWithData:[decoder decodeObjectForKey:kResourceData] URL:[decoder decodeObjectForKey:kResourceURL]
                     MIMEType:[decoder decodeObjectForKey:kResourceMIMEType]
             textEncodingName:[decoder decodeObjectForKey:kResourceTextEncodingName]
                    frameName:[decoder decodeObjectForKey:kResourceFrameName]];
}

- (void)encodeWithCoder:(NSCoder *)encoder {
    [encoder encodeObject:_private->data forKey:kResourceData];
    [encoder encodeObject:_private->URL forKey:kResourceURL];
    [encoder encodeObject:_private->MIMEType forKey:kResourceMIMEType];
    [encoder encodeObject:_private->textEncodingName forKey:kResourceTextEncodingName];
    [encoder encodeObject:_private->frameName forKey:kResourceFrameName];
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
