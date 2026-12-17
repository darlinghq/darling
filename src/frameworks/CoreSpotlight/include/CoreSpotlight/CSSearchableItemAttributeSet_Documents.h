/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _CORESPOTLIGHT_CSSEARCHABLEITEMATTRIBUTESET_DOCUMENTS_H_
#define _CORESPOTLIGHT_CSSEARCHABLEITEMATTRIBUTESET_DOCUMENTS_H_

#import <CoreSpotlight/CSSearchableItemAttributeSet.h>

CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE
@interface CSSearchableItemAttributeSet (CSDocuments)

- (void)moveFrom:(CSSearchableItemAttributeSet * _Nonnull)sourceAttributeSet;

@property (nullable, copy) NSString *subject;
@property (nullable, copy) NSString *theme;
@property (nullable, copy) NSString *contentDescription;
@property (nullable, copy) NSString *identifier;
@property (nullable, copy) NSArray<NSString *> *audiences;
@property (nullable, strong) NSNumber *fileSize;
@property (nullable, strong) NSNumber *pageCount;
@property (nullable, strong) NSNumber *pageWidth;
@property (nullable, strong) NSNumber *pageHeight;
@property (nullable, strong) NSString *securityMethod;
@property (nullable, copy) NSString *creator;
@property (nullable, copy) NSArray<NSString *> *encodingApplications;
@property (nullable, copy) NSString *kind;
@property (nullable, copy) NSArray<NSString *> *fontNames;

@end

CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE
@interface CSSearchableItemAttributeSet (CSMedia)
@property (nullable, strong) NSDate *contentModificationDate;
@end

CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE
@interface CSSearchableItemAttributeSet (CSMessaging)
@property (nullable, copy) NSString *textContent;
@end

#endif /* _CORESPOTLIGHT_CSSEARCHABLEITEMATTRIBUTESET_DOCUMENTS_H_ */
