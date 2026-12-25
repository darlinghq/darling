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

// Style sheets of a document.

#import <WebKit/DOMCore.h>

@class DOMMediaList, DOMStyleSheet;

@interface DOMMediaList : DOMObject
- (NSString *)mediaText;
- (void)setMediaText:(NSString *)value;
- (unsigned)length;
- (NSString *)item:(unsigned)index;
- (void)deleteMedium:(NSString *)oldMedium;
- (void)appendMedium:(NSString *)newMedium;
@end

@interface DOMStyleSheet : DOMObject
- (NSString *)type;
- (BOOL)disabled;
- (void)setDisabled:(BOOL)value;
- (DOMNode *)ownerNode;
- (DOMStyleSheet *)parentStyleSheet;
- (NSString *)href;
- (NSString *)title;
- (DOMMediaList *)media;
@end

@interface DOMStyleSheetList : DOMObject
- (unsigned)length;
- (DOMStyleSheet *)item:(unsigned)index;
@end
