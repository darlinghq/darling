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

#import <AppKit/AppKit.h>
#import <LinkPresentation/LPLinkMetadata.h>

NS_ASSUME_NONNULL_BEGIN

// Shows what an LPLinkMetadata holds about a link. It does not fetch anything.
@interface LPLinkView : NSView {
    LPLinkMetadata *_metadata;
    struct LPLinkViewContent *_content;
}

- (instancetype)initWithMetadata:(LPLinkMetadata *)metadata;
- (instancetype)initWithURL:(NSURL *)URL;

@property (nonatomic, copy) LPLinkMetadata *metadata;

// Keeps a width that was set and takes the height the content needs at it.
- (void)sizeToFit;

@end

NS_ASSUME_NONNULL_END
