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

// Darling only, not installed: how a QLPreviewReply was made, and the blocks it stores. The part of the Quick Look host that
// consumes a reply reads this; none of it is in the macOS header. The ObjC guest test imports this file; the Swift test
// declares the same category in darling-swift overlays/tests/quicklookui_host.h.
#ifndef _QUICKLOOKUI_QLPREVIEWREPLYHOST_H_
#define _QUICKLOOKUI_QLPREVIEWREPLYHOST_H_

#import <QuickLookUI/QLPreviewReply.h>

NS_ASSUME_NONNULL_BEGIN

/// How a QLPreviewReply was made.
typedef NS_ENUM(NSInteger, QLPreviewReplyKind) {
    QLPreviewReplyKindDrawing,
    QLPreviewReplyKindFile,
    QLPreviewReplyKindData,
    QLPreviewReplyKindPDF,
};

@interface QLPreviewReply (DarlingHost)

@property (readonly) QLPreviewReplyKind kind;
/// The context size of a drawing, the content size of data or the page size of a PDF; CGSizeZero for a file.
@property (readonly) CGSize contentSize;
@property (readonly) BOOL isBitmap;
@property (readonly, nullable) NSURL *fileURL;
@property (readonly, nullable) UTType *contentType;

/// Runs the block of the kind. They fail with NSCocoaErrorDomain NSFeatureUnsupportedError when the reply is of
/// another kind, and with the block's own error otherwise.
- (BOOL)drawIntoContext:(CGContextRef)context error:(NSError **)error;
- (nullable NSData *)createDataAndReturnError:(NSError **)error;
- (nullable PDFDocument *)createDocumentAndReturnError:(NSError **)error;

@end

NS_ASSUME_NONNULL_END

#endif
