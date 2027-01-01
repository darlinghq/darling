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

#import <WebKit/DOM.h>
#import "proxy/WKRDOM.h"

@implementation DOMMediaList
GET_OBJECT(NSString *, mediaText)
SET_OBJECT(NSString *, setMediaText)
GET_NUMBER(unsigned, length, unsignedIntValue)
- (NSString *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
- (void)deleteMedium:(NSString *)oldMedium
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, oldMedium));
}
- (void)appendMedium:(NSString *)newMedium
{
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, newMedium));
}
@end

@implementation DOMStyleSheet
GET_OBJECT(NSString *, type)
GET_NUMBER(BOOL, disabled, boolValue)
SET_NUMBER(BOOL, setDisabled)
GET_OBJECT(DOMNode *, ownerNode)
GET_OBJECT(DOMStyleSheet *, parentStyleSheet)
GET_OBJECT(NSString *, href)
GET_OBJECT(NSString *, title)
GET_OBJECT(DOMMediaList *, media)
@end

@implementation DOMStyleSheetList
GET_NUMBER(unsigned, length, unsignedIntValue)
- (DOMStyleSheet *)item:(unsigned)index
{
    return WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(index)));
}
@end
