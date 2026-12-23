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

#import <QuickLookThumbnailing/QLThumbnailReply.h>

// A reply only records what the provider asked for. Nothing in Darling draws thumbnails from it
// yet, so the drawing blocks are never called.
@implementation QLThumbnailReply

@synthesize extensionBadge = _extensionBadge;

+ (instancetype)replyWithContextSize:(CGSize)contextSize currentContextDrawingBlock:(BOOL (^)(void))drawingBlock
{
    QLThumbnailReply *reply = [[[self alloc] init] autorelease];
    reply->_contextSize = contextSize;
    reply->_currentContextDrawingBlock = [drawingBlock copy];
    return reply;
}

+ (instancetype)replyWithContextSize:(CGSize)contextSize drawingBlock:(BOOL (^)(CGContextRef context))drawingBlock
{
    QLThumbnailReply *reply = [[[self alloc] init] autorelease];
    reply->_contextSize = contextSize;
    reply->_drawingBlock = [drawingBlock copy];
    return reply;
}

+ (instancetype)replyWithImageFileURL:(NSURL *)fileURL
{
    QLThumbnailReply *reply = [[[self alloc] init] autorelease];
    reply->_imageFileURL = [fileURL copy];
    return reply;
}

- (void)dealloc
{
    [_currentContextDrawingBlock release];
    [_drawingBlock release];
    [_imageFileURL release];
    [_extensionBadge release];
    [super dealloc];
}

@end
