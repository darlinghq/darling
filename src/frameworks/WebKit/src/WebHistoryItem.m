/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <WebKit/WebHistoryItem.h>
#import <Foundation/NSString.h>

@implementation WebHistoryItem

- (id)initWithURLString:(NSString *)urlString title:(NSString *)title lastVisitedTimeInterval:(NSTimeInterval)time
{
    self = [super init];
    if (self) {
        _urlString = [urlString copy];
        _title = [title copy];
        _originalURLString = [urlString copy];
        _time = time;
    }
    return self;
}

// Used by the proxy, to record a URL the page was redirected from.
- (void)_setOriginalURLString:(NSString *)urlString
{
    NSString *copy = [urlString copy];
    [_originalURLString release];
    _originalURLString = copy;
}

- (id)copyWithZone:(NSZone *)zone
{
    WebHistoryItem *copy = [[[self class] allocWithZone:zone] initWithURLString:_urlString title:_title
                                                        lastVisitedTimeInterval:_time];
    [copy _setOriginalURLString:_originalURLString];
    [copy setAlternateTitle:_alternateTitle];
    return copy;
}

- (void)dealloc
{
    [_urlString release];
    [_title release];
    [_originalURLString release];
    [_alternateTitle release];
    [super dealloc];
}

- (NSString *)originalURLString
{
    return _originalURLString;
}

- (NSString *)alternateTitle
{
    return _alternateTitle;
}

- (void)setAlternateTitle:(NSString *)title
{
    NSString *copy = [title copy];
    [_alternateTitle release];
    _alternateTitle = copy;
}

- (NSString *)URLString
{
    return _urlString;
}

- (NSString *)title
{
    return _title;
}

- (NSTimeInterval)lastVisitedTimeInterval
{
    return _time;
}

@end
